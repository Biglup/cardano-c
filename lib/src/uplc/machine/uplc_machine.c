/**
 * \file uplc_machine.c
 *
 * \author angel.castillo
 * \date   Jun 18, 2026
 *
 * Copyright 2026 Biglup Labs
 *
 * Licensed under the Apache License, Version 2.0 (the "License");
 * you may not use this file except in compliance with the License.
 * You may obtain a copy of the License at
 *
 *     www.apache.org/licenses/LICENSE-2.0
 *
 * Unless required by applicable law or agreed to in writing, software
 * distributed under the License is distributed on an "AS IS" BASIS,
 * WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
 * See the License for the specific language governing permissions and
 * limitations under the License.
 */

/* The evaluator copies runs of at most eight pointers, which GCC would otherwise turn into calls to memmove. */
#if defined(__GNUC__) && !defined(__clang__)
#pragma GCC optimize("no-tree-loop-distribute-patterns")
#endif

/* INCLUDES ******************************************************************/

#include "../../string_safe.h"
#include "../arena/uplc_arena.h"
#include "../ast/uplc_int.h"
#include "../builtins/builtins.h"
#include "../builtins/uplc_builtin.h"
#include "../builtins/uplc_builtin_semantics.h"
#include "../cost/uplc_builtin_costs.h"
#include "../cost/uplc_cost_model.h"
#include "../cost/uplc_ex_mem.h"
#include "../cost/uplc_machine_costs.h"
#include "../cost/uplc_step_accumulator.h"

#include "uplc_env.h"
#include "uplc_env_inline.h"
#include "uplc_frame.h"
#include "uplc_frame_kind.h"
#include "uplc_machine.h"
#include "uplc_value.h"
#include "uplc_value_kind.h"

#include <stddef.h>
#include <stdint.h>

/* CONSTANTS *****************************************************************/

/**
 * \brief The protocol major version (van Rossem) from which \c case may scrutinise
 *        a constant of a built-in type
 *        (plutus-ledger-api/src/PlutusLedgerApi/Common/Eval.hs,
 *        \c defaultCaserBuiltinFor).
 */
// cppcheck-suppress misra-c2012-8.9; Reason: file-scope constant data grouped with the module
static const uint64_t CASE_ON_BUILTINS_PROTOCOL_VERSION = 11U;

/**
 * \brief The protocol major version (Dijkstra) from which \c case may scrutinise
 *        a Data constant
 *        (plutus-ledger-api/src/PlutusLedgerApi/Common/Eval.hs,
 *        \c defaultCaserBuiltinFor).
 */
// cppcheck-suppress misra-c2012-8.9; Reason: file-scope constant data grouped with the module
static const uint64_t CASE_ON_DATA_PROTOCOL_VERSION = 12U;

/**
 * \brief The major component of the Plutus Core program version (1.2.0) from which
 *        \c case may scrutinise a Data constant.
 */
// cppcheck-suppress misra-c2012-8.9; Reason: file-scope constant data grouped with the module
static const uint32_t CASE_ON_DATA_PLC_VERSION_MAJOR = 1U;

/**
 * \brief The minor component of the Plutus Core program version (1.2.0) from which
 *        \c case may scrutinise a Data constant.
 */
// cppcheck-suppress misra-c2012-8.9; Reason: file-scope constant data grouped with the module
static const uint32_t CASE_ON_DATA_PLC_VERSION_MINOR = 2U;

/* MACHINE LOOP **************************************************************/

/**
 * \brief The classification of a run or of one of its slower transitions.
 *
 * Host failures (allocation) are reported separately through a
 * \ref cardano_error_t out-param together with \ref PRV_STEP_SCRIPT_ERROR.
 */
typedef enum
{
  /** \brief The transition succeeded; keep going. */
  PRV_STEP_CONTINUE = 0,
  /** \brief The machine reached Done; the result value is ready to discharge. */
  PRV_STEP_DONE = 1,
  /** \brief The script failed; the outcome is the error term. */
  PRV_STEP_SCRIPT_ERROR = 2,
  /**
   * \brief A saturated builtin this VM build does not implement was reached.
   *
   * Distinct from \ref PRV_STEP_SCRIPT_ERROR: the script did not fail, the VM
   * just does not run that builtin.
   */
  PRV_STEP_UNSUPPORTED_BUILTIN = 3,
  /** \brief The spent budget passed the limit. */
  PRV_STEP_OUT_OF_BUDGET = 4
} step_outcome_t;

/**
 * \brief Initial capacity of the continuation stack, in frames.
 */
enum
{
  PRV_INITIAL_STACK_CAPACITY = 128
};

/**
 * \brief The largest number of arguments a builtin takes.
 */
enum
{
  PRV_MAX_BUILTIN_ARITY = 6
};

/**
 * \brief The context of a run.
 *
 * \c stack_base and \c stack_end delimit the continuation stack, which lives in
 * \c arena. \c protocol_major decides whether \c case may scrutinise a constant,
 * and \c case_on_data whether that constant may be a Data value.
 */
typedef struct
{
    cardano_uplc_arena_t*               arena;
    cardano_uplc_step_accumulator_t     acc;
    cardano_uplc_budget_t               initial;
    const cardano_uplc_builtin_costs_t* builtin_costs;
    cardano_uplc_builtin_semantics_t    semantics;
    uint64_t                            protocol_major;
    bool                                case_on_data;
    cardano_uplc_frame_t*               stack_base;
    cardano_uplc_frame_t*               stack_end;
} machine_t;

/**
 * \brief Moves the continuation stack to a larger array.
 *
 * \param[in,out] machine The machine.
 * \param[in] top One past the last frame in use.
 * \param[in] extra The number of free frames needed above \p top.
 *
 * \return The position of \p top in the new array, or NULL when the arena cannot
 *         serve it.
 */
static CARDANO_UPLC_INT_NOINLINE cardano_uplc_frame_t*
grow_stack(machine_t* machine, const cardano_uplc_frame_t* top, const size_t extra)
{
  // cppcheck-suppress misra-c2012-18.4; Reason: distance between two frames of one array
  const ptrdiff_t frames_in_use = top - machine->stack_base;
  // cppcheck-suppress misra-c2012-18.4; Reason: distance between two frames of one array
  const ptrdiff_t frames   = machine->stack_end - machine->stack_base;
  const size_t    used     = (size_t)frames_in_use;
  size_t          capacity = (size_t)frames * (size_t)2;

  if (capacity < (size_t)PRV_INITIAL_STACK_CAPACITY)
  {
    capacity = (size_t)PRV_INITIAL_STACK_CAPACITY;
  }

  if (extra > ((SIZE_MAX / sizeof(cardano_uplc_frame_t)) - used))
  {
    return NULL;
  }

  if (capacity < (used + extra))
  {
    capacity = used + extra;
  }

  cardano_uplc_frame_t* stack = (cardano_uplc_frame_t*)cardano_uplc_arena_alloc(machine->arena, capacity * sizeof(cardano_uplc_frame_t), 0U);

  if (stack == NULL)
  {
    return NULL;
  }

  if (used > (size_t)0)
  {
    cardano_safe_memcpy(stack, capacity * sizeof(cardano_uplc_frame_t), machine->stack_base, used * sizeof(cardano_uplc_frame_t));
  }

  machine->stack_base = stack;
  machine->stack_end  = &stack[capacity];

  return &stack[used];
}

/**
 * \brief Makes sure the continuation stack has room for more frames.
 *
 * \param[in,out] machine The machine.
 * \param[in] top One past the last frame in use.
 * \param[in] extra The number of free frames needed.
 *
 * \return The possibly moved \p top, or NULL when the arena cannot serve it.
 */
static inline cardano_uplc_frame_t*
reserve_frames(machine_t* machine, cardano_uplc_frame_t* top, const size_t extra)
{
  // cppcheck-suppress misra-c2012-18.4; Reason: distance between two frames of one array
  const ptrdiff_t room = machine->stack_end - top;

  if (CARDANO_UPLC_INT_LIKELY(extra <= (size_t)room))
  {
    return top;
  }

  return grow_stack(machine, top, extra);
}

/**
 * \brief Builds the value of a builtin that still needs arguments or forces.
 *
 * The arguments are stored right after the value.
 *
 * \param[in] arena The arena to allocate from.
 * \param[in] builtin The builtin value to extend.
 * \param[in] forces The number of forces of the new value.
 * \param[in] arg The argument to append, or NULL to append none.
 *
 * \return The value, or NULL when the arena cannot serve it.
 */
