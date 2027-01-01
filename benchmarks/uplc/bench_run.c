/**
 * \file bench_run.c
 *
 * \author angel.castillo
 * \date   Jul 02 2026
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

#include "bench_run.h"

#include "utils/bench_io.h"
#include "utils/bench_stats.h"

#include "uplc/arena/uplc_arena.h"
#include "uplc/ast/uplc_program.h"
#include "uplc/builtins/uplc_builtin_semantics.h"
#include "uplc/cost/uplc_builtin_costs.h"
#include "uplc/cost/uplc_cost_model.h"
#include "uplc/cost/uplc_machine_costs.h"
#include "uplc/flat/flat_decode.h"
#include "uplc/flat/flat_reader.h"
#include "uplc/machine/uplc_machine.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

/* CONSTANTS *****************************************************************/

/**
 * \brief Number of untimed iterations run before measuring.
 */
static const int WARMUP_ITERATIONS = 5;

/**
 * \brief Minimum number of measured iterations per script.
 */
static const size_t MIN_ITERATIONS = 50U;

/**
 * \brief Time budget of the measured phase per script, in nanoseconds.
 */
static uint64_t time_budget_ns = 5000000000ULL;

/**
 * \brief Hard cap on measured iterations per script.
 */
static const size_t MAX_ITERATIONS = 10000U;

/**
 * \brief Length of the ".flat" file name suffix.
 */
static const size_t FLAT_SUFFIX_LEN = 5U;

/* STATIC FUNCTIONS **********************************************************/

/**
 * \brief Reads the current monotonic clock in nanoseconds.
 *
 * \return Nanoseconds from an arbitrary fixed origin, suitable for measuring
 *         elapsed time.
 */
static uint64_t
now_ns(void)
{
  struct timespec ts;
  clock_gettime(CLOCK_MONOTONIC, &ts);

  return ((uint64_t)ts.tv_sec * 1000000000ULL) + (uint64_t)ts.tv_nsec;
}

/**
 * \brief Flat-decodes a script.
 *
 * \param[in] arena The arena that owns the decoded program.
 * \param[in] bytes The raw flat bytes of the script.
 * \param[in] size The number of bytes in \p bytes.
 * \param[out] program The decoded program.
 *
 * \return 0 on success, or -1 on a decode error.
 */
static int
decode_script(cardano_uplc_arena_t* arena, const byte_t* bytes, const size_t size, const cardano_uplc_program_t** program)
{
  cardano_uplc_flat_reader_t reader;

  if (cardano_uplc_flat_reader_init(&reader, bytes, size) != CARDANO_SUCCESS)
  {
    return -1;
  }

  return (cardano_uplc_flat_decode_program(arena, &reader, program) == CARDANO_SUCCESS) ? 0 : -1;
}

/**
 * \brief Returns the default Plutus V3 cost model at protocol version 11.
 *
 * The model is built once per process, as a node does per protocol parameters
 * update; it equals the one \ref cardano_uplc_evaluate builds on every call.
 *
 * \param[in] semantics The builtin semantics variant.
 *
 * \return The cost model.
 */
static const cardano_uplc_cost_model_t*
get_cost_model(const cardano_uplc_builtin_semantics_t semantics)
{
  static cardano_uplc_cost_model_t model;
  static int                       is_built = 0;

  if (is_built == 0)
  {
    model.machine  = cardano_uplc_machine_costs_default(CARDANO_UPLC_COST_MODEL_VERSION_V3);
    model.builtins = cardano_uplc_builtin_costs_v3();
    cardano_uplc_builtin_costs_select_division_shapes(&model.builtins, semantics);
    is_built = 1;
  }

  return &model;
}

/**
 * \brief Evaluates a decoded program under Plutus V3 semantics with an
 *        effectively unlimited budget.
 *
 * \param[in] arena The arena that owns \p program and serves the evaluation.
 * \param[in] program The decoded program.
 * \param[out] result The script outcome and spent budget.
 *
 * \return 0 when the host ran the script (whatever the outcome), -1 otherwise.
 */
static int
evaluate_program(cardano_uplc_arena_t* arena, const cardano_uplc_program_t* program, cardano_uplc_eval_result_t* result)
{
  const uint64_t                         protocol_major = 11U;
  const cardano_uplc_budget_t            budget         = { INT64_MAX, INT64_MAX };
  const cardano_uplc_builtin_semantics_t semantics      = cardano_uplc_builtin_semantics_for_language_and_protocol(CARDANO_UPLC_LANG_VERSION_V3, protocol_major);

  return (cardano_uplc_int_evaluate_with_costs(arena, program, get_cost_model(semantics), semantics, protocol_major, budget, result) == CARDANO_SUCCESS) ? 0 : -1;
}

