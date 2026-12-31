/**
 * \file script_evaluation.cpp
 *
 * \author angel.castillo
 * \date   Jun 20, 2026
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

#include "../../src/allocators.h"
#include "../../src/uplc/arena/uplc_arena.h"
#include "../../src/uplc/ast/uplc_program.h"
#include "../../src/uplc/syntax/text_parser.h"
#include "../allocators_helpers.h"
#include "../uplc/cost_model_params_vectors.h"
#include <cardano/cardano.h>
#include <gtest/gtest.h>
#include <iterator>
#include <string>
#include <vector>

namespace
{
// Pinned native flat-encoder fixtures: unit, error and identity lambda.
const byte_t UNIT_SCRIPT[]     = { 0x45, 1, 0, 0, 0x49, 0x81 };
const byte_t ERROR_SCRIPT[]    = { 0x44, 1, 0, 0, 0x61 };
const byte_t IDENTITY_SCRIPT[] = { 0x46, 1, 0, 0, 0x20, 1, 1 };

cardano_cost_model_t*
model()
{
  cardano_cost_model_t* result = nullptr;
  EXPECT_EQ(cardano_cost_model_new(CARDANO_PLUTUS_LANGUAGE_VERSION_V3, V3_DEFAULT_PARAMS, sizeof(V3_DEFAULT_PARAMS) / sizeof(V3_DEFAULT_PARAMS[0]), &result), CARDANO_SUCCESS);
  return result;
}

cardano_error_t
evaluate(const byte_t* script, size_t size, cardano_cost_model_t* costs, cardano_script_evaluation_t** result, int64_t budget = 1000000000, const cardano_plutus_list_t* args = nullptr)
{
  return cardano_script_evaluate(script, size, CARDANO_PLUTUS_LANGUAGE_VERSION_V3, 11, costs, args, budget, budget, result);
}

cardano_buffer_t*
compile(const std::string& source)
{
  cardano_uplc_arena_t*         arena   = nullptr;
  const cardano_uplc_program_t* program = nullptr;
  cardano_buffer_t*             cbor    = nullptr;
  size_t                        offset  = 0U;
  EXPECT_EQ(cardano_uplc_arena_new(0U, &arena), CARDANO_SUCCESS);
  EXPECT_EQ(cardano_uplc_parse_program(arena, source.c_str(), source.size(), &program, &offset), CARDANO_SUCCESS);
  EXPECT_EQ(cardano_uplc_program_to_cbor(program, &cbor), CARDANO_SUCCESS);
  cardano_uplc_arena_free(&arena);
  return cbor;
}

// A value of the given depth whose every level holds the previous one twice.
std::string
shared_result(int depth, const std::string& leaf)
{
  std::string body = "x" + std::to_string(depth);
  for (int i = depth; i > 0; --i)
  {
    const std::string previous = "x" + std::to_string(i - 1);
    body                       = "[(lam x" + std::to_string(i) + " " + body + ") (constr 0 " + previous + " " + previous + ")]";
  }
  return "(program 1.1.0 [(lam x0 " + body + ") " + leaf + "])";
}

// Wraps 7 in the given number of constructors, one per recursive call.
std::string
nested_result(int depth)
{
  return "(program 1.1.0 [[[(lam s [s s]) (lam self (lam n (lam acc (force [[[(force (builtin ifThenElse)) "
         "[[(builtin equalsInteger) n] (con integer 0)]] (delay acc)] "
         "(delay [[[self self] [[(builtin subtractInteger) n] (con integer 1)]] (constr 0 acc)])]))))] (con integer " +
    std::to_string(depth) + ")] (con integer 7)])";
}

// Data of the given depth whose every level is a list holding the previous one twice, inside one more list.
std::string
shared_data_result(int depth)
{
  std::string body = "[(builtin listData) [[(force (builtin mkCons)) x" + std::to_string(depth) + "] (con (list data) [I 1])]]";
  for (int i = depth; i > 0; --i)
  {
    const std::string previous = "x" + std::to_string(i - 1);
    body                       = "[(lam x" + std::to_string(i) + " " + body + ") [(builtin listData) [[(force (builtin mkCons)) " + previous + "] [[(force (builtin mkCons)) " + previous + "] (con (list data) [])]]]]";
  }
  return "(program 1.1.0 [(lam x0 " + body + ") (con data (I 1))])";
}

// Nests partially applied builtins: each level adds one force and five applications to the encoded term.
std::string
nested_builtin_result(int depth)
{
  return "(program 1.1.0 [[[(lam s [s s]) (lam self (lam n (lam acc (force [[[(force (builtin ifThenElse)) "
         "[[(builtin equalsInteger) n] (con integer 0)]] (delay acc)] "
         "(delay [[[self self] [[(builtin subtractInteger) n] (con integer 1)]] "
         "[[[[[(force (builtin chooseData)) acc] (con unit ())] (con unit ())] (con unit ())] (con unit ())]])]))))] (con integer " +
    std::to_string(depth) + ")] (con integer 7)])";
}

void
expect_ledger_failure(const std::vector<byte_t>& script, cardano_plutus_language_version_t language, uint64_t protocol_major)
{
  std::vector<int64_t> params(std::begin(V1_DEFAULT_PARAMS), std::end(V1_DEFAULT_PARAMS));

  if (language == CARDANO_PLUTUS_LANGUAGE_VERSION_V2)
  {
    params.assign(std::begin(V2_DEFAULT_PARAMS), std::end(V2_DEFAULT_PARAMS));
  }
  else if (language == CARDANO_PLUTUS_LANGUAGE_VERSION_V3)
  {
    params.assign(std::begin(V3_DEFAULT_PARAMS), std::end(V3_DEFAULT_PARAMS));
  }

  cardano_cost_model_t* costs = nullptr;
  ASSERT_EQ(cardano_cost_model_new(language, params.data(), params.size(), &costs), CARDANO_SUCCESS);

  cardano_script_evaluation_t* result = nullptr;
  ASSERT_EQ(cardano_script_evaluate(script.data(), script.size(), language, protocol_major, costs, nullptr, 1000000000, 1000000000, &result), CARDANO_SUCCESS);
  EXPECT_EQ(cardano_script_evaluation_get_status(result), CARDANO_SCRIPT_EVALUATION_ERROR);

  int64_t cpu = -1, memory = -1;
  EXPECT_EQ(cardano_script_evaluation_get_spent(result, &cpu, &memory), CARDANO_SUCCESS);
  EXPECT_EQ(cpu, 0);
  EXPECT_EQ(memory, 0);

  cardano_buffer_t* encoded = nullptr;
  EXPECT_EQ(cardano_script_evaluation_to_cbor(result, &encoded), CARDANO_ERROR_ILLEGAL_STATE);
  EXPECT_EQ(encoded, nullptr);

  cardano_script_evaluation_unref(&result);
  cardano_cost_model_unref(&costs);
}

void
expect_success_with_encoding(const std::string& source, cardano_error_t expected)
{
  auto*                        costs  = model();
  cardano_buffer_t*            script = compile(source);
  cardano_script_evaluation_t* result = nullptr;
  ASSERT_EQ(evaluate(cardano_buffer_get_data(script), cardano_buffer_get_size(script), costs, &result, INT64_C(100000000000)), CARDANO_SUCCESS);
  EXPECT_EQ(cardano_script_evaluation_get_status(result), CARDANO_SCRIPT_EVALUATION_SUCCESS);
  int64_t cpu = 0, memory = 0;
  EXPECT_EQ(cardano_script_evaluation_get_spent(result, &cpu, &memory), CARDANO_SUCCESS);
  EXPECT_GT(cpu, 0);
  cardano_buffer_t* encoded = nullptr;
  EXPECT_EQ(cardano_script_evaluation_to_cbor(result, &encoded), expected);
  EXPECT_EQ(encoded != nullptr, expected == CARDANO_SUCCESS);
  cardano_buffer_unref(&encoded);
  cardano_script_evaluation_unref(&result);
  cardano_buffer_unref(&script);
  cardano_cost_model_unref(&costs);
}
} // namespace

TEST(cardano_script_evaluate, ownsResultAndSeparatesScriptOutcomes)
{
  auto* costs = model();
  for (int scenario = 0; scenario < 3; ++scenario)
  {
    cardano_script_evaluation_t* result = nullptr;
    ASSERT_EQ(evaluate(scenario == 1 ? ERROR_SCRIPT : UNIT_SCRIPT, scenario == 1 ? sizeof(ERROR_SCRIPT) : sizeof(UNIT_SCRIPT), costs, &result, scenario == 2 ? 0 : 1000000000), CARDANO_SUCCESS);
    EXPECT_EQ(cardano_script_evaluation_get_status(result), scenario == 0 ? CARDANO_SCRIPT_EVALUATION_SUCCESS : scenario == 1 ? CARDANO_SCRIPT_EVALUATION_ERROR
                                                                                                                              : CARDANO_SCRIPT_EVALUATION_OUT_OF_BUDGET);
    int64_t cpu = 0, memory = 0;
    EXPECT_EQ(cardano_script_evaluation_get_spent(result, &cpu, &memory), CARDANO_SUCCESS);
    EXPECT_GT(cpu, 0);
    EXPECT_GT(memory, 0);
    cardano_buffer_t* encoded = nullptr;
    EXPECT_EQ(cardano_script_evaluation_to_cbor(result, &encoded), scenario == 0 ? CARDANO_SUCCESS : CARDANO_ERROR_ILLEGAL_STATE);
    if (scenario == 0)
    {
      ASSERT_EQ(cardano_buffer_get_size(encoded), sizeof(UNIT_SCRIPT));
      EXPECT_EQ(memcmp(cardano_buffer_get_data(encoded), UNIT_SCRIPT, sizeof(UNIT_SCRIPT)), 0);
    }
    cardano_script_evaluation_ref(result);
    EXPECT_EQ(cardano_script_evaluation_refcount(result), 2U);
    auto* alias = result;
    cardano_script_evaluation_unref(&result);
    EXPECT_EQ(result, nullptr);
    EXPECT_EQ(cardano_script_evaluation_refcount(alias), 1U);
    cardano_script_evaluation_unref(&alias);
    cardano_buffer_unref(&encoded);
  }
  cardano_cost_model_unref(&costs);
}

TEST(cardano_script_evaluate, appliesDataAndRetainsItAfterCallerRelease)
{
  auto*                  costs = model();
  cardano_plutus_data_t* data  = nullptr;
  cardano_plutus_list_t* args  = nullptr;
  ASSERT_EQ(cardano_plutus_data_new_integer_from_int(42, &data), CARDANO_SUCCESS);
  ASSERT_EQ(cardano_plutus_list_new(&args), CARDANO_SUCCESS);
  ASSERT_EQ(cardano_plutus_list_add(args, data), CARDANO_SUCCESS);
  cardano_script_evaluation_t* result = nullptr;
  ASSERT_EQ(evaluate(IDENTITY_SCRIPT, sizeof(IDENTITY_SCRIPT), costs, &result, 1000000000, args), CARDANO_SUCCESS);
  cardano_plutus_data_unref(&data);
  cardano_plutus_list_unref(&args);
  cardano_cost_model_unref(&costs);
  EXPECT_EQ(cardano_script_evaluation_get_status(result), CARDANO_SCRIPT_EVALUATION_SUCCESS);
  cardano_buffer_t* encoded = nullptr;
  ASSERT_EQ(cardano_script_evaluation_to_cbor(result, &encoded), CARDANO_SUCCESS);
  EXPECT_GT(cardano_buffer_get_size(encoded), 0U);
  cardano_script_evaluation_unref(&result);
  // The encoded buffer has independent ownership.
  EXPECT_NE(cardano_buffer_get_data(encoded), nullptr);
  cardano_buffer_unref(&encoded);
}

TEST(cardano_script_evaluate, checksArgumentsEncodingLanguageAndBudget)
{
  auto*                        costs  = model();
  cardano_script_evaluation_t* result = nullptr;
  EXPECT_EQ(evaluate(nullptr, sizeof(UNIT_SCRIPT), costs, &result), CARDANO_ERROR_POINTER_IS_NULL);
  EXPECT_EQ(evaluate(UNIT_SCRIPT, sizeof(UNIT_SCRIPT), nullptr, &result), CARDANO_ERROR_POINTER_IS_NULL);
  EXPECT_EQ(evaluate(UNIT_SCRIPT, sizeof(UNIT_SCRIPT), costs, nullptr), CARDANO_ERROR_POINTER_IS_NULL);
  EXPECT_EQ(evaluate(UNIT_SCRIPT, sizeof(UNIT_SCRIPT), costs, &result, -1), CARDANO_ERROR_INVALID_ARGUMENT);
  EXPECT_EQ(evaluate(UNIT_SCRIPT, sizeof(UNIT_SCRIPT) - 1U, costs, &result), CARDANO_ERROR_DECODING);
  EXPECT_EQ(evaluate(UNIT_SCRIPT + 1, sizeof(UNIT_SCRIPT) - 1U, costs, &result), CARDANO_ERROR_DECODING);
  EXPECT_EQ(cardano_script_evaluate(UNIT_SCRIPT, sizeof(UNIT_SCRIPT), CARDANO_PLUTUS_LANGUAGE_VERSION_V3, 8, costs, nullptr, 1000, 1000, &result), CARDANO_ERROR_DECODING);
  EXPECT_EQ(cardano_script_evaluate(UNIT_SCRIPT, sizeof(UNIT_SCRIPT), CARDANO_PLUTUS_LANGUAGE_VERSION_V2, 11, costs, nullptr, 1000, 1000, &result), CARDANO_ERROR_INVALID_ARGUMENT);
  EXPECT_EQ(result, nullptr);
  cardano_buffer_t* buffer = nullptr;
  EXPECT_EQ(cardano_script_evaluation_to_cbor(nullptr, &buffer), CARDANO_ERROR_POINTER_IS_NULL);
  EXPECT_EQ(cardano_script_evaluation_to_cbor(nullptr, nullptr), CARDANO_ERROR_POINTER_IS_NULL);
  int64_t cpu = 123, mem = 456;
  EXPECT_EQ(cardano_script_evaluation_get_spent(nullptr, &cpu, &mem), CARDANO_ERROR_POINTER_IS_NULL);
  EXPECT_EQ(cpu, 123);
  EXPECT_EQ(mem, 456);
  EXPECT_EQ(cardano_script_evaluation_refcount(nullptr), 0U);
  cardano_script_evaluation_ref(nullptr);
  cardano_script_evaluation_unref(nullptr);
  cardano_cost_model_unref(&costs);
}

TEST(cardano_script_evaluate, rollsBackAllocationFailures)
{
  auto*                  costs = model();
  cardano_plutus_data_t* data  = nullptr;
  cardano_plutus_list_t* args  = nullptr;
  ASSERT_EQ(cardano_plutus_data_new_integer_from_int(42, &data), CARDANO_SUCCESS);
  ASSERT_EQ(cardano_plutus_list_new(&args), CARDANO_SUCCESS);
  ASSERT_EQ(cardano_plutus_list_add(args, data), CARDANO_SUCCESS);
  bool succeeded = false;
  for (int limit = 0; limit < 100 && !succeeded; ++limit)
  {
    cardano_script_evaluation_t* result = nullptr;
    reset_allocators_run_count();
    set_malloc_limit(limit);
    cardano_set_allocators(fail_malloc_at_limit, realloc, free);
    const auto error = evaluate(IDENTITY_SCRIPT, sizeof(IDENTITY_SCRIPT), costs, &result, 1000000000, args);
    cardano_set_allocators(malloc, realloc, free);
    reset_limited_malloc();
    if (error == CARDANO_SUCCESS)
    {
      succeeded = true;
    }
    else
    {
      EXPECT_EQ(error, CARDANO_ERROR_MEMORY_ALLOCATION_FAILED);
      EXPECT_EQ(result, nullptr);
    }
    cardano_script_evaluation_unref(&result);
  }
  EXPECT_TRUE(succeeded);
  cardano_plutus_data_unref(&data);
  cardano_plutus_list_unref(&args);
  cardano_cost_model_unref(&costs);
}

TEST(cardano_script_evaluate, isolatesLargeIntegerArgumentsFromLaterMutation)
{
  auto*                  costs   = model();
  cardano_bigint_t*      integer = nullptr;
  cardano_plutus_data_t* data    = nullptr;
  cardano_plutus_list_t* args    = nullptr;
  ASSERT_EQ(cardano_bigint_from_unsigned_int(UINT64_MAX, &integer), CARDANO_SUCCESS);
  ASSERT_EQ(cardano_plutus_data_new_integer(integer, &data), CARDANO_SUCCESS);
  ASSERT_EQ(cardano_plutus_list_new(&args), CARDANO_SUCCESS);
  ASSERT_EQ(cardano_plutus_list_add(args, data), CARDANO_SUCCESS);
  cardano_script_evaluation_t* result = nullptr;
  ASSERT_EQ(evaluate(IDENTITY_SCRIPT, sizeof(IDENTITY_SCRIPT), costs, &result, 1000000000, args), CARDANO_SUCCESS);
  cardano_buffer_t* before = nullptr;
  cardano_buffer_t* after  = nullptr;
  ASSERT_EQ(cardano_script_evaluation_to_cbor(result, &before), CARDANO_SUCCESS);
  cardano_bigint_not(integer, integer);
  ASSERT_EQ(cardano_script_evaluation_to_cbor(result, &after), CARDANO_SUCCESS);
  ASSERT_EQ(cardano_buffer_get_size(before), cardano_buffer_get_size(after));
  EXPECT_EQ(memcmp(cardano_buffer_get_data(before), cardano_buffer_get_data(after), cardano_buffer_get_size(before)), 0);
  cardano_buffer_unref(&before);
  cardano_buffer_unref(&after);
  cardano_script_evaluation_unref(&result);
  cardano_bigint_unref(&integer);
  cardano_plutus_data_unref(&data);
  cardano_plutus_list_unref(&args);
  cardano_cost_model_unref(&costs);
}

TEST(cardano_script_evaluate, reportsSuccessForResultsThatAreTooLargeToEncode)
{
  expect_success_with_encoding(shared_result(10, "(con integer 1)"), CARDANO_SUCCESS);
  expect_success_with_encoding(shared_result(60, "(con integer 1)"), CARDANO_ERROR_INVALID_ARGUMENT);
}

TEST(cardano_script_evaluate, countsConstantsTowardsTheEncodingLimit)
{
  // 2^12 copies are far below the node limit, but not with a 4 KiB constant in each.
  expect_success_with_encoding(shared_result(12, "(con bytestring #00)"), CARDANO_SUCCESS);
  expect_success_with_encoding(shared_result(12, "(con bytestring #" + std::string(8192, '0') + ")"), CARDANO_ERROR_INVALID_ARGUMENT);

  // Empty containers have an ex-mem size of zero but still take space.
  std::string empties = "[]";
  for (int i = 1; i < 512; ++i)
  {
    empties += ", []";
  }
  expect_success_with_encoding(shared_result(12, "(con (list (list integer)) [" + empties + "])"), CARDANO_ERROR_INVALID_ARGUMENT);
}

TEST(cardano_script_evaluate, reportsSuccessForResultsThatAreTooDeepToEncode)
{
  expect_success_with_encoding(nested_result(1000), CARDANO_SUCCESS);
  expect_success_with_encoding(nested_result(5000), CARDANO_ERROR_INVALID_ARGUMENT);
}

TEST(cardano_script_evaluate, boundsTheEncodingOfSharedData)
{
  expect_success_with_encoding(shared_data_result(10), CARDANO_SUCCESS);
  // 2^18 data nodes fit in the limit of 2^20 units.
  expect_success_with_encoding(shared_data_result(17), CARDANO_SUCCESS);

  // The number of nodes exceeds the limit, and from depth 61 on also the range of a 64-bit size.
  for (const int depth: { 20, 40, 61, 62, 63, 64, 90 })
  {
    expect_success_with_encoding(shared_data_result(depth), CARDANO_ERROR_INVALID_ARGUMENT);
  }
}

TEST(cardano_script_evaluate, countsBuiltinArgumentsTowardsTheDepthLimit)
{
  expect_success_with_encoding(nested_builtin_result(500), CARDANO_SUCCESS);
  expect_success_with_encoding(nested_builtin_result(1000), CARDANO_ERROR_INVALID_ARGUMENT);
}

TEST(cardano_script_evaluate, encodesLargeSharedIntegers)
{
  // 32 copies of a 6000-word integer, about 1.8 MB of output.
  expect_success_with_encoding(shared_result(5, "[[(builtin byteStringToInteger) (con bool True)] (con bytestring #01" + std::string(95998, 'a') + ")]"), CARDANO_SUCCESS);
}

TEST(cardano_script_evaluate, failsScriptsTheLedgerDoesNotRun)
{
  // (delay <free variable 5>)
  expect_ledger_failure({ 0x46, 1, 1, 0, 0x10, 5, 1 }, CARDANO_PLUTUS_LANGUAGE_VERSION_V3, 10);

  // Unit under a Plutus Core version that is not available.
  expect_ledger_failure({ 0x45, 1, 1, 0, 0x49, 0x81 }, CARDANO_PLUTUS_LANGUAGE_VERSION_V1, 10);
  expect_ledger_failure({ 0x45, 1, 1, 0, 0x49, 0x81 }, CARDANO_PLUTUS_LANGUAGE_VERSION_V2, 10);
  expect_ledger_failure({ 0x45, 1, 2, 0, 0x49, 0x81 }, CARDANO_PLUTUS_LANGUAGE_VERSION_V3, 11);
  expect_ledger_failure({ 0x45, 7, 3, 9, 0x49, 0x81 }, CARDANO_PLUTUS_LANGUAGE_VERSION_V3, 10);
}

TEST(cardano_script_evaluation_to_cbor, isRepeatableAndRollsBackAllocationFailures)
{
  auto*                        costs  = model();
  cardano_buffer_t*            script = compile(shared_result(3, "(con integer 1)"));
  cardano_script_evaluation_t* result = nullptr;
  ASSERT_EQ(evaluate(cardano_buffer_get_data(script), cardano_buffer_get_size(script), costs, &result), CARDANO_SUCCESS);

  cardano_buffer_t* first = nullptr;
  ASSERT_EQ(cardano_script_evaluation_to_cbor(result, &first), CARDANO_SUCCESS);

  bool succeeded = false;
  for (int limit = 0; limit < 100 && !succeeded; ++limit)
  {
    cardano_buffer_t* again = nullptr;
    reset_allocators_run_count();
    set_malloc_limit(limit);
    cardano_set_allocators(fail_malloc_at_limit, realloc, free);
    const auto error = cardano_script_evaluation_to_cbor(result, &again);
    cardano_set_allocators(malloc, realloc, free);
    reset_limited_malloc();
    if (error == CARDANO_SUCCESS)
    {
      succeeded = true;
      EXPECT_TRUE(cardano_buffer_equals(first, again));
    }
    else
    {
      EXPECT_EQ(error, CARDANO_ERROR_MEMORY_ALLOCATION_FAILED);
      EXPECT_EQ(again, nullptr);
    }
    cardano_buffer_unref(&again);
  }
  EXPECT_TRUE(succeeded);

  cardano_buffer_unref(&first);
  cardano_script_evaluation_unref(&result);
  cardano_buffer_unref(&script);
  cardano_cost_model_unref(&costs);
}