static CARDANO_UPLC_INT_NOINLINE const cardano_uplc_value_t*
extend_builtin(
  cardano_uplc_arena_t*       arena,
  const cardano_uplc_value_t* builtin,
  const size_t                forces,
  const cardano_uplc_value_t* arg)
{
  typedef struct
  {
      cardano_uplc_value_t        value;
      const cardano_uplc_value_t* args[PRV_MAX_BUILTIN_ARITY];
  } partial_t;

  const size_t old_count   = builtin->as.builtin.arg_count;
  const size_t args_offset = offsetof(partial_t, args);
  const size_t count       = old_count + ((arg != NULL) ? (size_t)1 : (size_t)0);
  partial_t*   partial     = (partial_t*)cardano_uplc_int_arena_node(arena, args_offset + (count * sizeof(partial->args[0])));

  if (partial == NULL)
  {
    return NULL;
  }

  for (size_t i = (size_t)0; i < old_count; ++i)
  {
    partial->args[i] = builtin->as.builtin.args[i];
  }

  if (arg != NULL)
  {
    partial->args[old_count] = arg;
  }

  partial->value.kind                 = CARDANO_UPLC_VALUE_BUILTIN;
  partial->value.ex_mem               = CARDANO_UPLC_VALUE_EX_MEM_UNCOMPUTED;
  partial->value.as.builtin.func      = builtin->as.builtin.func;
  partial->value.as.builtin.forces    = forces;
  partial->value.as.builtin.args      = partial->args;
  partial->value.as.builtin.arg_count = count;

  return &partial->value;
}

/**
 * \brief Tells whether a builtin value still takes a force.
 *
 * \param[in] builtin The builtin value.
 *
 * \return \c true when it does.
 */
static inline bool
accepts_force(const cardano_uplc_value_t* builtin)
{
  const cardano_uplc_builtin_t func = builtin->as.builtin.func;

  return ((size_t)func < (size_t)CARDANO_UPLC_BUILTIN_COUNT) && (builtin->as.builtin.forces < (size_t)CARDANO_UPLC_INT_BUILTIN_FORCE_COUNT[func]);
}

/**
 * \brief Applies a builtin value to one more argument.
 *
 * Runs the builtin when the argument saturates it, and builds a partial
 * application otherwise.
 *
 * \param[in,out] machine The machine.
 * \param[in] builtin The builtin value.
 * \param[in] arg The argument.
 * \param[out] out On \ref PRV_STEP_CONTINUE, the result.
 * \param[out] host_error On a host failure, the error code.
 *
 * \return The outcome.
 */
static CARDANO_UPLC_INT_NOINLINE step_outcome_t
apply_builtin(
  machine_t*                   machine,
  const cardano_uplc_value_t*  builtin,
  const cardano_uplc_value_t*  arg,
  const cardano_uplc_value_t** out,
  cardano_error_t*             host_error)
{
  const cardano_uplc_builtin_t func = builtin->as.builtin.func;

  if ((size_t)func >= (size_t)CARDANO_UPLC_BUILTIN_COUNT)
  {
    return PRV_STEP_SCRIPT_ERROR;
  }

  const size_t arg_count   = builtin->as.builtin.arg_count;
  const size_t arity       = (size_t)CARDANO_UPLC_INT_BUILTIN_ARITY[func];
  const size_t force_count = (size_t)CARDANO_UPLC_INT_BUILTIN_FORCE_COUNT[func];

  if ((builtin->as.builtin.forces < force_count) || (arg_count >= arity))
  {
    return PRV_STEP_SCRIPT_ERROR;
  }

  if ((arg_count + (size_t)1) < arity)
  {
    *out = extend_builtin(machine->arena, builtin, builtin->as.builtin.forces, arg);

    if (*out == NULL)
    {
      *host_error = CARDANO_ERROR_MEMORY_ALLOCATION_FAILED;

      return PRV_STEP_SCRIPT_ERROR;
    }

    return PRV_STEP_CONTINUE;
  }

  const cardano_uplc_value_t* args[PRV_MAX_BUILTIN_ARITY];

  for (size_t i = (size_t)0; i < arg_count; ++i)
  {
    args[i] = builtin->as.builtin.args[i];
  }

  args[arg_count] = arg;

  switch (cardano_uplc_int_builtin_run(machine->arena, &machine->acc, machine->initial, machine->builtin_costs, machine->semantics, func, args, arity, out, host_error))
  {
    case CARDANO_UPLC_BUILTIN_OUTCOME_OK:
    {
      return PRV_STEP_CONTINUE;
    }

    case CARDANO_UPLC_BUILTIN_OUTCOME_UNSUPPORTED:
    {
      return PRV_STEP_UNSUPPORTED_BUILTIN;
    }

    case CARDANO_UPLC_BUILTIN_OUTCOME_OUT_OF_BUDGET:
    {
      return PRV_STEP_OUT_OF_BUDGET;
    }

    case CARDANO_UPLC_BUILTIN_OUTCOME_SCRIPT_ERROR:
    default:
    {
      return PRV_STEP_SCRIPT_ERROR;
    }
  }
}

/**
 * \brief Charges the pending steps.
 *
 * \param[in,out] machine The machine.
 * \param[in,out] unflushed See \ref count_step.
 *
 * \return \c false when the spent budget passes the limit.
 */
static CARDANO_UPLC_INT_NOINLINE bool
charge_steps(machine_t* machine, uint64_t* unflushed)
{
  *unflushed = machine->acc.slippage;

  (void)cardano_uplc_step_accumulator_flush(&machine->acc);

  return !cardano_uplc_step_accumulator_is_exhausted(&machine->acc, machine->initial);
}

/**
 * \brief Counts one machine step.
 *
 * \param[in,out] machine The machine.
 * \param[in] kind The step kind.
 * \param[in,out] unflushed The number of steps left before the pending steps are
 *                charged.
 *
 * \return \c false when charging the pending steps passes the budget limit.
 */
static CARDANO_UPLC_INT_ALWAYS_INLINE bool
count_step(machine_t* machine, const cardano_uplc_step_kind_t kind, uint64_t* unflushed)
{
  machine->acc.counts[(size_t)kind] += 1U;
  *unflushed                        -= 1U;

  if (CARDANO_UPLC_INT_LIKELY(*unflushed != 0U))
  {
    return true;
  }

  return charge_steps(machine, unflushed);
}

/**
 * \brief Resolves the constant-index of a non-negative in-range integer.
 *
 * Maps a constant integer to a branch index, rejecting any integer that is
 * negative or does not fit a \c size_t.
 *
 * \param[in] integer The integer constant to convert.
 * \param[out] out On success, the branch index.
 *
 * \return \ref CARDANO_SUCCESS when the integer is a valid index, or
 *         \ref CARDANO_ERROR_INVALID_ARGUMENT when it is negative or too large.
 */
static cardano_error_t
constant_to_index(const cardano_bigint_t* integer, size_t* out)
{
  if (cardano_bigint_signum(integer) < 0)
  {
    return CARDANO_ERROR_INVALID_ARGUMENT;
  }

  if (cardano_bigint_bit_length(integer) > (sizeof(size_t) * (size_t)8))
  {
    return CARDANO_ERROR_INVALID_ARGUMENT;
  }

  *out = (size_t)cardano_bigint_to_unsigned_int(integer);

  return CARDANO_SUCCESS;
}

/**
 * \brief Wraps a constant as a fresh constant value in the arena.
 *
 * \param[in,out] machine The machine context.
 * \param[in] constant The constant to wrap.
 * \param[out] out On success, the new constant value.
 *
 * \return \ref CARDANO_SUCCESS on success, or
 *         \ref CARDANO_ERROR_MEMORY_ALLOCATION_FAILED if the arena cannot serve
 *         the node.
 */
static cardano_error_t
constant_value(
  machine_t*                     machine,
  const cardano_uplc_constant_t* constant,
  const cardano_uplc_value_t**   out)
{
  cardano_uplc_value_t* value = NULL;
  cardano_error_t       error = cardano_uplc_value_new_constant(machine->arena, constant, &value);

  if (error != CARDANO_SUCCESS)
  {
    return error;
  }

  *out = value;

  return CARDANO_SUCCESS;
}

/**
 * \brief Selects and enters a case branch when the scrutinee is a constant.
 *
 * A bool takes one or two branches and selects branch 1 when true and branch 0
 * when false, so true with a single branch fails; a unit takes exactly one
 * branch; an integer selects the branch at its non-negative in-range index; a
 * list takes one or two branches, a non-empty list selects branch 0 and pushes
 * its head then tail, and an empty list selects branch 1, so it fails with a
 * single branch; a pair takes exactly one branch, selects it and pushes its
 * first then second component; a Data Constr selects the branch at its tag and
 * pushes its fields as one list of data, while any other Data value is a script
 * error. Any other constant kind, or an out-of-range or missing branch, is a
 * script error. Before protocol version 11 casing on any constant is a script
 * error, as the ledger's unavailable caser makes it, and casing on Data is a
 * script error unless \c machine->case_on_data is set
 * (plutus-ledger-api/src/PlutusLedgerApi/Common/Eval.hs, \c defaultCaserBuiltinFor;
 * plutus-core/plutus-core/src/PlutusCore/Default/Universe.hs, \c caseBuiltinDefault
 * and \c caseBuiltinData).
 *
 * \param[in,out] machine The machine context.
 * \param[in] cases The case term holding the branches.
 * \param[in] constant The constant scrutinee.
 * \param[out] fields On \ref PRV_STEP_CONTINUE, the values the branch is applied to.
 * \param[out] field_count On \ref PRV_STEP_CONTINUE, the number of \p fields.
 * \param[out] branch On \ref PRV_STEP_CONTINUE, the index of the branch.
 * \param[out] host_error On a host failure, the error code.
 *
 * \return The transition outcome.
 */