/**
 * \brief Flat-decodes and evaluates a script.
 *
 * \param[in] arena The arena serving every allocation of the run.
 * \param[in] bytes The raw flat bytes of the script.
 * \param[in] size The number of bytes in \p bytes.
 * \param[out] result The script outcome and spent budget.
 *
 * \return 0 when the host decoded and ran the script, -1 otherwise.
 */
static int
evaluate_script(cardano_uplc_arena_t* arena, const byte_t* bytes, const size_t size, cardano_uplc_eval_result_t* result)
{
  const cardano_uplc_program_t* program = NULL;

  if (decode_script(arena, bytes, size, &program) != 0)
  {
    return -1;
  }

  return evaluate_program(arena, program, result);
}

/**
 * \brief Copies a file name into a result, stripping the ".flat" suffix.
 *
 * \param[in] file_name The file name to copy.
 * \param[out] out The result whose name field receives the script name.
 */
static void
set_result_name(const char* file_name, cardano_bench_result_t* out)
{
  snprintf(out->name, sizeof(out->name), "%s", file_name);

  const size_t name_len = strlen(out->name);

  if ((name_len > FLAT_SUFFIX_LEN) && (strcmp(&out->name[name_len - FLAT_SUFFIX_LEN], ".flat") == 0))
  {
    out->name[name_len - FLAT_SUFFIX_LEN] = '\0';
  }
}

/**
 * \brief Runs one iteration and returns its duration.
 *
 * The timed region includes the arena reset, which releases the bigints,
 * buffers and plutus data the iteration created.
 *
 * \param[in] arena The arena serving the iteration; empty before and after.
 * \param[in] eval_only Non-zero to decode before the timer starts. The program
 *            is decoded anew for each iteration because the machine caches
 *            values of \p arena in the nodes of the program.
 * \param[in] bytes The raw flat bytes of the script.
 * \param[in] size The number of bytes in \p bytes.
 * \param[in] expected The budget the iteration must spend.
 * \param[out] elapsed The duration in nanoseconds.
 *
 * \return 0 when the script succeeded and spent \p expected, -1 otherwise.
 */
static int
run_iteration(
  cardano_uplc_arena_t*       arena,
  const int                   eval_only,
  const byte_t*               bytes,
  const size_t                size,
  const cardano_uplc_budget_t expected,
  uint64_t*                   elapsed)
{
  cardano_uplc_eval_result_t    result  = { 0 };
  const cardano_uplc_program_t* program = NULL;

  if ((eval_only != 0) && (decode_script(arena, bytes, size, &program) != 0))
  {
    return -1;
  }

  const uint64_t start  = now_ns();
  const int      status = (eval_only != 0)
         ? evaluate_program(arena, program, &result)
         : evaluate_script(arena, bytes, size, &result);
  cardano_uplc_arena_reset(arena);
  *elapsed = now_ns() - start;

  return ((status == 0) && (result.status == CARDANO_UPLC_EVAL_SUCCESS) && (result.spent.cpu == expected.cpu) && (result.spent.mem == expected.mem)) ? 0 : -1;
}

/**
 * \brief Runs the warmup and the measured iterations of one script.
 *
 * Iterates until at least \ref MIN_ITERATIONS samples have been taken and
 * \ref time_budget_ns nanoseconds of timed work have elapsed, capped at
 * \ref MAX_ITERATIONS.
 *
 * \param[in] arena The arena serving the iterations.
 * \param[in] eval_only See \ref run_iteration.
 * \param[in] bytes The raw flat bytes of the script.
 * \param[in] size The number of bytes in \p bytes.
 * \param[in] expected The budget every iteration must spend.
 * \param[out] samples Receives one duration per iteration; must hold
 *             \ref MAX_ITERATIONS entries.
 *
 * \return The number of samples taken, or 0 when an iteration failed.
 */
static size_t
measure(
  cardano_uplc_arena_t*       arena,
  const int                   eval_only,
  const byte_t*               bytes,
  const size_t                size,
  const cardano_uplc_budget_t expected,
  uint64_t*                   samples)
{
  size_t   count         = 0U;
  uint64_t total_elapsed = 0U;
  uint64_t elapsed       = 0U;

  for (int i = 0; i < WARMUP_ITERATIONS; ++i)
  {
    if (run_iteration(arena, eval_only, bytes, size, expected, &elapsed) != 0)
    {
      return 0U;
    }
  }

  while (((count < MIN_ITERATIONS) || (total_elapsed < time_budget_ns)) && (count < MAX_ITERATIONS))
  {
    if (run_iteration(arena, eval_only, bytes, size, expected, &elapsed) != 0)
    {
      return 0U;
    }

    samples[count] = elapsed;
    ++count;
    total_elapsed += elapsed;
  }

  return count;
}

