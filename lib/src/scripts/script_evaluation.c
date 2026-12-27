/**
 * \file script_evaluation.c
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

/* INCLUDES ******************************************************************/

#include <cardano/scripts/script_evaluation.h>

#include <cardano/object.h>

#include "../allocators.h"
#include "../uplc/arena/uplc_arena.h"
#include "../uplc/ast/uplc_program.h"
#include "../uplc/cost/uplc_selected_cost_model.h"
#include "../uplc/machine/uplc_machine.h"

/* STRUCTURES ****************************************************************/

/**
 * \brief Owns the VM arena, the program version and the final value.
 */
struct cardano_script_evaluation_t
{
    cardano_object_t                   base;
    cardano_uplc_arena_t*              arena;
    cardano_uplc_program_t             program;
    const cardano_uplc_value_t*        value;
    cardano_script_evaluation_status_t status;
    cardano_uplc_budget_t              spent;
};

/* STATIC FUNCTIONS **********************************************************/

/**
 * \brief Releases the result and its arena.
 * \param object Result to destroy.
 */
static void
evaluation_deallocate(void* object)
{
  cardano_script_evaluation_t* evaluation = (cardano_script_evaluation_t*)object;

  cardano_uplc_arena_free(&evaluation->arena);
  _cardano_free(evaluation);
}

/* DEFINITIONS ****************************************************************/

cardano_error_t
cardano_script_evaluate(
  const byte_t*                     script_bytes,
  size_t                            script_size,
  cardano_plutus_language_version_t language,
  uint64_t                          protocol_major,
  const cardano_cost_model_t*       cost_model,
  const cardano_plutus_list_t*      parameters,
  int64_t                           cpu_budget,
  int64_t                           memory_budget,
  cardano_script_evaluation_t**     evaluation)
{
  if (evaluation == NULL)
  {
    return CARDANO_ERROR_POINTER_IS_NULL;
  }

  *evaluation = NULL;

  if ((script_bytes == NULL) || (cost_model == NULL))
  {
    return CARDANO_ERROR_POINTER_IS_NULL;
  }

  if ((cpu_budget < 0) || (memory_budget < 0) || (language < CARDANO_PLUTUS_LANGUAGE_VERSION_V1) || (language > CARDANO_PLUTUS_LANGUAGE_VERSION_V4))
  {
    return CARDANO_ERROR_INVALID_ARGUMENT;
  }

  cardano_plutus_language_version_t model_language;
  cardano_error_t                   error = cardano_cost_model_get_language(cost_model, &model_language);

  if (error != CARDANO_SUCCESS)
  {
    return error;
  }

  if (model_language != language)
  {
    return CARDANO_ERROR_INVALID_ARGUMENT;
  }

  cardano_uplc_selected_cost_model_t selected;

  error = cardano_uplc_select_cost_model(
    (cardano_uplc_lang_version_t)language,
    protocol_major,
    cardano_cost_model_get_costs(cost_model),
    cardano_cost_model_get_costs_size(cost_model),
    &selected);

  if (error != CARDANO_SUCCESS)
  {
    return error;
  }

  cardano_script_evaluation_t* result = _cardano_malloc(sizeof(cardano_script_evaluation_t));

  if (result == NULL)
  {
    return CARDANO_ERROR_MEMORY_ALLOCATION_FAILED;
  }

  *result                  = (cardano_script_evaluation_t) { 0 };
  result->base.ref_count   = 1U;
  result->base.deallocator = evaluation_deallocate;

  const cardano_uplc_program_t* program = NULL;

  error = cardano_uplc_arena_new(0U, &result->arena);

  if (error == CARDANO_SUCCESS)
  {
    error = cardano_uplc_program_from_ledger_script(
      result->arena,
      script_bytes,
      script_size,
      (cardano_uplc_lang_version_t)language,
      protocol_major,
      &program);
  }

  for (size_t i = 0U; (error == CARDANO_SUCCESS) && (i < cardano_plutus_list_get_length(parameters)); ++i)
  {
    cardano_plutus_data_t* parameter = NULL;
    cardano_plutus_data_t* borrowed  = NULL;

    error = cardano_plutus_list_get(parameters, i, &borrowed);

    if (error == CARDANO_SUCCESS)
    {
      error = cardano_plutus_data_deep_clone(borrowed, &parameter);
    }

    cardano_plutus_data_unref(&borrowed);

    if (error == CARDANO_SUCCESS)
    {
      cardano_uplc_program_t* applied = NULL;

      error   = cardano_uplc_program_apply_data(result->arena, program, parameter, &applied);
      program = applied;
    }

    cardano_plutus_data_unref(&parameter);
  }

  cardano_uplc_eval_result_t  outcome = { 0 };
  const cardano_uplc_budget_t budget  = { cpu_budget, memory_budget };

  if ((error == CARDANO_SUCCESS) && !cardano_uplc_int_program_can_run(program, (cardano_uplc_lang_version_t)language, protocol_major))
  {
    // The ledger fails such a script before it runs, so nothing is spent.
    outcome.status = CARDANO_UPLC_EVAL_ERROR_TERM;
  }
  else if (error == CARDANO_SUCCESS)
  {
    error = cardano_uplc_int_evaluate_to_value(
      result->arena,
      program,
      &selected.model,
      selected.semantics,
      protocol_major,
      budget,
      &outcome);
  }
  else
  {
    // The error is returned below.
  }

  if (error != CARDANO_SUCCESS)
  {
    cardano_script_evaluation_unref(&result);

    return error;
  }

  result->program      = *program;
  result->program.term = NULL;
  result->value        = outcome.value;
  result->spent        = outcome.spent;

  switch (outcome.status)
  {
    case CARDANO_UPLC_EVAL_SUCCESS:
    {
      result->status = CARDANO_SCRIPT_EVALUATION_SUCCESS;
      break;
    }
    case CARDANO_UPLC_EVAL_ERROR_TERM:
    {
      result->status = CARDANO_SCRIPT_EVALUATION_ERROR;
      break;
    }
    case CARDANO_UPLC_EVAL_OUT_OF_BUDGET:
    {
      result->status = CARDANO_SCRIPT_EVALUATION_OUT_OF_BUDGET;
      break;
    }
    case CARDANO_UPLC_EVAL_UNSUPPORTED_BUILTIN:
    {
      result->status = CARDANO_SCRIPT_EVALUATION_UNSUPPORTED_BUILTIN;
      break;
    }
    default:
    {
      cardano_script_evaluation_unref(&result);

      return CARDANO_ERROR_ILLEGAL_STATE;
    }
  }

  *evaluation = result;

  return CARDANO_SUCCESS;
}