static step_outcome_t
case_on_constant(
  machine_t*                     machine,
  const cardano_uplc_term_t*     cases,
  const cardano_uplc_constant_t* constant,
  const cardano_uplc_value_t*    fields[2],
  size_t*                        field_count,
  size_t*                        branch,
  cardano_error_t*               host_error)
{
  size_t tag = (size_t)0;

  *host_error  = CARDANO_SUCCESS;
  *field_count = (size_t)0;

  if (machine->protocol_major < CASE_ON_BUILTINS_PROTOCOL_VERSION)
  {
    return PRV_STEP_SCRIPT_ERROR;
  }

  switch (constant->kind)
  {
    case CARDANO_UPLC_TYPE_BOOL:
    {
      if ((cases->as.cases.branch_count < (size_t)1) || (cases->as.cases.branch_count > (size_t)2))
      {
        return PRV_STEP_SCRIPT_ERROR;
      }

      tag = constant->as.boolean ? (size_t)1 : (size_t)0;

      if (tag >= cases->as.cases.branch_count)
      {
        return PRV_STEP_SCRIPT_ERROR;
      }

      break;
    }

    case CARDANO_UPLC_TYPE_UNIT:
    {
      if (cases->as.cases.branch_count != (size_t)1)
      {
        return PRV_STEP_SCRIPT_ERROR;
      }

      break;
    }

    case CARDANO_UPLC_TYPE_INTEGER:
    {
      if (cardano_uplc_constant_int_is_small(constant))
      {
        const int64_t small = cardano_uplc_constant_int_small(constant);

        if (small < 0)
        {
          return PRV_STEP_SCRIPT_ERROR;
        }

        tag = (size_t)small;
      }
      else if (constant_to_index(constant->as.integer.big, &tag) != CARDANO_SUCCESS)
      {
        return PRV_STEP_SCRIPT_ERROR;
      }
      else
      {
      }

      if (tag >= cases->as.cases.branch_count)
      {
        return PRV_STEP_SCRIPT_ERROR;
      }

      break;
    }

    case CARDANO_UPLC_TYPE_LIST:
    {
      if ((cases->as.cases.branch_count < (size_t)1) || (cases->as.cases.branch_count > (size_t)2))
      {
        return PRV_STEP_SCRIPT_ERROR;
      }

      if (constant->as.list.count > (size_t)0)
      {
        cardano_uplc_constant_t* tail_constant = NULL;

        *host_error = constant_value(machine, constant->as.list.items[0], &fields[0]);

        if (*host_error != CARDANO_SUCCESS)
        {
          return PRV_STEP_SCRIPT_ERROR;
        }

        *host_error = cardano_uplc_constant_new_list(
          machine->arena,
          constant->as.list.element_type,
          &constant->as.list.items[1],
          constant->as.list.count - (size_t)1,
          &tail_constant);

        if (*host_error != CARDANO_SUCCESS)
        {
          return PRV_STEP_SCRIPT_ERROR;
        }

        *host_error = constant_value(machine, tail_constant, &fields[1]);

        if (*host_error != CARDANO_SUCCESS)
        {
          return PRV_STEP_SCRIPT_ERROR;
        }

        *field_count = (size_t)2;

        tag = (size_t)0;
      }
      else
      {
        if (cases->as.cases.branch_count != (size_t)2)
        {
          return PRV_STEP_SCRIPT_ERROR;
        }

        tag = (size_t)1;
      }

      break;
    }

    case CARDANO_UPLC_TYPE_PAIR:
    {
      if (cases->as.cases.branch_count != (size_t)1)
      {
        return PRV_STEP_SCRIPT_ERROR;
      }

      *host_error = constant_value(machine, constant->as.pair.fst, &fields[0]);

      if (*host_error != CARDANO_SUCCESS)
      {
        return PRV_STEP_SCRIPT_ERROR;
      }

      *host_error = constant_value(machine, constant->as.pair.snd, &fields[1]);

      if (*host_error != CARDANO_SUCCESS)
      {
        return PRV_STEP_SCRIPT_ERROR;
      }

      *field_count = (size_t)2;

      tag = (size_t)0;

      break;
    }

    case CARDANO_UPLC_TYPE_DATA:
    {
      const cardano_uplc_data_t* data            = constant->as.data;
      cardano_uplc_constant_t*   fields_constant = NULL;

      if (!machine->case_on_data || (data->kind != CARDANO_UPLC_DATA_KIND_CONSTR))
      {
        return PRV_STEP_SCRIPT_ERROR;
      }

      if (data->as.constr.tag >= (uint64_t)cases->as.cases.branch_count)
      {
        return PRV_STEP_SCRIPT_ERROR;
      }

      *host_error = cardano_uplc_int_data_list_from_nodes(
        machine->arena,
        data->as.constr.fields,
        data->as.constr.count,
        &fields_constant);

      if (*host_error != CARDANO_SUCCESS)
      {
        return PRV_STEP_SCRIPT_ERROR;
      }

      *host_error = constant_value(machine, fields_constant, &fields[0]);

      if (*host_error != CARDANO_SUCCESS)
      {
        return PRV_STEP_SCRIPT_ERROR;
      }

      *field_count = (size_t)1;

      tag = (size_t)data->as.constr.tag;

      break;
    }

    case CARDANO_UPLC_TYPE_BYTE_STRING:
    case CARDANO_UPLC_TYPE_STRING:
    case CARDANO_UPLC_TYPE_ARRAY:
    case CARDANO_UPLC_TYPE_VALUE:
    case CARDANO_UPLC_TYPE_BLS_G1:
    case CARDANO_UPLC_TYPE_BLS_G2:
    case CARDANO_UPLC_TYPE_BLS_ML_RESULT:
    default:
    {
      return PRV_STEP_SCRIPT_ERROR;
    }
  }

  *branch = tag;

  return PRV_STEP_CONTINUE;
}

/**
 * \brief Computes a term that yields a value in one step.
 *
 * Variables, constants, builtins, lambdas and delays need no continuation, so the
 * machine computes them where they occur instead of pushing a frame for them.
 *
 * \param[in,out] machine The machine.
 * \param[in] term The term.
 * \param[in] env The environment of \p term.
 * \param[in,out] unflushed See \ref count_step.
 * \param[out] value On \ref PRV_STEP_CONTINUE, the value, or NULL when \p term is
 *             of another kind; no step is counted then.
 * \param[out] host_error On a host failure, the error code.
 *
 * \return The outcome.
 */