/**
 * \brief Fills a benchmark result from raw duration samples.
 *
 * \param[in,out] samples The duration samples; sorted by the computation.
 * \param[in] count The number of samples.
 * \param[out] out The result receiving the iteration count and statistics.
 */
static void
fill_result(uint64_t* samples, const size_t count, cardano_bench_result_t* out)
{
  const cardano_bench_stats_t stats = cardano_bench_stats_compute(samples, count);

  out->iterations = count;
  out->mean_ns    = stats.mean_ns;
  out->median_ns  = stats.median_ns;
  out->min_ns     = stats.min_ns;
  out->max_ns     = stats.max_ns;
  out->stddev_ns  = stats.stddev_ns;
}

/**
 * \brief Renders a script outcome as the verification CSV status token.
 *
 * \param[in] status The evaluation outcome.
 *
 * \return The status token.
 */
static const char*
status_to_string(const cardano_uplc_eval_status_t status)
{
  switch (status)
  {
    case CARDANO_UPLC_EVAL_SUCCESS:
      return "success";
    case CARDANO_UPLC_EVAL_ERROR_TERM:
      return "error_term";
    case CARDANO_UPLC_EVAL_OUT_OF_BUDGET:
      return "out_of_budget";
    case CARDANO_UPLC_EVAL_UNSUPPORTED_BUILTIN:
    default:
      return "unsupported_builtin";
  }
}

/* DEFINITIONS ***************************************************************/

void
cardano_bench_set_time_budget_ms(const uint64_t milliseconds)
{
  time_budget_ns = milliseconds * 1000000ULL;
}

int
cardano_bench_run_file(const char* dir, const char* file_name, const int eval_only, cardano_bench_result_t* out)
{
  char path[1024];
  snprintf(path, sizeof(path), "%s/%s", dir, file_name);

  size_t  size  = 0U;
  byte_t* bytes = cardano_bench_io_read_file(path, &size);

  if (bytes == NULL)
  {
    return -1;
  }

  memset(out, 0, sizeof(*out));
  set_result_name(file_name, out);

  cardano_uplc_arena_t* arena       = NULL;
  uint64_t*             samples     = (uint64_t*)malloc(MAX_ITERATIONS * sizeof(uint64_t));
  int                   host_status = -1;

  if ((samples != NULL) && (cardano_uplc_arena_new(0U, &arena) == CARDANO_SUCCESS))
  {
    cardano_uplc_eval_result_t reference = { 0 };

    host_status = 0;

    if (evaluate_script(arena, bytes, size, &reference) != 0)
    {
      fprintf(stderr, "EVAL_FAIL: %s: decode or host error\n", out->name);
    }
    else if (reference.status != CARDANO_UPLC_EVAL_SUCCESS)
    {
      fprintf(stderr, "EVAL_FAIL: %s: %s\n", out->name, status_to_string(reference.status));
    }
    else
    {
      const cardano_uplc_budget_t expected = reference.spent;

      fprintf(stderr, "RESULT %s cpu=%lld mem=%lld\n", out->name, (long long)expected.cpu, (long long)expected.mem);

      cardano_uplc_arena_reset(arena);

      const size_t count = measure(arena, eval_only, bytes, size, expected, samples);

      if (count == 0U)
      {
        fprintf(stderr, "EVAL_FAIL: %s: an iteration failed or spent another budget\n", out->name);
      }
      else
      {
        fill_result(samples, count, out);
      }
    }
  }

  free(samples);
  cardano_uplc_arena_free(&arena);
  free(bytes);

  return host_status;
}

int
cardano_bench_verify_file(const char* dir, const char* file_name)
{
  char path[1024];
  snprintf(path, sizeof(path), "%s/%s", dir, file_name);

  size_t  size  = 0U;
  byte_t* bytes = cardano_bench_io_read_file(path, &size);

  if (bytes == NULL)
  {
    printf("%s,read_error,0,0\n", file_name);
    return -1;
  }

  cardano_uplc_arena_t* arena = NULL;

  if (cardano_uplc_arena_new(0U, &arena) != CARDANO_SUCCESS)
  {
    free(bytes);
    return -1;
  }

  cardano_uplc_eval_result_t result = { 0 };

  if (evaluate_script(arena, bytes, size, &result) != 0)
  {
    printf("%s,host_error,0,0\n", file_name);
  }
  else
  {
    printf(
      "%s,%s,%lld,%lld\n",
      file_name,
      status_to_string(result.status),
      (long long)result.spent.cpu,
      (long long)result.spent.mem);
  }

  cardano_uplc_arena_free(&arena);
  free(bytes);

  return 0;
}