cardano_script_evaluation_status_t
cardano_script_evaluation_get_status(const cardano_script_evaluation_t* evaluation)
{
  return (evaluation != NULL) ? evaluation->status : CARDANO_SCRIPT_EVALUATION_ERROR;
}

cardano_error_t
cardano_script_evaluation_get_spent(const cardano_script_evaluation_t* evaluation, int64_t* cpu_steps, int64_t* memory_units)
{
  if ((evaluation == NULL) || (cpu_steps == NULL) || (memory_units == NULL))
  {
    return CARDANO_ERROR_POINTER_IS_NULL;
  }

  *cpu_steps    = evaluation->spent.cpu;
  *memory_units = evaluation->spent.mem;

  return CARDANO_SUCCESS;
}

cardano_error_t
cardano_script_evaluation_to_cbor(const cardano_script_evaluation_t* evaluation, cardano_buffer_t** cbor)
{
  if (cbor == NULL)
  {
    return CARDANO_ERROR_POINTER_IS_NULL;
  }

  *cbor = NULL;

  if (evaluation == NULL)
  {
    return CARDANO_ERROR_POINTER_IS_NULL;
  }

  if (evaluation->status != CARDANO_SCRIPT_EVALUATION_SUCCESS)
  {
    return CARDANO_ERROR_ILLEGAL_STATE;
  }

  cardano_uplc_arena_t*  arena   = NULL;
  cardano_uplc_program_t program = evaluation->program;
  cardano_error_t        error   = cardano_uplc_arena_new(0U, &arena);

  if (error != CARDANO_SUCCESS)
  {
    return error;
  }

  error = cardano_uplc_int_discharge(arena, evaluation->value, &program.term);

  if (error == CARDANO_SUCCESS)
  {
    error = cardano_uplc_program_to_cbor(&program, cbor);
  }
  else if (error == CARDANO_ERROR_ILLEGAL_STATE)
  {
    // The term is too deep or too large. ILLEGAL_STATE is reserved for non-success outcomes.
    error = CARDANO_ERROR_INVALID_ARGUMENT;
  }
  else
  {
    // Any other error is returned as is.
  }

  cardano_uplc_arena_free(&arena);

  return error;
}

void
cardano_script_evaluation_ref(cardano_script_evaluation_t* evaluation)
{
  cardano_object_ref((evaluation != NULL) ? &evaluation->base : NULL);
}

void
cardano_script_evaluation_unref(cardano_script_evaluation_t** evaluation)
{
  if (evaluation != NULL)
  {
    cardano_object_t* object = (*evaluation != NULL) ? &(*evaluation)->base : NULL;

    *evaluation = NULL;
    cardano_object_unref(&object);
  }
}

size_t
cardano_script_evaluation_refcount(const cardano_script_evaluation_t* evaluation)
{
  return cardano_object_refcount((evaluation != NULL) ? &evaluation->base : NULL);
}