static CARDANO_UPLC_INT_ALWAYS_INLINE step_outcome_t
compute_simple(
  machine_t*                   machine,
  const cardano_uplc_term_t*   term,
  const cardano_uplc_env_t*    env,
  uint64_t*                    unflushed,
  const cardano_uplc_value_t** value,
  cardano_error_t*             host_error)
{
  step_outcome_t outcome = PRV_STEP_CONTINUE;

  *value = NULL;

  switch (term->kind)
  {
    case CARDANO_UPLC_TERM_VAR:
    {
      if (!count_step(machine, CARDANO_UPLC_STEP_KIND_VAR, unflushed))
      {
        outcome = PRV_STEP_OUT_OF_BUDGET;
      }
      else
      {
        *value = cardano_uplc_int_env_get(env, term->as.var_index);

        if (*value == NULL)
        {
          outcome = PRV_STEP_SCRIPT_ERROR;
        }
      }

      break;
    }

    case CARDANO_UPLC_TERM_LAMBDA:
    case CARDANO_UPLC_TERM_DELAY:
    {
      const bool                     is_lambda = term->kind == CARDANO_UPLC_TERM_LAMBDA;
      const cardano_uplc_step_kind_t step      = is_lambda ? CARDANO_UPLC_STEP_KIND_LAMBDA : CARDANO_UPLC_STEP_KIND_DELAY;

      if (!count_step(machine, step, unflushed))
      {
        outcome = PRV_STEP_OUT_OF_BUDGET;
      }
      else
      {
        const size_t          payload_offset = offsetof(cardano_uplc_value_t, as);
        cardano_uplc_value_t* closure        = (cardano_uplc_value_t*)cardano_uplc_int_arena_node(machine->arena, payload_offset + sizeof(closure->as.lambda));

        if (closure == NULL)
        {
          *host_error = CARDANO_ERROR_MEMORY_ALLOCATION_FAILED;
          outcome     = PRV_STEP_SCRIPT_ERROR;
        }
        else
        {
          closure->ex_mem = CARDANO_UPLC_VALUE_EX_MEM_UNCOMPUTED;

          if (is_lambda)
          {
            closure->kind           = CARDANO_UPLC_VALUE_LAMBDA;
            closure->as.lambda.body = term->as.unary;
            closure->as.lambda.env  = env;
          }
          else
          {
            closure->kind          = CARDANO_UPLC_VALUE_DELAY;
            closure->as.delay.body = term->as.unary;
            closure->as.delay.env  = env;
          }

          *value = closure;
        }
      }

      break;
    }

    case CARDANO_UPLC_TERM_CONSTANT:
    case CARDANO_UPLC_TERM_BUILTIN:
    {
      const cardano_uplc_step_kind_t step = (term->kind == CARDANO_UPLC_TERM_CONSTANT) ? CARDANO_UPLC_STEP_KIND_CONSTANT : CARDANO_UPLC_STEP_KIND_BUILTIN;

      if (!count_step(machine, step, unflushed))
      {
        outcome = PRV_STEP_OUT_OF_BUDGET;
      }
      else
      {
        *value = term->as.literal.value;
      }

      break;
    }

    case CARDANO_UPLC_TERM_APPLY:
    case CARDANO_UPLC_TERM_FORCE:
    case CARDANO_UPLC_TERM_CONSTR:
    case CARDANO_UPLC_TERM_CASE:
    case CARDANO_UPLC_TERM_ERROR:
    default:
    {
      break;
    }
  }

  return outcome;
}

/**
 * \brief Runs the CEK machine from a closed term to a value.
 *
 * Alternates between computing \c term in \c env and returning \c value to the top
 * frame of the continuation stack. The state is kept in local variables and the
 * loop is not host-recursive, so a deeply nested term cannot overflow the C stack.
 *
 * \param[in,out] machine The machine.
 * \param[in] program_term The term to evaluate.
 * \param[out] out On \ref PRV_STEP_DONE, the result.
 * \param[out] host_error On a host failure, the error code.
 *
 * \return The outcome; never \ref PRV_STEP_CONTINUE.
 */
static step_outcome_t
run_machine(
  machine_t*                   machine,
  const cardano_uplc_term_t*   program_term,
  const cardano_uplc_value_t** out,
  cardano_error_t*             host_error)
{
  cardano_uplc_arena_t*       arena     = machine->arena;
  const cardano_uplc_term_t*  term      = program_term;
  const cardano_uplc_env_t*   env       = NULL;
  const cardano_uplc_value_t* value     = NULL;
  cardano_uplc_frame_t*       top       = NULL;
  uint64_t                    unflushed = machine->acc.slippage;

  top = grow_stack(machine, NULL, (size_t)1);

  if (top == NULL)
  {
    *host_error = CARDANO_ERROR_MEMORY_ALLOCATION_FAILED;

    return PRV_STEP_SCRIPT_ERROR;
  }

  top->kind = CARDANO_UPLC_FRAME_NO_FRAME;
  ++top;

  while (true)
  {
    const cardano_uplc_value_t* function = NULL;
    const cardano_uplc_value_t* argument = NULL;
    step_outcome_t              outcome  = PRV_STEP_CONTINUE;

    /* Compute: descend until there is a value, or a function with its argument. */
    value = NULL;

    while ((value == NULL) && (function == NULL))
    {
      // cppcheck-suppress nullPointerRedundantCheck; Reason: the return loop below only ends with a term
      switch (term->kind)
      {
        case CARDANO_UPLC_TERM_VAR:
        case CARDANO_UPLC_TERM_LAMBDA:
        case CARDANO_UPLC_TERM_DELAY:
        case CARDANO_UPLC_TERM_CONSTANT:
        case CARDANO_UPLC_TERM_BUILTIN:
        {
          outcome = compute_simple(machine, term, env, &unflushed, &value, host_error);

          if (outcome != PRV_STEP_CONTINUE)
          {
            return outcome;
          }

          break;
        }

        case CARDANO_UPLC_TERM_APPLY:
        {
          if (!count_step(machine, CARDANO_UPLC_STEP_KIND_APPLY, &unflushed))
          {
            return PRV_STEP_OUT_OF_BUDGET;
          }

          top = reserve_frames(machine, top, (size_t)1);

          if (top == NULL)
          {
            *host_error = CARDANO_ERROR_MEMORY_ALLOCATION_FAILED;

            return PRV_STEP_SCRIPT_ERROR;
          }

          outcome = compute_simple(machine, term->as.apply.function, env, &unflushed, &function, host_error);

          if (outcome != PRV_STEP_CONTINUE)
          {
            return outcome;
          }

          if (function == NULL)
          {
            top->kind    = CARDANO_UPLC_FRAME_AWAIT_FUN_TERM;
            top->env     = env;
            top->as.term = term->as.apply.argument;
            ++top;

            term = term->as.apply.function;
          }
          else
          {
            outcome = compute_simple(machine, term->as.apply.argument, env, &unflushed, &argument, host_error);

            if (outcome != PRV_STEP_CONTINUE)
            {
              return outcome;
            }

            if (argument == NULL)
            {
              top->kind     = CARDANO_UPLC_FRAME_AWAIT_ARG;
              top->as.value = function;
              ++top;

              function = NULL;
              term     = term->as.apply.argument;
            }
          }

          break;
        }

        case CARDANO_UPLC_TERM_FORCE:
        {
          if (!count_step(machine, CARDANO_UPLC_STEP_KIND_FORCE, &unflushed))
          {
            return PRV_STEP_OUT_OF_BUDGET;
          }

          top = reserve_frames(machine, top, (size_t)1);

          if (top == NULL)
          {
            *host_error = CARDANO_ERROR_MEMORY_ALLOCATION_FAILED;

            return PRV_STEP_SCRIPT_ERROR;
          }

          top->kind = CARDANO_UPLC_FRAME_FORCE;
          ++top;

          term = term->as.unary;

          break;
        }

        case CARDANO_UPLC_TERM_CONSTR:
        {
          const size_t field_count = term->as.constr.field_count;

          if (!count_step(machine, CARDANO_UPLC_STEP_KIND_CONSTR, &unflushed))
          {
            return PRV_STEP_OUT_OF_BUDGET;
          }

          if (field_count == (size_t)0)
          {
            cardano_uplc_value_t* constr = NULL;

            *host_error = cardano_uplc_value_new_constr(arena, term->as.constr.tag, NULL, (size_t)0, &constr);

            if (*host_error != CARDANO_SUCCESS)
            {
              return PRV_STEP_SCRIPT_ERROR;
            }

            value = constr;
          }
          else
          {
            const cardano_uplc_value_t** resolved = (const cardano_uplc_value_t**)cardano_uplc_int_arena_node(arena, field_count * sizeof(*resolved));

            top = (resolved == NULL) ? NULL : reserve_frames(machine, top, (size_t)1);

            if (top == NULL)
            {
              *host_error = CARDANO_ERROR_MEMORY_ALLOCATION_FAILED;

              return PRV_STEP_SCRIPT_ERROR;
            }

            top->kind     = CARDANO_UPLC_FRAME_CONSTR;
            top->index    = (size_t)0;
            top->env      = env;
            top->as.term  = term;
            top->resolved = resolved;
            ++top;

            term = term->as.constr.fields[0];
          }

          break;
        }

        case CARDANO_UPLC_TERM_CASE:
        {
          if (!count_step(machine, CARDANO_UPLC_STEP_KIND_CASE, &unflushed))
          {
            return PRV_STEP_OUT_OF_BUDGET;
          }

          top = reserve_frames(machine, top, (size_t)1);

          if (top == NULL)
          {
            *host_error = CARDANO_ERROR_MEMORY_ALLOCATION_FAILED;

            return PRV_STEP_SCRIPT_ERROR;
          }

          top->kind    = CARDANO_UPLC_FRAME_CASES;
          top->env     = env;
          top->as.term = term;
          ++top;

          term = term->as.cases.scrutinee;

          break;
        }

        case CARDANO_UPLC_TERM_ERROR:
        default:
        {
          return PRV_STEP_SCRIPT_ERROR;
        }
      }
    }

    /* Return: feed the value to frames until one needs another term computed. */
    term = NULL;

    while (term == NULL)
    {
      if (function == NULL)
      {
        if (value == NULL)
        {
          *host_error = CARDANO_ERROR_POINTER_IS_NULL;

          return PRV_STEP_SCRIPT_ERROR;
        }

        --top;

        switch (top->kind)
        {
          case CARDANO_UPLC_FRAME_AWAIT_FUN_TERM:
          {
            const cardano_uplc_term_t* argument_term = top->as.term;

            env     = top->env;
            outcome = compute_simple(machine, argument_term, env, &unflushed, &argument, host_error);

            if (outcome != PRV_STEP_CONTINUE)
            {
              return outcome;
            }

            if (argument != NULL)
            {
              function = value;
            }
            else
            {
              term = argument_term;

              top->kind     = CARDANO_UPLC_FRAME_AWAIT_ARG;
              top->as.value = value;
              ++top;
            }

            break;
          }

          case CARDANO_UPLC_FRAME_AWAIT_ARG:
          {
            function = top->as.value;
            argument = value;

            break;
          }

          case CARDANO_UPLC_FRAME_AWAIT_FUN_VALUE:
          {
            function = value;
            argument = top->as.value;

            break;
          }

          case CARDANO_UPLC_FRAME_FORCE:
          {
            if (value->kind == CARDANO_UPLC_VALUE_DELAY)
            {
              term = value->as.delay.body;
              env  = value->as.delay.env;
            }
            else if ((value->kind == CARDANO_UPLC_VALUE_BUILTIN) && accepts_force(value))
            {
              /* Every builtin takes at least one argument, so a force never saturates it. */
              value = extend_builtin(arena, value, value->as.builtin.forces + (size_t)1, NULL);

              if (value == NULL)
              {
                *host_error = CARDANO_ERROR_MEMORY_ALLOCATION_FAILED;

                return PRV_STEP_SCRIPT_ERROR;
              }
            }
            else
            {
              return PRV_STEP_SCRIPT_ERROR;
            }

            break;
          }

          case CARDANO_UPLC_FRAME_CONSTR:
          {
            const cardano_uplc_term_t* constr_term = top->as.term;

            top->resolved[top->index] = value;
            top->index                += (size_t)1;

            if (top->index < constr_term->as.constr.field_count)
            {
              term = constr_term->as.constr.fields[top->index];
              env  = top->env;
              ++top;
            }
            else
            {
              cardano_uplc_value_t* constr = NULL;

              *host_error = cardano_uplc_value_new_constr(arena, constr_term->as.constr.tag, top->resolved, top->index, &constr);

              if (*host_error != CARDANO_SUCCESS)
              {
                return PRV_STEP_SCRIPT_ERROR;
              }

              value = constr;
            }

            break;
          }

          case CARDANO_UPLC_FRAME_CASES:
          {
            const cardano_uplc_term_t* cases = top->as.term;
            // cppcheck-suppress misra-c2012-9.3; Reason: both elements are initialized
            const cardano_uplc_value_t*        constant_fields[2] = { NULL, NULL };
            const cardano_uplc_value_t* const* fields             = constant_fields;
            size_t                             field_count        = (size_t)0;
            size_t                             branch             = (size_t)0;

            env = top->env;

            if (value->kind == CARDANO_UPLC_VALUE_CONSTR)
            {
              if (value->as.constr.tag >= (uint64_t)cases->as.cases.branch_count)
              {
                return PRV_STEP_SCRIPT_ERROR;
              }

              branch      = (size_t)value->as.constr.tag;
              fields      = value->as.constr.fields;
              field_count = value->as.constr.field_count;
            }
            else if (value->kind == CARDANO_UPLC_VALUE_CONSTANT)
            {
              if (case_on_constant(machine, cases, value->as.constant, constant_fields, &field_count, &branch, host_error) != PRV_STEP_CONTINUE)
              {
                return PRV_STEP_SCRIPT_ERROR;
              }
            }
            else
            {
              return PRV_STEP_SCRIPT_ERROR;
            }

            top = reserve_frames(machine, top, field_count);

            if (top == NULL)
            {
              *host_error = CARDANO_ERROR_MEMORY_ALLOCATION_FAILED;

              return PRV_STEP_SCRIPT_ERROR;
            }

            /* The first field is applied first, so it ends up on top. */
            for (size_t i = field_count; i > (size_t)0; --i)
            {
              top->kind     = CARDANO_UPLC_FRAME_AWAIT_FUN_VALUE;
              top->as.value = fields[i - (size_t)1];
              ++top;
            }

            term = cases->as.cases.branches[branch];

            break;
          }

          case CARDANO_UPLC_FRAME_NO_FRAME:
          default:
          {
            *out = value;

            return PRV_STEP_DONE;
          }
        }
      }

      if (function != NULL)
      {
        if (function->kind == CARDANO_UPLC_VALUE_LAMBDA)
        {
          env = cardano_uplc_int_env_push(arena, function->as.lambda.env, argument);

          if (env == NULL)
          {
            *host_error = CARDANO_ERROR_MEMORY_ALLOCATION_FAILED;

            return PRV_STEP_SCRIPT_ERROR;
          }

          term = function->as.lambda.body;
        }
        else if (function->kind == CARDANO_UPLC_VALUE_BUILTIN)
        {
          const cardano_uplc_value_t* result = NULL;

          outcome = apply_builtin(machine, function, argument, &result, host_error);

          if (outcome != PRV_STEP_CONTINUE)
          {
            return outcome;
          }

          value = result;
        }
        else
        {
          return PRV_STEP_SCRIPT_ERROR;
        }

        function = NULL;
      }
    }
  }
}

/* DISCHARGE ****************************************************************/

/**
 * \brief Upper bound on the nesting depth the discharge traversal will follow.
 *
 * \c with_env and \c discharge_value are mutually recursive over a
 * result value that can be arbitrarily deep on attacker-controlled input, so the
 * recursion is capped to keep the worst case well inside the C stack. Past this
 * depth the traversal stops with \ref CARDANO_ERROR_ILLEGAL_STATE, a host-side
 * resource limit rather than a script outcome. The value mirrors the decoder's
 * \c FLAT_TERM_MAX_DEPTH ceiling in \c flat_decode.c.
 */
enum
{
  PRV_DISCHARGE_MAX_DEPTH = 4096
};

/**
 * \brief Upper bound on the size of a discharged term.
 *
 * A value may be shared any number of times, and discharging copies it at every
 * occurrence, so the term can be exponentially larger than the value. The budget
 * does not pay for this work, so it is capped here. Each term node counts one
 * unit and each constant counts its size in 8-byte words. Past this size the
 * traversal stops with \ref CARDANO_ERROR_ILLEGAL_STATE.
 */
enum
{
  PRV_DISCHARGE_MAX_SIZE = 1048576
};

/**
 * \brief The state shared by one discharge traversal.
 */
typedef struct discharge_context_t
{
    cardano_uplc_arena_t* arena;
    size_t                remaining;
} discharge_context_t;

/**
 * \brief Charges a discharged item against the size allowance.
 *
 * \param[in,out] context The discharge state.
 * \param[in] size The size of the item.
 *
 * \return \c true when the item fits, \c false when the allowance is exhausted.
 */
static bool
charge_discharge(discharge_context_t* context, const size_t size)
{
  if (size > context->remaining)
  {
    return false;
  }

  context->remaining -= size;

  return true;
}

/**
 * \brief Charges a constant and everything nested in it against the size allowance.
 *
 * The ex-mem size is not used for containers because it counts empty containers
 * as zero, nor for data because it is memoized in the nodes and saturates only at
 * the largest integer. The walk stops as soon as the allowance is exhausted.
 *
 * \param[in,out] context The discharge state.
 * \param[in] constant The constant to charge.
 *
 * \return \ref CARDANO_SUCCESS when the constant fits, \ref CARDANO_ERROR_ILLEGAL_STATE
 *         when the allowance is exhausted, or \ref CARDANO_ERROR_MEMORY_ALLOCATION_FAILED.
 */
static cardano_error_t
charge_constant(discharge_context_t* context, const cardano_uplc_constant_t* constant)
{
  cardano_error_t result = charge_discharge(context, (size_t)1) ? CARDANO_SUCCESS : CARDANO_ERROR_ILLEGAL_STATE;

  if ((constant == NULL) || (result != CARDANO_SUCCESS))
  {
    return result;
  }

  switch (constant->kind)
  {
    case CARDANO_UPLC_TYPE_LIST:
    case CARDANO_UPLC_TYPE_ARRAY:
    case CARDANO_UPLC_TYPE_VALUE:
    {
      size_t i = (size_t)0;

      for (i = (size_t)0; (result == CARDANO_SUCCESS) && (i < constant->as.list.count); ++i)
      {
        // cppcheck-suppress misra-c2012-17.2; Reason: bounded-depth recursion limited by program/data nesting and the execution budget
        result = charge_constant(context, constant->as.list.items[i]);
      }

      break;
    }
    case CARDANO_UPLC_TYPE_PAIR:
    {
      // cppcheck-suppress misra-c2012-17.2; Reason: bounded-depth recursion limited by program/data nesting and the execution budget
      result = charge_constant(context, constant->as.pair.fst);

      if (result == CARDANO_SUCCESS)
      {
        // cppcheck-suppress misra-c2012-17.2; Reason: bounded-depth recursion limited by program/data nesting and the execution budget
        result = charge_constant(context, constant->as.pair.snd);
      }

      break;
    }
    case CARDANO_UPLC_TYPE_DATA:
    {
      result = cardano_uplc_int_data_charge_size(constant->as.data, &context->remaining);

      break;
    }
    default:
    {
      if (!charge_discharge(context, (size_t)cardano_uplc_constant_ex_mem(constant, true)))
      {
        result = CARDANO_ERROR_ILLEGAL_STATE;
      }

      break;
    }
  }

  return result;
}

static cardano_error_t
discharge_value(discharge_context_t* context, size_t depth, const cardano_uplc_value_t* value, const cardano_uplc_term_t** out);

/**
 * \brief Re-discharges a body term, substituting environment values for the free
 *        variables it does not itself bind.
 *
 * Walks \p term counting the binders entered along the way (\p lam_cnt). A
 * variable bound by one of those binders is left as-is; a deeper variable is
 * resolved in \p env and the bound value is discharged in its place.
 *
 * \param[in,out] context The arena of the rebuilt term and the remaining size allowance.
 * \param[in] depth The current discharge nesting depth.
 * \param[in] lam_cnt The number of binders entered since the discharge root.
 * \param[in] env The environment the closure captured.
 * \param[in] term The term to re-discharge.
 * \param[out] out On success, the rebuilt term.
 *
 * \return \ref CARDANO_SUCCESS on success,
 *         \ref CARDANO_ERROR_MEMORY_ALLOCATION_FAILED if the arena cannot serve a
 *         node, or \ref CARDANO_ERROR_ILLEGAL_STATE past
 *         \ref PRV_DISCHARGE_MAX_DEPTH or \ref PRV_DISCHARGE_MAX_SIZE.
 */
static cardano_error_t
with_env(
  discharge_context_t*        context,
  size_t                      depth,
  uint64_t                    lam_cnt,
  const cardano_uplc_env_t*   env,
  const cardano_uplc_term_t*  term,
  const cardano_uplc_term_t** out)
{
  cardano_error_t error = CARDANO_SUCCESS;

  if ((depth > (size_t)PRV_DISCHARGE_MAX_DEPTH) || !charge_discharge(context, (size_t)1))
  {
    return CARDANO_ERROR_ILLEGAL_STATE;
  }

  switch (term->kind)
  {
    case CARDANO_UPLC_TERM_VAR:
    {
      if (lam_cnt >= term->as.var_index)
      {
        *out = term;
        return CARDANO_SUCCESS;
      }
      else
      {
        const cardano_uplc_value_t* bound = NULL;

        if (cardano_uplc_env_lookup(env, term->as.var_index - lam_cnt, &bound) == CARDANO_SUCCESS)
        {
          // cppcheck-suppress misra-c2012-17.2; Reason: bounded-depth recursion limited by program/data nesting and the execution budget
          return discharge_value(context, depth + (size_t)1, bound, out);
        }

        *out = term;
        return CARDANO_SUCCESS;
      }

      break;
    }

    case CARDANO_UPLC_TERM_LAMBDA:
    {
      const cardano_uplc_term_t* body   = NULL;
      cardano_uplc_term_t*       result = NULL;

      // cppcheck-suppress misra-c2012-17.2; Reason: bounded-depth recursion limited by program/data nesting and the execution budget
      error = with_env(context, depth + (size_t)1, lam_cnt + (uint64_t)1, env, term->as.unary, &body);

      if (error != CARDANO_SUCCESS)
      {
        return error;
      }

      error = cardano_uplc_term_new_lambda(context->arena, body, &result);

      if (error != CARDANO_SUCCESS)
      {
        return error;
      }

      *out = result;

      return CARDANO_SUCCESS;
    }

    case CARDANO_UPLC_TERM_DELAY:
    {
      const cardano_uplc_term_t* body   = NULL;
      cardano_uplc_term_t*       result = NULL;

      // cppcheck-suppress misra-c2012-17.2; Reason: bounded-depth recursion limited by program/data nesting and the execution budget
      error = with_env(context, depth + (size_t)1, lam_cnt, env, term->as.unary, &body);

      if (error != CARDANO_SUCCESS)
      {
        return error;
      }

      error = cardano_uplc_term_new_delay(context->arena, body, &result);

      if (error != CARDANO_SUCCESS)
      {
        return error;
      }

      *out = result;

      return CARDANO_SUCCESS;
    }

    case CARDANO_UPLC_TERM_FORCE:
    {
      const cardano_uplc_term_t* body   = NULL;
      cardano_uplc_term_t*       result = NULL;

      // cppcheck-suppress misra-c2012-17.2; Reason: bounded-depth recursion limited by program/data nesting and the execution budget
      error = with_env(context, depth + (size_t)1, lam_cnt, env, term->as.unary, &body);

      if (error != CARDANO_SUCCESS)
      {
        return error;
      }

      error = cardano_uplc_term_new_force(context->arena, body, &result);

      if (error != CARDANO_SUCCESS)
      {
        return error;
      }

      *out = result;

      return CARDANO_SUCCESS;
    }

    case CARDANO_UPLC_TERM_APPLY:
    {
      const cardano_uplc_term_t* function = NULL;
      const cardano_uplc_term_t* argument = NULL;
      cardano_uplc_term_t*       result   = NULL;

      // cppcheck-suppress misra-c2012-17.2; Reason: bounded-depth recursion limited by program/data nesting and the execution budget
      error = with_env(context, depth + (size_t)1, lam_cnt, env, term->as.apply.function, &function);

      if (error != CARDANO_SUCCESS)
      {
        return error;
      }

      // cppcheck-suppress misra-c2012-17.2; Reason: bounded-depth recursion limited by program/data nesting and the execution budget
      error = with_env(context, depth + (size_t)1, lam_cnt, env, term->as.apply.argument, &argument);

      if (error != CARDANO_SUCCESS)
      {
        return error;
      }

      error = cardano_uplc_term_new_apply(context->arena, function, argument, &result);

      if (error != CARDANO_SUCCESS)
      {
        return error;
      }

      *out = result;

      return CARDANO_SUCCESS;
    }

    case CARDANO_UPLC_TERM_CONSTR:
    {
      const cardano_uplc_term_t** fields = NULL;
      cardano_uplc_term_t*        result = NULL;

      if (term->as.constr.field_count > (size_t)0)
      {
        size_t i;

        fields = (const cardano_uplc_term_t**)cardano_uplc_arena_alloc(
          context->arena,
          sizeof(const cardano_uplc_term_t*) * term->as.constr.field_count,
          0U);

        if (fields == NULL)
        {
          return CARDANO_ERROR_MEMORY_ALLOCATION_FAILED;
        }

        for (i = (size_t)0; i < term->as.constr.field_count; ++i)
        {
          // cppcheck-suppress misra-c2012-17.2; Reason: bounded-depth recursion limited by program/data nesting and the execution budget
          error = with_env(context, depth + (size_t)1, lam_cnt, env, term->as.constr.fields[i], &fields[i]);

          if (error != CARDANO_SUCCESS)
          {
            return error;
          }
        }
      }

      error = cardano_uplc_term_new_constr(context->arena, term->as.constr.tag, fields, term->as.constr.field_count, &result);

      if (error != CARDANO_SUCCESS)
      {
        return error;
      }

      *out = result;

      return CARDANO_SUCCESS;
    }

    case CARDANO_UPLC_TERM_CASE:
    {
      const cardano_uplc_term_t*  scrutinee = NULL;
      const cardano_uplc_term_t** branches  = NULL;
      cardano_uplc_term_t*        result    = NULL;

      // cppcheck-suppress misra-c2012-17.2; Reason: bounded-depth recursion limited by program/data nesting and the execution budget
      error = with_env(context, depth + (size_t)1, lam_cnt, env, term->as.cases.scrutinee, &scrutinee);

      if (error != CARDANO_SUCCESS)
      {
        return error;
      }

      if (term->as.cases.branch_count > (size_t)0)
      {
        size_t i;

        branches = (const cardano_uplc_term_t**)cardano_uplc_arena_alloc(
          context->arena,
          sizeof(const cardano_uplc_term_t*) * term->as.cases.branch_count,
          0U);

        if (branches == NULL)
        {
          return CARDANO_ERROR_MEMORY_ALLOCATION_FAILED;
        }

        for (i = (size_t)0; i < term->as.cases.branch_count; ++i)
        {
          // cppcheck-suppress misra-c2012-17.2; Reason: bounded-depth recursion limited by program/data nesting and the execution budget
          error = with_env(context, depth + (size_t)1, lam_cnt, env, term->as.cases.branches[i], &branches[i]);

          if (error != CARDANO_SUCCESS)
          {
            return error;
          }
        }
      }

      error = cardano_uplc_term_new_case(context->arena, scrutinee, branches, term->as.cases.branch_count, &result);

      if (error != CARDANO_SUCCESS)
      {
        return error;
      }

      *out = result;

      return CARDANO_SUCCESS;
    }

    case CARDANO_UPLC_TERM_CONSTANT:
    {
      error = charge_constant(context, term->as.constant);

      if (error != CARDANO_SUCCESS)
      {
        return error;
      }

      *out = term;

      return CARDANO_SUCCESS;
    }

    case CARDANO_UPLC_TERM_BUILTIN:
    case CARDANO_UPLC_TERM_ERROR:
    default:
    {
      *out = term;
      return CARDANO_SUCCESS;
    }
  }
}

/**
 * \brief Converts a final CEK value back into a term for the result.
 *
 * A constant becomes a constant term; a delay or lambda closure rebuilds its term
 * and re-discharges its captured environment into the body; a builtin rebuilds the
 * builtin applied to its forces and arguments; a constr discharges each field.
 *
 * \param[in,out] context The arena of the result term and the remaining size allowance.
 * \param[in] depth The current discharge nesting depth.
 * \param[in] value The value to discharge.
 * \param[out] out On success, the discharged term.
 *
 * \return \ref CARDANO_SUCCESS on success,
 *         \ref CARDANO_ERROR_MEMORY_ALLOCATION_FAILED if the arena cannot serve a
 *         node, or \ref CARDANO_ERROR_ILLEGAL_STATE past
 *         \ref PRV_DISCHARGE_MAX_DEPTH or \ref PRV_DISCHARGE_MAX_SIZE.
 */
static cardano_error_t
discharge_value(
  discharge_context_t*        context,
  size_t                      depth,
  const cardano_uplc_value_t* value,
  const cardano_uplc_term_t** out)
{
  cardano_error_t error = CARDANO_SUCCESS;

  if ((depth > (size_t)PRV_DISCHARGE_MAX_DEPTH) || !charge_discharge(context, (size_t)1))
  {
    return CARDANO_ERROR_ILLEGAL_STATE;
  }

  switch (value->kind)
  {
    case CARDANO_UPLC_VALUE_CONSTANT:
    {
      cardano_uplc_term_t* result = NULL;

      error = charge_constant(context, value->as.constant);

      if (error != CARDANO_SUCCESS)
      {
        return error;
      }

      error = cardano_uplc_term_new_constant(context->arena, value->as.constant, &result);

      if (error != CARDANO_SUCCESS)
      {
        return error;
      }

      *out = result;

      return CARDANO_SUCCESS;
    }

    case CARDANO_UPLC_VALUE_DELAY:
    {
      cardano_uplc_term_t* delay = NULL;

      error = cardano_uplc_term_new_delay(context->arena, value->as.delay.body, &delay);

      if (error != CARDANO_SUCCESS)
      {
        return error;
      }

      // cppcheck-suppress misra-c2012-17.2; Reason: bounded-depth recursion limited by program/data nesting and the execution budget
      return with_env(context, depth + (size_t)1, (uint64_t)0, value->as.delay.env, delay, out);
    }

    case CARDANO_UPLC_VALUE_LAMBDA:
    {
      const cardano_uplc_term_t* discharged_body = NULL;
      cardano_uplc_term_t*       result          = NULL;

      // cppcheck-suppress misra-c2012-17.2; Reason: bounded-depth recursion limited by program/data nesting and the execution budget
      error = with_env(context, depth + (size_t)1, (uint64_t)1, value->as.lambda.env, value->as.lambda.body, &discharged_body);

      if (error != CARDANO_SUCCESS)
      {
        return error;
      }

      error = cardano_uplc_term_new_lambda(context->arena, discharged_body, &result);

      if (error != CARDANO_SUCCESS)
      {
        return error;
      }

      *out = result;

      return CARDANO_SUCCESS;
    }

    case CARDANO_UPLC_VALUE_BUILTIN:
    {
      cardano_uplc_term_t*       builtin_term = NULL;
      const cardano_uplc_term_t* term         = NULL;
      size_t                     i            = (size_t)0;
      const size_t               spine        = value->as.builtin.forces + value->as.builtin.arg_count;

      // The forces and arguments nest: every one of them adds a level to the rebuilt term.
      if ((spine > (size_t)PRV_DISCHARGE_MAX_DEPTH) || ((depth + spine) > (size_t)PRV_DISCHARGE_MAX_DEPTH) || !charge_discharge(context, spine))
      {
        return CARDANO_ERROR_ILLEGAL_STATE;
      }

      error = cardano_uplc_term_new_builtin(context->arena, value->as.builtin.func, &builtin_term);

      if (error != CARDANO_SUCCESS)
      {
        return error;
      }

      term = builtin_term;

      for (i = (size_t)0; i < value->as.builtin.forces; ++i)
      {
        cardano_uplc_term_t* force_term = NULL;

        error = cardano_uplc_term_new_force(context->arena, term, &force_term);

        if (error != CARDANO_SUCCESS)
        {
          return error;
        }

        term = force_term;
      }

      for (i = (size_t)0; i < value->as.builtin.arg_count; ++i)
      {
        const cardano_uplc_term_t* arg_term = NULL;
        cardano_uplc_term_t*       apply    = NULL;

        // cppcheck-suppress misra-c2012-17.2; Reason: bounded-depth recursion limited by program/data nesting and the execution budget
        error = discharge_value(context, depth + (value->as.builtin.arg_count - i), value->as.builtin.args[i], &arg_term);

        if (error != CARDANO_SUCCESS)
        {
          return error;
        }

        error = cardano_uplc_term_new_apply(context->arena, term, arg_term, &apply);

        if (error != CARDANO_SUCCESS)
        {
          return error;
        }

        term = apply;
      }

      *out = term;

      return CARDANO_SUCCESS;
    }

    case CARDANO_UPLC_VALUE_CONSTR:
    {
      const cardano_uplc_term_t** fields = NULL;
      cardano_uplc_term_t*        result = NULL;

      if (value->as.constr.field_count > (size_t)0)
      {
        size_t i;

        fields = (const cardano_uplc_term_t**)cardano_uplc_arena_alloc(
          context->arena,
          sizeof(const cardano_uplc_term_t*) * value->as.constr.field_count,
          0U);

        if (fields == NULL)
        {
          return CARDANO_ERROR_MEMORY_ALLOCATION_FAILED;
        }

        for (i = (size_t)0; i < value->as.constr.field_count; ++i)
        {
          // cppcheck-suppress misra-c2012-17.2; Reason: bounded-depth recursion limited by program/data nesting and the execution budget
          error = discharge_value(context, depth + (size_t)1, value->as.constr.fields[i], &fields[i]);

          if (error != CARDANO_SUCCESS)
          {
            return error;
          }
        }
      }

      error = cardano_uplc_term_new_constr(context->arena, value->as.constr.tag, fields, value->as.constr.field_count, &result);

      if (error != CARDANO_SUCCESS)
      {
        return error;
      }

      *out = result;

      return CARDANO_SUCCESS;
    }

    default:
    {
      return CARDANO_ERROR_INVALID_ARGUMENT;
    }
  }
}

/* EVALUATE *****************************************************************/

/**
 * \brief Reports whether \c case may scrutinise a Data constant.
 *
 * Mirrors the ledger's caser choice: casing on Data needs protocol version 12 or
 * later and a program version of 1.2.0 or later; below either bound the caser
 * without Data applies
 * (plutus-ledger-api/src/PlutusLedgerApi/Common/Eval.hs, \c defaultCaserBuiltinFor).
 *
 * \param[in] protocol_major The major protocol version the program is evaluated under.
 * \param[in] program The program being evaluated.
 *
 * \return \c true when casing on Data is available, \c false otherwise.
 */
static bool
case_on_data_available(uint64_t protocol_major, const cardano_uplc_program_t* program)
{
  if (protocol_major < CASE_ON_DATA_PROTOCOL_VERSION)
  {
    return false;
  }

  if (program->version_major != CASE_ON_DATA_PLC_VERSION_MAJOR)
  {
    return program->version_major > CASE_ON_DATA_PLC_VERSION_MAJOR;
  }

  return program->version_minor >= CASE_ON_DATA_PLC_VERSION_MINOR;
}

/**
 * \brief Maps a machine version to the matching cost-model version.
 *
 * \param[in] version The machine version to map.
 *
 * \return The cost-model version selecting the default tables; an unrecognized
 *         machine version maps to V3.
 */
static cardano_uplc_cost_model_version_t
cost_model_version(cardano_uplc_machine_version_t version)
{
  switch (version)
  {
    case CARDANO_UPLC_MACHINE_VERSION_V1:
    {
      return CARDANO_UPLC_COST_MODEL_VERSION_V1;
    }

    case CARDANO_UPLC_MACHINE_VERSION_V2:
    {
      return CARDANO_UPLC_COST_MODEL_VERSION_V2;
    }

    case CARDANO_UPLC_MACHINE_VERSION_V3:
    default:
    {
      return CARDANO_UPLC_COST_MODEL_VERSION_V3;
    }
  }
}

/**
 * \brief Maps a machine version to the matching builtin language version.
 *
 * \param[in] version The machine version to map.
 *
 * \return The builtin language version; an unrecognized machine version maps to V3.
 */
static cardano_uplc_lang_version_t
lang_version(cardano_uplc_machine_version_t version)
{
  switch (version)
  {
    case CARDANO_UPLC_MACHINE_VERSION_V1:
    {
      return CARDANO_UPLC_LANG_VERSION_V1;
    }

    case CARDANO_UPLC_MACHINE_VERSION_V2:
    {
      return CARDANO_UPLC_LANG_VERSION_V2;
    }

    case CARDANO_UPLC_MACHINE_VERSION_V3:
    default:
    {
      return CARDANO_UPLC_LANG_VERSION_V3;
    }
  }
}

/**
 * \brief Builds the default full cost model for a machine version.
 *
 * Pairs the default machine-step costs with the default per-builtin costing
 * functions for the version. The machine-step component equals
 * \ref cardano_uplc_machine_costs_default for the version, so the step loop charges
 * the same budgets as before this model was threaded through.
 *
 * \param[in] version The machine version selecting the tables.
 *
 * \return The default full cost model for \p version.
 */
static cardano_uplc_cost_model_t
cost_model_for_version(cardano_uplc_machine_version_t version)
{
  cardano_uplc_cost_model_t         model;
  cardano_uplc_cost_model_version_t cost_version = cost_model_version(version);

  model.machine = cardano_uplc_machine_costs_default(cost_version);

  switch (cost_version)
  {
    case CARDANO_UPLC_COST_MODEL_VERSION_V1:
    {
      model.builtins = cardano_uplc_builtin_costs_v1();
      break;
    }

    case CARDANO_UPLC_COST_MODEL_VERSION_V2:
    {
      model.builtins = cardano_uplc_builtin_costs_v2();
      break;
    }

    case CARDANO_UPLC_COST_MODEL_VERSION_V3:
    case CARDANO_UPLC_COST_MODEL_VERSION_V4:
    default:
    {
      model.builtins = cardano_uplc_builtin_costs_v3();
      break;
    }
  }

  return model;
}

cardano_error_t
cardano_uplc_int_evaluate_to_value(
  cardano_uplc_arena_t*            arena,
  const cardano_uplc_program_t*    program,
  const cardano_uplc_cost_model_t* cost_model,
  cardano_uplc_builtin_semantics_t semantics,
  uint64_t                         protocol_major,
  cardano_uplc_budget_t            initial_budget,
  cardano_uplc_eval_result_t*      out)
{
  machine_t                   machine;
  const cardano_uplc_value_t* value   = NULL;
  cardano_error_t             error   = CARDANO_SUCCESS;
  step_outcome_t              outcome = PRV_STEP_DONE;

  if ((arena == NULL) || (program == NULL) || (program->term == NULL) || (cost_model == NULL) || (out == NULL))
  {
    return CARDANO_ERROR_POINTER_IS_NULL;
  }

  machine.arena          = arena;
  machine.initial        = initial_budget;
  machine.builtin_costs  = &cost_model->builtins;
  machine.semantics      = semantics;
  machine.protocol_major = protocol_major;
  machine.case_on_data   = case_on_data_available(protocol_major, program);
  machine.stack_base     = NULL;
  machine.stack_end      = NULL;

  error = cardano_uplc_step_accumulator_init(&machine.acc, &cost_model->machine);

  if (error != CARDANO_SUCCESS)
  {
    return error;
  }

  error = cardano_uplc_step_accumulator_charge_startup(&machine.acc);

  if (error != CARDANO_SUCCESS)
  {
    return error;
  }

  if (cardano_uplc_step_accumulator_is_exhausted(&machine.acc, machine.initial))
  {
    out->status = CARDANO_UPLC_EVAL_OUT_OF_BUDGET;
    out->spent  = cardano_uplc_step_accumulator_spent(&machine.acc);
    out->result = NULL;
    out->value  = NULL;

    return CARDANO_SUCCESS;
  }

  outcome = run_machine(&machine, program->term, &value, &error);

  if (error != CARDANO_SUCCESS)
  {
    return error;
  }

  if (outcome == PRV_STEP_OUT_OF_BUDGET)
  {
    out->status = CARDANO_UPLC_EVAL_OUT_OF_BUDGET;
    out->spent  = cardano_uplc_step_accumulator_spent(&machine.acc);
    out->result = NULL;
    out->value  = NULL;

    return CARDANO_SUCCESS;
  }

  error = cardano_uplc_step_accumulator_flush(&machine.acc);

  if (error != CARDANO_SUCCESS)
  {
    return error;
  }

  if (cardano_uplc_step_accumulator_is_exhausted(&machine.acc, machine.initial))
  {
    out->status = CARDANO_UPLC_EVAL_OUT_OF_BUDGET;
    out->spent  = cardano_uplc_step_accumulator_spent(&machine.acc);
    out->result = NULL;
    out->value  = NULL;

    return CARDANO_SUCCESS;
  }

  if (outcome == PRV_STEP_UNSUPPORTED_BUILTIN)
  {
    out->status = CARDANO_UPLC_EVAL_UNSUPPORTED_BUILTIN;
    out->spent  = cardano_uplc_step_accumulator_spent(&machine.acc);
    out->result = NULL;
    out->value  = NULL;

    return CARDANO_SUCCESS;
  }

  if (outcome != PRV_STEP_DONE)
  {
    out->status = CARDANO_UPLC_EVAL_ERROR_TERM;
    out->spent  = cardano_uplc_step_accumulator_spent(&machine.acc);
    out->result = NULL;
    out->value  = NULL;

    return CARDANO_SUCCESS;
  }

  out->status = CARDANO_UPLC_EVAL_SUCCESS;
  out->spent  = cardano_uplc_step_accumulator_spent(&machine.acc);
  out->result = NULL;
  out->value  = value;

  return CARDANO_SUCCESS;
}

cardano_error_t
cardano_uplc_int_discharge(
  cardano_uplc_arena_t*       arena,
  const cardano_uplc_value_t* value,
  const cardano_uplc_term_t** out)
{
  if ((arena == NULL) || (value == NULL) || (out == NULL))
  {
    return CARDANO_ERROR_POINTER_IS_NULL;
  }

  discharge_context_t context = { arena, (size_t)PRV_DISCHARGE_MAX_SIZE };

  return discharge_value(&context, (size_t)0, value, out);
}

cardano_error_t
cardano_uplc_int_evaluate_with_costs(
  cardano_uplc_arena_t*            arena,
  const cardano_uplc_program_t*    program,
  const cardano_uplc_cost_model_t* cost_model,
  cardano_uplc_builtin_semantics_t semantics,
  uint64_t                         protocol_major,
  cardano_uplc_budget_t            initial_budget,
  cardano_uplc_eval_result_t*      out)
{
  cardano_uplc_eval_result_t outcome;

  if (out == NULL)
  {
    return CARDANO_ERROR_POINTER_IS_NULL;
  }

  cardano_error_t error = cardano_uplc_int_evaluate_to_value(arena, program, cost_model, semantics, protocol_major, initial_budget, &outcome);

  if ((error == CARDANO_SUCCESS) && (outcome.status == CARDANO_UPLC_EVAL_SUCCESS))
  {
    error = cardano_uplc_int_discharge(arena, outcome.value, &outcome.result);
  }

  if (error == CARDANO_SUCCESS)
  {
    *out = outcome;
  }

  return error;
}

cardano_error_t
cardano_uplc_evaluate(
  cardano_uplc_arena_t*          arena,
  const cardano_uplc_program_t*  program,
  cardano_uplc_machine_version_t version,
  cardano_uplc_budget_t          initial_budget,
  cardano_uplc_eval_result_t*    out)
{
  const uint64_t                   VAN_ROSSEM_PROTOCOL_VERSION = 11U;
  cardano_uplc_cost_model_t        cost_model                  = cost_model_for_version(version);
  cardano_uplc_builtin_semantics_t semantics                   = cardano_uplc_builtin_semantics_for_language_and_protocol(
    lang_version(version),
    VAN_ROSSEM_PROTOCOL_VERSION);

  cardano_uplc_builtin_costs_select_division_shapes(&cost_model.builtins, semantics);

  return cardano_uplc_int_evaluate_with_costs(arena, program, &cost_model, semantics, VAN_ROSSEM_PROTOCOL_VERSION, initial_budget, out);
}
