/**
 * \file builtins.cpp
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

#include "../../src/uplc/ast/uplc_term.h"
#include "../../src/uplc/builtins/uplc_builtin.h"
#include "../../src/uplc/machine/uplc_machine.h"
#include <cardano/buffer.h>
#include <cardano/common/bigint.h>
#include <cardano/error.h>

#include "../../src/uplc/arena/uplc_arena.h"
#include "../../src/uplc/ast/uplc_int.h"
#include "../../src/uplc/builtins/builtins.h"
#include "../../src/uplc/cost/uplc_builtin_costs.h"
#include "../../src/uplc/cost/uplc_cost_model.h"
#include "../../src/uplc/cost/uplc_machine_costs.h"
#include "../../src/uplc/machine/uplc_value.h"
#include "../../src/uplc/syntax/pretty.h"
#include "../../src/uplc/syntax/text_parser.h"

#include "../allocators_helpers.h"
#include "../src/allocators.h"

#include <cstdio>
#include <cstring>
#include <gmock/gmock.h>
#include <string>
#include <vector>

/* STATIC HELPERS ************************************************************/

static cardano_uplc_arena_t*
new_arena()
{
  cardano_uplc_arena_t* arena = nullptr;
  EXPECT_EQ(cardano_uplc_arena_new(4096U, &arena), CARDANO_SUCCESS);
  return arena;
}

static const cardano_uplc_value_t*
int_value(cardano_uplc_arena_t* arena, int64_t n)
{
  cardano_bigint_t*        bigint   = nullptr;
  cardano_uplc_constant_t* constant = nullptr;
  cardano_uplc_value_t*    value    = nullptr;

  EXPECT_EQ(cardano_bigint_from_int(n, &bigint), CARDANO_SUCCESS);
  EXPECT_EQ(cardano_uplc_constant_new_integer(arena, bigint, &constant), CARDANO_SUCCESS);
  cardano_bigint_unref(&bigint);
  EXPECT_EQ(cardano_uplc_value_new_constant(arena, constant, &value), CARDANO_SUCCESS);

  return value;
}

static const cardano_uplc_value_t*
bytes_value(cardano_uplc_arena_t* arena, const std::string& bytes)
{
  cardano_buffer_t*        buffer   = cardano_buffer_new_from(reinterpret_cast<const uint8_t*>(bytes.data()), bytes.size());
  cardano_uplc_constant_t* constant = nullptr;
  cardano_uplc_value_t*    value    = nullptr;

  EXPECT_EQ(cardano_uplc_constant_new_byte_string(arena, buffer, &constant), CARDANO_SUCCESS);
  cardano_buffer_unref(&buffer);
  EXPECT_EQ(cardano_uplc_value_new_constant(arena, constant, &value), CARDANO_SUCCESS);

  return value;
}

static const cardano_uplc_value_t*
string_value(cardano_uplc_arena_t* arena, const char* utf8)
{
  size_t                   len      = std::strlen(utf8);
  cardano_buffer_t*        buffer   = cardano_buffer_new_from(reinterpret_cast<const uint8_t*>(utf8), len);
  cardano_uplc_constant_t* constant = nullptr;
  cardano_uplc_value_t*    value    = nullptr;

  EXPECT_EQ(cardano_uplc_constant_new_string(arena, buffer, &constant), CARDANO_SUCCESS);
  cardano_buffer_unref(&buffer);
  EXPECT_EQ(cardano_uplc_value_new_constant(arena, constant, &value), CARDANO_SUCCESS);

  return value;
}

static const cardano_uplc_value_t*
bool_value(cardano_uplc_arena_t* arena, bool b)
{
  cardano_uplc_constant_t* constant = nullptr;
  cardano_uplc_value_t*    value    = nullptr;

  EXPECT_EQ(cardano_uplc_constant_new_bool(arena, b, &constant), CARDANO_SUCCESS);
  EXPECT_EQ(cardano_uplc_value_new_constant(arena, constant, &value), CARDANO_SUCCESS);

  return value;
}

static const cardano_uplc_value_t*
unit_value(cardano_uplc_arena_t* arena)
{
  cardano_uplc_constant_t* constant = nullptr;
  cardano_uplc_value_t*    value    = nullptr;

  EXPECT_EQ(cardano_uplc_constant_new_unit(arena, &constant), CARDANO_SUCCESS);
  EXPECT_EQ(cardano_uplc_value_new_constant(arena, constant, &value), CARDANO_SUCCESS);

  return value;
}

static const cardano_uplc_value_t*
unit_list_value(cardano_uplc_arena_t* arena)
{
  cardano_uplc_type_t*     element  = nullptr;
  cardano_uplc_constant_t* constant = nullptr;
  cardano_uplc_value_t*    value    = nullptr;

  EXPECT_EQ(cardano_uplc_type_new(arena, CARDANO_UPLC_TYPE_UNIT, nullptr, nullptr, &element), CARDANO_SUCCESS);
  EXPECT_EQ(cardano_uplc_constant_new_list(arena, element, nullptr, 0U, &constant), CARDANO_SUCCESS);
  EXPECT_EQ(cardano_uplc_value_new_constant(arena, constant, &value), CARDANO_SUCCESS);

  return value;
}

static const cardano_uplc_value_t*
pair_value(cardano_uplc_arena_t* arena)
{
  cardano_uplc_constant_t* fst      = nullptr;
  cardano_uplc_constant_t* snd      = nullptr;
  cardano_bigint_t*        a        = nullptr;
  cardano_bigint_t*        b        = nullptr;
  cardano_uplc_constant_t* constant = nullptr;
  cardano_uplc_value_t*    value    = nullptr;

  EXPECT_EQ(cardano_bigint_from_int(1, &a), CARDANO_SUCCESS);
  EXPECT_EQ(cardano_uplc_constant_new_integer(arena, a, &fst), CARDANO_SUCCESS);
  cardano_bigint_unref(&a);

  EXPECT_EQ(cardano_bigint_from_int(2, &b), CARDANO_SUCCESS);
  EXPECT_EQ(cardano_uplc_constant_new_integer(arena, b, &snd), CARDANO_SUCCESS);
  cardano_bigint_unref(&b);

  EXPECT_EQ(cardano_uplc_constant_new_pair(arena, fst, snd, &constant), CARDANO_SUCCESS);
  EXPECT_EQ(cardano_uplc_value_new_constant(arena, constant, &value), CARDANO_SUCCESS);

  return value;
}

static const cardano_uplc_value_t*
data_value(cardano_uplc_arena_t* arena, int64_t n)
{
  cardano_plutus_data_t*   data     = nullptr;
  cardano_uplc_constant_t* constant = nullptr;
  cardano_uplc_value_t*    value    = nullptr;

  EXPECT_EQ(cardano_plutus_data_new_integer_from_int(n, &data), CARDANO_SUCCESS);
  EXPECT_EQ(cardano_uplc_constant_new_data(arena, data, &constant), CARDANO_SUCCESS);
  cardano_plutus_data_unref(&data);
  EXPECT_EQ(cardano_uplc_value_new_constant(arena, constant, &value), CARDANO_SUCCESS);

  return value;
}

static const cardano_uplc_value_t*
delay_value(cardano_uplc_arena_t* arena)
{
  cardano_uplc_term_t*  body  = nullptr;
  cardano_uplc_value_t* value = nullptr;

  EXPECT_EQ(cardano_uplc_term_new_error(arena, &body), CARDANO_SUCCESS);
  EXPECT_EQ(cardano_uplc_value_new_delay(arena, body, nullptr, &value), CARDANO_SUCCESS);

  return value;
}

static cardano_uplc_eval_status_t
evaluate_program(const char* source)
{
  cardano_uplc_arena_t*         arena   = new_arena();
  const cardano_uplc_program_t* program = nullptr;
  size_t                        offset  = 0U;

  EXPECT_EQ(
    cardano_uplc_parse_program(arena, source, std::strlen(source), &program, &offset),
    CARDANO_SUCCESS)
    << "failed to parse at offset " << offset;

  const cardano_uplc_budget_t initial = { 100000000000LL, 100000000000LL };
  cardano_uplc_eval_result_t  result  = {};
  const cardano_error_t       host =
    cardano_uplc_evaluate(arena, program, CARDANO_UPLC_MACHINE_VERSION_V3, initial, &result);

  EXPECT_EQ(host, CARDANO_SUCCESS);

  const cardano_uplc_eval_status_t status = result.status;

  cardano_uplc_arena_free(&arena);

  return status;
}

/* UNWRAP HELPERS - SUCCESS *************************************************/

TEST(cardano_uplc_builtin_as_integer, returnsTheIntegerPayload)
{
  cardano_uplc_arena_t*       arena = new_arena();
  const cardano_uplc_value_t* value = int_value(arena, 42);
  const cardano_bigint_t*     out   = nullptr;

  EXPECT_TRUE(cardano_uplc_builtin_as_integer(value, &out));
  ASSERT_NE(out, nullptr);
  EXPECT_EQ(cardano_bigint_to_int(out), 42);

  cardano_uplc_arena_free(&arena);
}

TEST(cardano_uplc_builtin_as_byte_string, returnsTheByteStringPayload)
{
  cardano_uplc_arena_t*       arena = new_arena();
  const cardano_uplc_value_t* value = bytes_value(arena, std::string("\x01\x02\x03", 3));
  cardano_uplc_byte_view_t    out   = { nullptr, 0U };

  EXPECT_TRUE(cardano_uplc_builtin_as_byte_string(value, &out));
  ASSERT_NE(out.data, nullptr);
  EXPECT_EQ(out.size, 3U);

  cardano_uplc_arena_free(&arena);
}

TEST(cardano_uplc_builtin_as_string, returnsTheStringPayload)
{
  cardano_uplc_arena_t*       arena = new_arena();
  const cardano_uplc_value_t* value = string_value(arena, "hello");
  cardano_uplc_byte_view_t    out   = { nullptr, 0U };

  EXPECT_TRUE(cardano_uplc_builtin_as_string(value, &out));
  ASSERT_NE(out.data, nullptr);
  EXPECT_EQ(out.size, 5U);

  cardano_uplc_arena_free(&arena);
}

TEST(cardano_uplc_builtin_as_bool, returnsTheBooleanPayload)
{
  cardano_uplc_arena_t*       arena = new_arena();
  const cardano_uplc_value_t* value = bool_value(arena, true);
  bool                        out   = false;

  EXPECT_TRUE(cardano_uplc_builtin_as_bool(value, &out));
  EXPECT_TRUE(out);

  cardano_uplc_arena_free(&arena);
}

TEST(cardano_uplc_builtin_as_unit, acceptsTheUnitConstant)
{
  cardano_uplc_arena_t*       arena = new_arena();
  const cardano_uplc_value_t* value = unit_value(arena);

  EXPECT_TRUE(cardano_uplc_builtin_as_unit(value));

  cardano_uplc_arena_free(&arena);
}

TEST(cardano_uplc_builtin_as_list, returnsTheElementTypeAndItems)
{
  cardano_uplc_arena_t*                 arena   = new_arena();
  const cardano_uplc_value_t*           value   = unit_list_value(arena);
  const cardano_uplc_type_t*            element = nullptr;
  const cardano_uplc_constant_t* const* items   = nullptr;
  size_t                                count   = 99U;

  EXPECT_TRUE(cardano_uplc_builtin_as_list(value, &element, &items, &count));
  ASSERT_NE(element, nullptr);
  EXPECT_EQ(element->kind, CARDANO_UPLC_TYPE_UNIT);
  EXPECT_EQ(count, 0U);

  cardano_uplc_arena_free(&arena);
}

TEST(cardano_uplc_builtin_as_pair, returnsBothComponents)
{
  cardano_uplc_arena_t*          arena = new_arena();
  const cardano_uplc_value_t*    value = pair_value(arena);
  const cardano_uplc_constant_t* fst   = nullptr;
  const cardano_uplc_constant_t* snd   = nullptr;

  EXPECT_TRUE(cardano_uplc_builtin_as_pair(value, &fst, &snd));
  ASSERT_NE(fst, nullptr);
  ASSERT_NE(snd, nullptr);
  EXPECT_EQ(fst->kind, CARDANO_UPLC_TYPE_INTEGER);
  EXPECT_EQ(snd->kind, CARDANO_UPLC_TYPE_INTEGER);

  cardano_uplc_arena_free(&arena);
}

TEST(cardano_uplc_builtin_as_data, returnsThePlutusDataPayload)
{
  // Arrange
  cardano_uplc_arena_t*       arena = new_arena();
  const cardano_uplc_value_t* value = data_value(arena, 42);
  const cardano_uplc_data_t*  out   = nullptr;

  // Act
  const bool ok = cardano_uplc_builtin_as_data(value, &out);

  // Assert
  EXPECT_TRUE(ok);
  ASSERT_NE(out, nullptr);

  EXPECT_EQ(out->kind, CARDANO_UPLC_DATA_KIND_INTEGER);
  EXPECT_TRUE(out->as.integer.is_small);
  EXPECT_EQ(out->as.integer.small, 42);

  cardano_uplc_arena_free(&arena);
}

/* UNWRAP HELPERS - TYPE MISMATCH (SCRIPT ERROR) ***************************/

TEST(cardano_uplc_builtin_as_integer, rejectsAByteStringValue)
{
  cardano_uplc_arena_t*       arena = new_arena();
  const cardano_uplc_value_t* value = bytes_value(arena, std::string("\x01", 1));
  const cardano_bigint_t*     out   = nullptr;

  EXPECT_FALSE(cardano_uplc_builtin_as_integer(value, &out));

  cardano_uplc_arena_free(&arena);
}

TEST(cardano_uplc_builtin_as_byte_string, rejectsAnIntegerValue)
{
  cardano_uplc_arena_t*       arena = new_arena();
  const cardano_uplc_value_t* value = int_value(arena, 7);
  cardano_uplc_byte_view_t    out   = { nullptr, 0U };

  EXPECT_FALSE(cardano_uplc_builtin_as_byte_string(value, &out));

  cardano_uplc_arena_free(&arena);
}

TEST(cardano_uplc_builtin_as_bool, rejectsAnIntegerValue)
{
  cardano_uplc_arena_t*       arena = new_arena();
  const cardano_uplc_value_t* value = int_value(arena, 0);
  bool                        out   = true;

  EXPECT_FALSE(cardano_uplc_builtin_as_bool(value, &out));

  cardano_uplc_arena_free(&arena);
}

TEST(cardano_uplc_builtin_as_unit, rejectsAnIntegerValue)
{
  cardano_uplc_arena_t*       arena = new_arena();
  const cardano_uplc_value_t* value = int_value(arena, 0);

  EXPECT_FALSE(cardano_uplc_builtin_as_unit(value));

  cardano_uplc_arena_free(&arena);
}

TEST(cardano_uplc_builtin_as_list, rejectsAPairValue)
{
  cardano_uplc_arena_t*       arena = new_arena();
  const cardano_uplc_value_t* value = pair_value(arena);

  EXPECT_FALSE(cardano_uplc_builtin_as_list(value, nullptr, nullptr, nullptr));

  cardano_uplc_arena_free(&arena);
}

TEST(cardano_uplc_builtin_as_pair, rejectsAListValue)
{
  cardano_uplc_arena_t*       arena = new_arena();
  const cardano_uplc_value_t* value = unit_list_value(arena);

  EXPECT_FALSE(cardano_uplc_builtin_as_pair(value, nullptr, nullptr));

  cardano_uplc_arena_free(&arena);
}

TEST(cardano_uplc_builtin_as_data, rejectsAnIntegerValue)
{
  // Arrange
  cardano_uplc_arena_t*       arena = new_arena();
  const cardano_uplc_value_t* value = int_value(arena, 7);
  const cardano_uplc_data_t*  out   = nullptr;

  // Act
  const bool ok = cardano_uplc_builtin_as_data(value, &out);

  // Assert
  EXPECT_FALSE(ok);
  EXPECT_EQ(out, nullptr);

  cardano_uplc_arena_free(&arena);
}

TEST(cardano_uplc_builtin_as_string, rejectsAByteStringValue)
{
  // Arrange
  cardano_uplc_arena_t*       arena = new_arena();
  const cardano_uplc_value_t* value = bytes_value(arena, std::string("\x01", 1));
  cardano_uplc_byte_view_t    out   = { nullptr, 0U };

  // Act
  const bool ok = cardano_uplc_builtin_as_string(value, &out);

  // Assert
  EXPECT_FALSE(ok);
  EXPECT_EQ(out.data, nullptr);

  cardano_uplc_arena_free(&arena);
}

TEST(cardano_uplc_builtin_as_integer, rejectsANonConstantValue)
{
  cardano_uplc_arena_t*       arena = new_arena();
  const cardano_uplc_value_t* value = delay_value(arena);
  const cardano_bigint_t*     out   = nullptr;

  EXPECT_FALSE(cardano_uplc_builtin_as_integer(value, &out));

  cardano_uplc_arena_free(&arena);
}

TEST(cardano_uplc_builtin_as_integer, rejectsANullOut)
{
  cardano_uplc_arena_t*       arena = new_arena();
  const cardano_uplc_value_t* value = int_value(arena, 1);

  EXPECT_FALSE(cardano_uplc_builtin_as_integer(value, nullptr));

  cardano_uplc_arena_free(&arena);
}

/* DISPATCH - SATURATED VALUE BUILTIN ************************************/

TEST(cardano_uplc_builtin_run, saturatedValueBuiltinRejectsMismatchedArgsAsScriptError)
{
  // unionValue is implemented and takes two value arguments. Feeding it integer
  // arguments is a type mismatch, which is a script failure (an error term),
  // distinct from the UNSUPPORTED status reserved for unimplemented builtins.
  const cardano_uplc_eval_status_t status =
    evaluate_program("(program 1.0.0 [ [ (builtin unionValue) (con integer 0) ] (con integer 0) ])");

  EXPECT_EQ(status, CARDANO_UPLC_EVAL_ERROR_TERM);
  EXPECT_NE(status, CARDANO_UPLC_EVAL_UNSUPPORTED_BUILTIN);
}

TEST(cardano_uplc_builtin_run, saturatedValueBuiltinEvaluatesValueArgs)
{
  // unionValue applied to two value constants is implemented and succeeds.
  const cardano_uplc_eval_status_t status =
    evaluate_program("(program 1.0.0 [ [ (builtin unionValue) (con value [(#, [(#, 1)])]) ] (con value [(#, [(#, 1)])]) ])");

  EXPECT_EQ(status, CARDANO_UPLC_EVAL_SUCCESS);
}

/* DISPATCH - UNSATURATED BUILTIN STILL DISCHARGES *************************/

TEST(cardano_uplc_builtin_run, unsaturatedBuiltinEvaluatesToAValue)
{
  // A builtin applied to fewer than its arity arguments is not run; it discharges
  // to the partially applied builtin term, a successful evaluation.
  const cardano_uplc_eval_status_t status =
    evaluate_program("(program 1.0.0 [ (builtin addInteger) (con integer 1) ])");

  EXPECT_EQ(status, CARDANO_UPLC_EVAL_SUCCESS);
}

TEST(cardano_uplc_builtin_run, bareBuiltinEvaluatesToAValue)
{
  const cardano_uplc_eval_status_t status =
    evaluate_program("(program 1.0.0 (builtin addInteger))");

  EXPECT_EQ(status, CARDANO_UPLC_EVAL_SUCCESS);
}

/* BUILTIN BODIES - RESULT AND ERROR PATHS ********************************/

static std::string
evaluate_to_render(const char* source, cardano_uplc_eval_status_t* status_out)
{
  cardano_uplc_arena_t*         arena   = new_arena();
  const cardano_uplc_program_t* program = nullptr;
  size_t                        offset  = 0U;

  EXPECT_EQ(
    cardano_uplc_parse_program(arena, source, std::strlen(source), &program, &offset),
    CARDANO_SUCCESS)
    << "failed to parse at offset " << offset;

  const cardano_uplc_budget_t initial = { 100000000000LL, 100000000000LL };
  cardano_uplc_eval_result_t  result  = {};
  EXPECT_EQ(cardano_uplc_evaluate(arena, program, CARDANO_UPLC_MACHINE_VERSION_V3, initial, &result), CARDANO_SUCCESS);

  *status_out = result.status;

  std::string rendered;
  if ((result.status == CARDANO_UPLC_EVAL_SUCCESS) && (result.result != nullptr))
  {
    cardano_buffer_t* buffer = nullptr;
    if (cardano_uplc_pretty_print_term(result.result, &buffer) == CARDANO_SUCCESS)
    {
      rendered.assign(reinterpret_cast<const char*>(cardano_buffer_get_data(buffer)), cardano_buffer_get_size(buffer));
      cardano_buffer_unref(&buffer);
      while (!rendered.empty() && (rendered.back() == '\0'))
      {
        rendered.pop_back();
      }
    }
  }

  cardano_uplc_arena_free(&arena);

  return rendered;
}

static std::string
eval_ok(const char* source)
{
  cardano_uplc_eval_status_t status = CARDANO_UPLC_EVAL_ERROR_TERM;
  std::string                out    = evaluate_to_render(source, &status);
  EXPECT_EQ(status, CARDANO_UPLC_EVAL_SUCCESS);
  return out;
}

TEST(cardano_uplc_builtin_body, blsG1ScalarMulPositiveNegativeAndZero)
{
  static const char* const kG =
    "(con bls12_381_G1_element 0x97f1d3a73197d7942695638c4fa9ac0fc3688c4f9774b905a14e3a3f171bac586c55e83ff97a1aeffb3af00adb22c6bb)";

  std::string mul_by_one =
    std::string("(program 1.0.0 [ [ (builtin bls12_381_G1_equal) [ [ (builtin bls12_381_G1_scalarMul) (con integer 1) ] ") + kG + " ] ] " + kG + " ])";
  EXPECT_EQ(eval_ok(mul_by_one.c_str()), "(con bool True)");

  std::string mul_by_neg_one =
    std::string("(program 1.0.0 [ [ (builtin bls12_381_G1_equal) [ [ (builtin bls12_381_G1_scalarMul) (con integer -1) ] ") + kG + " ] ] [ (builtin bls12_381_G1_neg) " + kG + " ] ])";
  EXPECT_EQ(eval_ok(mul_by_neg_one.c_str()), "(con bool True)");

  std::string mul_by_zero =
    std::string("(program 1.0.0 [ [ (builtin bls12_381_G1_equal) [ [ (builtin bls12_381_G1_scalarMul) (con integer 0) ] ") + kG + " ] ] [ [ (builtin bls12_381_G1_add) " + kG + " ] [ (builtin bls12_381_G1_neg) " + kG + " ] ] ])";
  EXPECT_EQ(eval_ok(mul_by_zero.c_str()), "(con bool True)");
}

TEST(cardano_uplc_builtin_body, blsG2ScalarMulPositiveNegativeAndZero)
{
  static const char* const kG =
    "(con bls12_381_G2_element 0x93e02b6052719f607dacd3a088274f65596bd0d09920b61ab5da61bbdc7f5049334cf11213945d57e5ac7d055d042b7e024aa2b2f08f0a91260805272dc51051c6e47ad4fa403b02b4510b647ae3d1770bac0326a805bbefd48056c8c121bdb8)";

  std::string mul_by_one =
    std::string("(program 1.0.0 [ [ (builtin bls12_381_G2_equal) [ [ (builtin bls12_381_G2_scalarMul) (con integer 1) ] ") + kG + " ] ] " + kG + " ])";
  EXPECT_EQ(eval_ok(mul_by_one.c_str()), "(con bool True)");

  std::string mul_by_neg_one =
    std::string("(program 1.0.0 [ [ (builtin bls12_381_G2_equal) [ [ (builtin bls12_381_G2_scalarMul) (con integer -1) ] ") + kG + " ] ] [ (builtin bls12_381_G2_neg) " + kG + " ] ])";
  EXPECT_EQ(eval_ok(mul_by_neg_one.c_str()), "(con bool True)");

  std::string mul_by_zero =
    std::string("(program 1.0.0 [ [ (builtin bls12_381_G2_equal) [ [ (builtin bls12_381_G2_scalarMul) (con integer 0) ] ") + kG + " ] ] [ [ (builtin bls12_381_G2_add) " + kG + " ] [ (builtin bls12_381_G2_neg) " + kG + " ] ] ])";
  EXPECT_EQ(eval_ok(mul_by_zero.c_str()), "(con bool True)");
}

TEST(cardano_uplc_builtin_body, dropListDropsAPrefixAndKeepsTheElementType)
{
  EXPECT_EQ(
    eval_ok("(program 1.0.0 [ [ (force (builtin dropList)) (con integer 2) ] (con (list integer) [1, 2, 3, 4, 5]) ])"),
    "(con (list integer) [3, 4, 5])");
  EXPECT_EQ(
    eval_ok("(program 1.0.0 [ [ (force (builtin dropList)) (con integer 0) ] (con (list integer) [1, 2, 3]) ])"),
    "(con (list integer) [1, 2, 3])");
}

TEST(cardano_uplc_builtin_body, dropListNegativeCountKeepsTheWholeListAndAtOrAboveLengthIsEmpty)
{
  EXPECT_EQ(
    eval_ok("(program 1.0.0 [ [ (force (builtin dropList)) (con integer -3) ] (con (list integer) [1, 2, 3]) ])"),
    "(con (list integer) [1, 2, 3])");
  EXPECT_EQ(
    eval_ok("(program 1.0.0 [ [ (force (builtin dropList)) (con integer 9) ] (con (list integer) [1, 2, 3]) ])"),
    "(con (list integer) [])");
}

TEST(cardano_uplc_builtin_body, dropListRejectsANonListSecondArgument)
{
  cardano_uplc_eval_status_t status = CARDANO_UPLC_EVAL_SUCCESS;
  (void)evaluate_to_render("(program 1.0.0 [ [ (force (builtin dropList)) (con integer 1) ] (con integer 7) ])", &status);
  EXPECT_EQ(status, CARDANO_UPLC_EVAL_ERROR_TERM);
}

TEST(cardano_uplc_builtin_body, listToArrayThenLengthOfArray)
{
  EXPECT_EQ(
    eval_ok("(program 1.0.0 [ (force (builtin listToArray)) (con (list integer) [10, 20, 30]) ])"),
    "(con (array integer) [10, 20, 30])");
  EXPECT_EQ(
    eval_ok("(program 1.0.0 [ (force (builtin lengthOfArray)) (con (array integer) [10, 20, 30]) ])"),
    "(con integer 3)");
  EXPECT_EQ(
    eval_ok("(program 1.0.0 [ (force (builtin lengthOfArray)) (con (array bool) []) ])"),
    "(con integer 0)");
}

TEST(cardano_uplc_builtin_body, lengthOfArrayRejectsAList)
{
  cardano_uplc_eval_status_t status = CARDANO_UPLC_EVAL_SUCCESS;
  (void)evaluate_to_render("(program 1.0.0 [ (force (builtin lengthOfArray)) (con (list integer) [1, 2]) ])", &status);
  EXPECT_EQ(status, CARDANO_UPLC_EVAL_ERROR_TERM);
}

TEST(cardano_uplc_builtin_body, indexArrayReturnsTheElementAtAnIndex)
{
  EXPECT_EQ(
    eval_ok("(program 1.0.0 [ [ (force (builtin indexArray)) (con (array integer) [10, 20, 30]) ] (con integer 0) ])"),
    "(con integer 10)");
  EXPECT_EQ(
    eval_ok("(program 1.0.0 [ [ (force (builtin indexArray)) (con (array integer) [10, 20, 30]) ] (con integer 2) ])"),
    "(con integer 30)");
}

TEST(cardano_uplc_builtin_body, indexArrayNegativeOrOutOfRangeIsAScriptError)
{
  cardano_uplc_eval_status_t negative = CARDANO_UPLC_EVAL_SUCCESS;
  (void)evaluate_to_render("(program 1.0.0 [ [ (force (builtin indexArray)) (con (array integer) [10, 20]) ] (con integer -1) ])", &negative);
  EXPECT_EQ(negative, CARDANO_UPLC_EVAL_ERROR_TERM);

  cardano_uplc_eval_status_t past_end = CARDANO_UPLC_EVAL_SUCCESS;
  (void)evaluate_to_render("(program 1.0.0 [ [ (force (builtin indexArray)) (con (array integer) [10, 20]) ] (con integer 2) ])", &past_end);
  EXPECT_EQ(past_end, CARDANO_UPLC_EVAL_ERROR_TERM);
}

TEST(cardano_uplc_builtin_body, indexArrayRejectsAList)
{
  cardano_uplc_eval_status_t status = CARDANO_UPLC_EVAL_SUCCESS;
  (void)evaluate_to_render("(program 1.0.0 [ [ (force (builtin indexArray)) (con (list integer) [1, 2]) ] (con integer 0) ])", &status);
  EXPECT_EQ(status, CARDANO_UPLC_EVAL_ERROR_TERM);
}

TEST(cardano_uplc_builtin_body, blsG1MultiScalarMulMatchesScalarMulAndIsIdentityWhenEmpty)
{
  static const char* const kG =
    "(con bls12_381_G1_element 0x97f1d3a73197d7942695638c4fa9ac0fc3688c4f9774b905a14e3a3f171bac586c55e83ff97a1aeffb3af00adb22c6bb)";

  std::string g1_point = "0x97f1d3a73197d7942695638c4fa9ac0fc3688c4f9774b905a14e3a3f171bac586c55e83ff97a1aeffb3af00adb22c6bb";
  std::string msm =
    std::string("(program 1.0.0 [ [ (builtin bls12_381_G1_equal) ") + "[ [ (builtin bls12_381_G1_multiScalarMul) (con (list integer) [3]) ] (con (list bls12_381_G1_element) [" + g1_point + "]) ] ] " + "[ [ (builtin bls12_381_G1_scalarMul) (con integer 3) ] " + std::string(kG) + " ] ])";
  EXPECT_EQ(eval_ok(msm.c_str()), "(con bool True)");

  std::string empty =
    std::string("(program 1.0.0 [ [ (builtin bls12_381_G1_equal) ") + "[ [ (builtin bls12_381_G1_multiScalarMul) (con (list integer) []) ] (con (list bls12_381_G1_element) []) ] ] " + "(con bls12_381_G1_element 0xc00000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000) ])";
  EXPECT_EQ(eval_ok(empty.c_str()), "(con bool True)");
}

TEST(cardano_uplc_builtin_body, blsG2MultiScalarMulMatchesScalarMul)
{
  static const char* const kG =
    "(con bls12_381_G2_element 0x93e02b6052719f607dacd3a088274f65596bd0d09920b61ab5da61bbdc7f5049334cf11213945d57e5ac7d055d042b7e024aa2b2f08f0a91260805272dc51051c6e47ad4fa403b02b4510b647ae3d1770bac0326a805bbefd48056c8c121bdb8)";

  std::string g2_point =
    "0x93e02b6052719f607dacd3a088274f65596bd0d09920b61ab5da61bbdc7f5049334cf11213945d57e5ac7d055d042b7e024aa2b2f08f0a91260805272dc51051c6e47ad4fa403b02b4510b647ae3d1770bac0326a805bbefd48056c8c121bdb8";
  std::string msm =
    std::string("(program 1.0.0 [ [ (builtin bls12_381_G2_equal) ") + "[ [ (builtin bls12_381_G2_multiScalarMul) (con (list integer) [5]) ] (con (list bls12_381_G2_element) [" + g2_point + "]) ] ] " + "[ [ (builtin bls12_381_G2_scalarMul) (con integer 5) ] " + std::string(kG) + " ] ])";
  EXPECT_EQ(eval_ok(msm.c_str()), "(con bool True)");
}

TEST(cardano_uplc_builtin_body, addAndSubtractAndMultiply)
{
  EXPECT_EQ(eval_ok("(program 1.0.0 [ [ (builtin addInteger) (con integer 2) ] (con integer 3) ])"), "(con integer 5)");
  EXPECT_EQ(eval_ok("(program 1.0.0 [ [ (builtin subtractInteger) (con integer 2) ] (con integer 5) ])"), "(con integer -3)");
  EXPECT_EQ(eval_ok("(program 1.0.0 [ [ (builtin multiplyInteger) (con integer -4) ] (con integer 3) ])"), "(con integer -12)");
}

TEST(cardano_uplc_builtin_body, divideAndModFloorRoundTowardNegativeInfinity)
{
  EXPECT_EQ(eval_ok("(program 1.0.0 [ [ (builtin divideInteger) (con integer 7) ] (con integer 2) ])"), "(con integer 3)");
  EXPECT_EQ(eval_ok("(program 1.0.0 [ [ (builtin divideInteger) (con integer -7) ] (con integer 2) ])"), "(con integer -4)");
  EXPECT_EQ(eval_ok("(program 1.0.0 [ [ (builtin divideInteger) (con integer 7) ] (con integer -2) ])"), "(con integer -4)");
  EXPECT_EQ(eval_ok("(program 1.0.0 [ [ (builtin divideInteger) (con integer -7) ] (con integer -2) ])"), "(con integer 3)");

  EXPECT_EQ(eval_ok("(program 1.0.0 [ [ (builtin modInteger) (con integer -7) ] (con integer 2) ])"), "(con integer 1)");
  EXPECT_EQ(eval_ok("(program 1.0.0 [ [ (builtin modInteger) (con integer 7) ] (con integer -2) ])"), "(con integer -1)");
}

TEST(cardano_uplc_builtin_body, quotientAndRemainderTruncateTowardZero)
{
  EXPECT_EQ(eval_ok("(program 1.0.0 [ [ (builtin quotientInteger) (con integer -7) ] (con integer 2) ])"), "(con integer -3)");
  EXPECT_EQ(eval_ok("(program 1.0.0 [ [ (builtin quotientInteger) (con integer 7) ] (con integer -2) ])"), "(con integer -3)");

  EXPECT_EQ(eval_ok("(program 1.0.0 [ [ (builtin remainderInteger) (con integer -7) ] (con integer 2) ])"), "(con integer -1)");
  EXPECT_EQ(eval_ok("(program 1.0.0 [ [ (builtin remainderInteger) (con integer 7) ] (con integer -2) ])"), "(con integer 1)");
}

TEST(cardano_uplc_builtin_body, integerArithmeticAgreesWithBigintsAroundWordBoundaries)
{
  // Arrange: the values around 2^63, 2^64, 2^127 and 2^128, where the machine
  // changes between native, 128-bit and big integer arithmetic.
  static const char* const kMagnitudes[] = {
    "0", "1", "2", "3", "4294967296", "9223372036854775806", "9223372036854775807", "9223372036854775808",
    "9223372036854775809", "18446744073709551614", "18446744073709551615", "18446744073709551616",
    "18446744073709551617", "170141183460469231731687303715884105727", "170141183460469231731687303715884105728",
    "170141183460469231731687303715884105729", "340282366920938463463374607431768211454",
    "340282366920938463463374607431768211455", "340282366920938463463374607431768211456",
    "340282366920938463463374607431768211457"
  };
  static const char* const kOperations[] = {
    "addInteger", "subtractInteger", "multiplyInteger", "quotientInteger", "remainderInteger", "divideInteger", "modInteger"
  };

  std::vector<std::string> values;

  for (const char* magnitude: kMagnitudes)
  {
    values.emplace_back(magnitude);

    if (std::string(magnitude) != "0")
    {
      values.push_back(std::string("-") + magnitude);
    }
  }

  for (const std::string& x: values)
  {
    for (const std::string& y: values)
    {
      cardano_bigint_t* a         = nullptr;
      cardano_bigint_t* b         = nullptr;
      cardano_bigint_t* quotient  = nullptr;
      cardano_bigint_t* remainder = nullptr;

      ASSERT_EQ(cardano_bigint_from_string(x.c_str(), x.size(), 10, &a), CARDANO_SUCCESS);
      ASSERT_EQ(cardano_bigint_from_string(y.c_str(), y.size(), 10, &b), CARDANO_SUCCESS);
      ASSERT_EQ(cardano_bigint_from_int(0, &quotient), CARDANO_SUCCESS);
      ASSERT_EQ(cardano_bigint_from_int(0, &remainder), CARDANO_SUCCESS);

      for (size_t op = 0U; op < 7U; ++op)
      {
        const bool        divides  = op >= 3U;
        const std::string program  = std::string("(program 1.0.0 [ [ (builtin ") + kOperations[op] + ") (con integer " + x + ") ] (con integer " + y + ") ])";
        cardano_bigint_t* expected = quotient;

        if (divides && cardano_bigint_is_zero(b))
        {
          cardano_uplc_eval_status_t status = CARDANO_UPLC_EVAL_SUCCESS;
          (void)evaluate_to_render(program.c_str(), &status);
          EXPECT_EQ(status, CARDANO_UPLC_EVAL_ERROR_TERM) << program;
          continue;
        }

        if (op == 0U)
        {
          cardano_bigint_add(a, b, quotient);
        }
        else if (op == 1U)
        {
          cardano_bigint_subtract(a, b, quotient);
        }
        else if (op == 2U)
        {
          cardano_bigint_multiply(a, b, quotient);
        }
        else
        {
          cardano_bigint_divide_and_reminder(a, b, quotient, remainder);

          if ((op >= 5U) && !cardano_bigint_is_zero(remainder) && (cardano_bigint_signum(remainder) != cardano_bigint_signum(b)))
          {
            cardano_bigint_decrement(quotient);
            cardano_bigint_add(remainder, b, remainder);
          }

          expected = ((op == 3U) || (op == 5U)) ? quotient : remainder;
        }

        // Act & Assert
        std::string text(cardano_bigint_get_string_size(expected, 10), '\0');
        ASSERT_EQ(cardano_bigint_to_string(expected, &text[0], text.size(), 10), CARDANO_SUCCESS);
        EXPECT_EQ(eval_ok(program.c_str()), std::string("(con integer ") + text.c_str() + ")") << program;
      }

      cardano_bigint_unref(&a);
      cardano_bigint_unref(&b);
      cardano_bigint_unref(&quotient);
      cardano_bigint_unref(&remainder);
    }
  }
}

TEST(cardano_uplc_builtin_body, divideByZeroIsAScriptError)
{
  cardano_uplc_eval_status_t status = CARDANO_UPLC_EVAL_SUCCESS;
  (void)evaluate_to_render("(program 1.0.0 [ [ (builtin divideInteger) (con integer 7) ] (con integer 0) ])", &status);
  EXPECT_EQ(status, CARDANO_UPLC_EVAL_ERROR_TERM);
}

TEST(cardano_uplc_builtin_body, integerComparisons)
{
  EXPECT_EQ(eval_ok("(program 1.0.0 [ [ (builtin equalsInteger) (con integer 3) ] (con integer 3) ])"), "(con bool True)");
  EXPECT_EQ(eval_ok("(program 1.0.0 [ [ (builtin lessThanInteger) (con integer 2) ] (con integer 3) ])"), "(con bool True)");
  EXPECT_EQ(eval_ok("(program 1.0.0 [ [ (builtin lessThanEqualsInteger) (con integer 3) ] (con integer 3) ])"), "(con bool True)");
}

TEST(cardano_uplc_builtin_body, appendConsAndSlice)
{
  EXPECT_EQ(eval_ok("(program 1.0.0 [ [ (builtin appendByteString) (con bytestring #0102) ] (con bytestring #0304) ])"), "(con bytestring #01020304)");
  EXPECT_EQ(eval_ok("(program 1.0.0 [ [ (builtin consByteString) (con integer 255) ] (con bytestring #0102) ])"), "(con bytestring #ff0102)");
  EXPECT_EQ(eval_ok("(program 1.0.0 [ [ [ (builtin sliceByteString) (con integer 1) ] (con integer 2) ] (con bytestring #01020304) ])"), "(con bytestring #0203)");
  EXPECT_EQ(eval_ok("(program 1.0.0 [ [ [ (builtin sliceByteString) (con integer 2) ] (con integer 99) ] (con bytestring #01020304) ])"), "(con bytestring #0304)");
}

TEST(cardano_uplc_builtin_body, consByteStringRangeCheckRejectsOutOfRangeByte)
{
  cardano_uplc_eval_status_t status = CARDANO_UPLC_EVAL_SUCCESS;
  (void)evaluate_to_render("(program 1.0.0 [ [ (builtin consByteString) (con integer 256) ] (con bytestring #01) ])", &status);
  EXPECT_EQ(status, CARDANO_UPLC_EVAL_ERROR_TERM);
}

TEST(cardano_uplc_builtin_body, lengthAndIndex)
{
  EXPECT_EQ(eval_ok("(program 1.0.0 [ (builtin lengthOfByteString) (con bytestring #010203) ])"), "(con integer 3)");
  EXPECT_EQ(eval_ok("(program 1.0.0 [ [ (builtin indexByteString) (con bytestring #0a0b0c) ] (con integer 1) ])"), "(con integer 11)");
}

TEST(cardano_uplc_builtin_body, indexByteStringOutOfRangeIsAScriptError)
{
  cardano_uplc_eval_status_t status = CARDANO_UPLC_EVAL_SUCCESS;
  (void)evaluate_to_render("(program 1.0.0 [ [ (builtin indexByteString) (con bytestring #0a0b) ] (con integer 2) ])", &status);
  EXPECT_EQ(status, CARDANO_UPLC_EVAL_ERROR_TERM);
}

TEST(cardano_uplc_builtin_body, byteStringComparisons)
{
  EXPECT_EQ(eval_ok("(program 1.0.0 [ [ (builtin equalsByteString) (con bytestring #0102) ] (con bytestring #0102) ])"), "(con bool True)");
  EXPECT_EQ(eval_ok("(program 1.0.0 [ [ (builtin lessThanByteString) (con bytestring #0102) ] (con bytestring #0103) ])"), "(con bool True)");
}

TEST(cardano_uplc_builtin_body, bitwiseAndOrXorWithPad)
{
  EXPECT_EQ(eval_ok("(program 1.0.0 [ [ [ (builtin andByteString) (con bool False) ] (con bytestring #ff0f) ] (con bytestring #0fff) ])"), "(con bytestring #0f0f)");
  EXPECT_EQ(eval_ok("(program 1.0.0 [ [ [ (builtin orByteString) (con bool False) ] (con bytestring #f000) ] (con bytestring #000f) ])"), "(con bytestring #f00f)");
  EXPECT_EQ(eval_ok("(program 1.0.0 [ [ [ (builtin xorByteString) (con bool True) ] (con bytestring #ff) ] (con bytestring #ff00) ])"), "(con bytestring #0000)");
  EXPECT_EQ(eval_ok("(program 1.0.0 [ (builtin complementByteString) (con bytestring #0fff) ])"), "(con bytestring #f000)");
}

TEST(cardano_uplc_builtin_body, countAndFindBits)
{
  EXPECT_EQ(eval_ok("(program 1.0.0 [ (builtin countSetBits) (con bytestring #ff01) ])"), "(con integer 9)");
  EXPECT_EQ(eval_ok("(program 1.0.0 [ (builtin findFirstSetBit) (con bytestring #0080) ])"), "(con integer 7)");
  EXPECT_EQ(eval_ok("(program 1.0.0 [ (builtin findFirstSetBit) (con bytestring #0000) ])"), "(con integer -1)");
}

TEST(cardano_uplc_builtin_body, shiftAndRotateAndReplicate)
{
  EXPECT_EQ(eval_ok("(program 1.0.0 [ [ (builtin shiftByteString) (con bytestring #01) ] (con integer 1) ])"), "(con bytestring #02)");
  EXPECT_EQ(eval_ok("(program 1.0.0 [ [ (builtin shiftByteString) (con bytestring #80) ] (con integer -1) ])"), "(con bytestring #40)");
  EXPECT_EQ(eval_ok("(program 1.0.0 [ [ (builtin rotateByteString) (con bytestring #80) ] (con integer 1) ])"), "(con bytestring #01)");
  EXPECT_EQ(eval_ok("(program 1.0.0 [ [ (builtin replicateByte) (con integer 3) ] (con integer 171) ])"), "(con bytestring #ababab)");
}

TEST(cardano_uplc_builtin_body, integerByteStringRoundTrip)
{
  EXPECT_EQ(eval_ok("(program 1.0.0 [ [ [ (builtin integerToByteString) (con bool True) ] (con integer 4) ] (con integer 258) ])"), "(con bytestring #00000102)");
  EXPECT_EQ(eval_ok("(program 1.0.0 [ [ [ (builtin integerToByteString) (con bool False) ] (con integer 4) ] (con integer 258) ])"), "(con bytestring #02010000)");
  EXPECT_EQ(eval_ok("(program 1.0.0 [ [ (builtin byteStringToInteger) (con bool True) ] (con bytestring #0102) ])"), "(con integer 258)");
}

/* BOOL, UNIT, STRING, PAIR AND LIST BODIES ******************************/

TEST(cardano_uplc_builtin_body, ifThenElseSelectsTheChosenBranch)
{
  EXPECT_EQ(
    eval_ok("(program 1.0.0 [ [ [ (force (builtin ifThenElse)) (con bool True) ] (con integer 1) ] (con integer 2) ])"),
    "(con integer 1)");
  EXPECT_EQ(
    eval_ok("(program 1.0.0 [ [ [ (force (builtin ifThenElse)) (con bool False) ] (con integer 1) ] (con integer 2) ])"),
    "(con integer 2)");
}

TEST(cardano_uplc_builtin_body, chooseUnitTypeChecksAndReturnsSecond)
{
  EXPECT_EQ(
    eval_ok("(program 1.0.0 [ [ (force (builtin chooseUnit)) (con unit ()) ] (con integer 7) ])"),
    "(con integer 7)");
}

TEST(cardano_uplc_builtin_body, chooseUnitOnNonUnitIsAScriptError)
{
  cardano_uplc_eval_status_t status = CARDANO_UPLC_EVAL_SUCCESS;
  (void)evaluate_to_render(
    "(program 1.0.0 [ [ (force (builtin chooseUnit)) (con integer 0) ] (con integer 7) ])", &status);
  EXPECT_EQ(status, CARDANO_UPLC_EVAL_ERROR_TERM);
}

TEST(cardano_uplc_builtin_body, traceTypeChecksAndReturnsSecond)
{
  EXPECT_EQ(
    eval_ok("(program 1.0.0 [ [ (force (builtin trace)) (con string \"hi\") ] (con integer 9) ])"),
    "(con integer 9)");
}

TEST(cardano_uplc_builtin_body, traceOnNonStringIsAScriptError)
{
  cardano_uplc_eval_status_t status = CARDANO_UPLC_EVAL_SUCCESS;
  (void)evaluate_to_render(
    "(program 1.0.0 [ [ (force (builtin trace)) (con integer 0) ] (con integer 9) ])", &status);
  EXPECT_EQ(status, CARDANO_UPLC_EVAL_ERROR_TERM);
}

TEST(cardano_uplc_builtin_body, appendAndEqualsString)
{
  EXPECT_EQ(
    eval_ok("(program 1.0.0 [ [ (builtin appendString) (con string \"Ola \") ] (con string \"mundo!\") ])"),
    "(con string \"Ola mundo!\")");
  EXPECT_EQ(
    eval_ok("(program 1.0.0 [ [ (builtin equalsString) (con string \"ab\") ] (con string \"ab\") ])"),
    "(con bool True)");
  EXPECT_EQ(
    eval_ok("(program 1.0.0 [ [ (builtin equalsString) (con string \"ab\") ] (con string \"ac\") ])"),
    "(con bool False)");
}

TEST(cardano_uplc_builtin_body, encodeAndDecodeUtf8RoundTrip)
{
  EXPECT_EQ(
    eval_ok("(program 1.0.0 [ (builtin encodeUtf8) (con string \"Ola\") ])"),
    "(con bytestring #4f6c61)");
  EXPECT_EQ(
    eval_ok("(program 1.0.0 [ (builtin decodeUtf8) (con bytestring #4f6c61) ])"),
    "(con string \"Ola\")");
}

static cardano_uplc_budget_t
spent_by_evaluate(const char* source, cardano_uplc_machine_version_t version)
{
  cardano_uplc_arena_t*         arena   = new_arena();
  const cardano_uplc_program_t* program = nullptr;
  size_t                        offset  = 0U;

  EXPECT_EQ(cardano_uplc_parse_program(arena, source, std::strlen(source), &program, &offset), CARDANO_SUCCESS);

  const cardano_uplc_budget_t initial = { 100000000000LL, 100000000000LL };
  cardano_uplc_eval_result_t  result  = {};
  EXPECT_EQ(cardano_uplc_evaluate(arena, program, version, initial, &result), CARDANO_SUCCESS);
  EXPECT_EQ(result.status, CARDANO_UPLC_EVAL_SUCCESS);

  cardano_uplc_arena_free(&arena);

  return result.spent;
}

static cardano_uplc_budget_t
spent_under_semantics(
  const char*                       source,
  cardano_uplc_cost_model_version_t cost_version,
  cardano_uplc_builtin_semantics_t  semantics)
{
  cardano_uplc_arena_t*         arena   = new_arena();
  const cardano_uplc_program_t* program = nullptr;
  size_t                        offset  = 0U;

  EXPECT_EQ(cardano_uplc_parse_program(arena, source, std::strlen(source), &program, &offset), CARDANO_SUCCESS);

  cardano_uplc_cost_model_t model;
  model.machine  = cardano_uplc_machine_costs_default(cost_version);
  model.builtins = (cost_version == CARDANO_UPLC_COST_MODEL_VERSION_V1) ? cardano_uplc_builtin_costs_v1() : cardano_uplc_builtin_costs_v3();

  const cardano_uplc_budget_t initial = { 100000000000LL, 100000000000LL };
  cardano_uplc_eval_result_t  result  = {};
  EXPECT_EQ(
    cardano_uplc_int_evaluate_with_costs(arena, program, &model, semantics, 11U, initial, &result),
    CARDANO_SUCCESS);
  EXPECT_EQ(result.status, CARDANO_UPLC_EVAL_SUCCESS);

  cardano_uplc_arena_free(&arena);

  return result.spent;
}

TEST(cardano_uplc_evaluate, v3CostsStringsUnderTheVanRossemVariant)
{
  const char* source = "(program 1.0.0 [ (builtin encodeUtf8) (con string \"abcdefgh\") ])";

  const cardano_uplc_budget_t spent = spent_by_evaluate(source, CARDANO_UPLC_MACHINE_VERSION_V3);
  const cardano_uplc_budget_t e     = spent_under_semantics(
    source, CARDANO_UPLC_COST_MODEL_VERSION_V3, CARDANO_UPLC_SEMANTICS_E);
  const cardano_uplc_budget_t c = spent_under_semantics(
    source, CARDANO_UPLC_COST_MODEL_VERSION_V3, CARDANO_UPLC_SEMANTICS_C);

  EXPECT_EQ(spent.cpu, e.cpu);
  EXPECT_EQ(spent.mem, e.mem);
  EXPECT_NE(spent.cpu, c.cpu);
}

TEST(cardano_uplc_evaluate, v1CostsStringsUnderTheVanRossemVariant)
{
  const char* source = "(program 1.0.0 [ (builtin encodeUtf8) (con string \"abcdefgh\") ])";

  const cardano_uplc_budget_t spent = spent_by_evaluate(source, CARDANO_UPLC_MACHINE_VERSION_V1);
  const cardano_uplc_budget_t d     = spent_under_semantics(
    source, CARDANO_UPLC_COST_MODEL_VERSION_V1, CARDANO_UPLC_SEMANTICS_D);
  const cardano_uplc_budget_t b = spent_under_semantics(
    source, CARDANO_UPLC_COST_MODEL_VERSION_V1, CARDANO_UPLC_SEMANTICS_B);

  EXPECT_EQ(spent.cpu, d.cpu);
  EXPECT_EQ(spent.mem, d.mem);
  EXPECT_NE(spent.cpu, b.cpu);
}

TEST(cardano_uplc_builtin_body, consByteStringRangeCheckFollowsTheDijkstraVariants)
{
  const char* source = "(program 1.0.0 [ [ (builtin consByteString) (con integer 256) ] (con bytestring #01) ])";

  cardano_uplc_arena_t*         arena   = new_arena();
  const cardano_uplc_program_t* program = nullptr;
  size_t                        offset  = 0U;

  ASSERT_EQ(cardano_uplc_parse_program(arena, source, std::strlen(source), &program, &offset), CARDANO_SUCCESS);

  cardano_uplc_cost_model_t model;
  model.machine  = cardano_uplc_machine_costs_default(CARDANO_UPLC_COST_MODEL_VERSION_V3);
  model.builtins = cardano_uplc_builtin_costs_v3();

  const cardano_uplc_budget_t initial = { 100000000000LL, 100000000000LL };
  cardano_uplc_eval_result_t  result  = {};

  EXPECT_EQ(
    cardano_uplc_int_evaluate_with_costs(arena, program, &model, CARDANO_UPLC_SEMANTICS_F, 12U, initial, &result),
    CARDANO_SUCCESS);
  EXPECT_EQ(result.status, CARDANO_UPLC_EVAL_SUCCESS);

  EXPECT_EQ(
    cardano_uplc_int_evaluate_with_costs(arena, program, &model, CARDANO_UPLC_SEMANTICS_G, 12U, initial, &result),
    CARDANO_SUCCESS);
  EXPECT_EQ(result.status, CARDANO_UPLC_EVAL_ERROR_TERM);

  cardano_uplc_arena_free(&arena);
}

TEST(cardano_uplc_builtin_body, decodeUtf8OnInvalidBytesIsAScriptError)
{
  cardano_uplc_eval_status_t status = CARDANO_UPLC_EVAL_SUCCESS;
  (void)evaluate_to_render("(program 1.0.0 [ (builtin decodeUtf8) (con bytestring #ff) ])", &status);
  EXPECT_EQ(status, CARDANO_UPLC_EVAL_ERROR_TERM);
}

TEST(cardano_uplc_builtin_body, fstPairAndSndPair)
{
  EXPECT_EQ(
    eval_ok("(program 1.0.0 [ (force (force (builtin fstPair))) (con (pair integer bool) (42, False)) ])"),
    "(con integer 42)");
  EXPECT_EQ(
    eval_ok("(program 1.0.0 [ (force (force (builtin sndPair))) (con (pair integer bool) (42, False)) ])"),
    "(con bool False)");
}

TEST(cardano_uplc_builtin_body, chooseListBranchesOnEmptiness)
{
  EXPECT_EQ(
    eval_ok("(program 1.0.0 [ [ [ (force (force (builtin chooseList))) (con (list integer) []) ] (con integer 1) ] (con integer 2) ])"),
    "(con integer 1)");
  EXPECT_EQ(
    eval_ok("(program 1.0.0 [ [ [ (force (force (builtin chooseList))) (con (list integer) [9]) ] (con integer 1) ] (con integer 2) ])"),
    "(con integer 2)");
}

TEST(cardano_uplc_builtin_body, mkConsPrependsAnElement)
{
  EXPECT_EQ(
    eval_ok("(program 1.0.0 [ [ (force (builtin mkCons)) (con integer 0) ] (con (list integer) [1,2]) ])"),
    "(con (list integer) [0, 1, 2])");
}

TEST(cardano_uplc_builtin_body, mkConsOnTypeMismatchIsAScriptError)
{
  cardano_uplc_eval_status_t status = CARDANO_UPLC_EVAL_SUCCESS;
  (void)evaluate_to_render(
    "(program 1.0.0 [ [ (force (builtin mkCons)) (con bool True) ] (con (list integer) [1,2]) ])", &status);
  EXPECT_EQ(status, CARDANO_UPLC_EVAL_ERROR_TERM);
}

TEST(cardano_uplc_builtin_body, headAndTailList)
{
  EXPECT_EQ(
    eval_ok("(program 1.0.0 [ (force (builtin headList)) (con (list integer) [3,4,5]) ])"),
    "(con integer 3)");
  EXPECT_EQ(
    eval_ok("(program 1.0.0 [ (force (builtin tailList)) (con (list integer) [3,4,5]) ])"),
    "(con (list integer) [4, 5])");
}

TEST(cardano_uplc_builtin_body, headListOnEmptyIsAScriptError)
{
  cardano_uplc_eval_status_t status = CARDANO_UPLC_EVAL_SUCCESS;
  (void)evaluate_to_render("(program 1.0.0 [ (force (builtin headList)) (con (list integer) []) ])", &status);
  EXPECT_EQ(status, CARDANO_UPLC_EVAL_ERROR_TERM);
}

TEST(cardano_uplc_builtin_body, tailListOnEmptyIsAScriptError)
{
  cardano_uplc_eval_status_t status = CARDANO_UPLC_EVAL_SUCCESS;
  (void)evaluate_to_render("(program 1.0.0 [ (force (builtin tailList)) (con (list integer) []) ])", &status);
  EXPECT_EQ(status, CARDANO_UPLC_EVAL_ERROR_TERM);
}

TEST(cardano_uplc_builtin_body, nullList)
{
  EXPECT_EQ(
    eval_ok("(program 1.0.0 [ (force (builtin nullList)) (con (list integer) []) ])"),
    "(con bool True)");
  EXPECT_EQ(
    eval_ok("(program 1.0.0 [ (force (builtin nullList)) (con (list integer) [1]) ])"),
    "(con bool False)");
}

/* DATA BUILTINS **********************************************************/

TEST(cardano_uplc_builtin_body, iDataAndUnIDataRoundTrip)
{
  EXPECT_EQ(
    eval_ok("(program 1.0.0 [ (builtin iData) (con integer 42) ])"),
    "(con data (I 42))");
  EXPECT_EQ(
    eval_ok("(program 1.0.0 [ (builtin unIData) [ (builtin iData) (con integer -7) ] ])"),
    "(con integer -7)");
}

TEST(cardano_uplc_builtin_body, bDataAndUnBDataRoundTrip)
{
  EXPECT_EQ(
    eval_ok("(program 1.0.0 [ (builtin bData) (con bytestring #deadbeef) ])"),
    "(con data (B #deadbeef))");
  EXPECT_EQ(
    eval_ok("(program 1.0.0 [ (builtin unBData) [ (builtin bData) (con bytestring #cafe) ] ])"),
    "(con bytestring #cafe)");
}

TEST(cardano_uplc_builtin_body, constrDataStoresTheRawAlternative)
{
  EXPECT_EQ(
    eval_ok("(program 1.0.0 [ [ (builtin constrData) (con integer 1) ] (con (list data) [I 7, I 9]) ])"),
    "(con data (Constr 1 [I 7, I 9]))");
  EXPECT_EQ(
    eval_ok("(program 1.0.0 [ [ (builtin constrData) (con integer 200) ] (con (list data) []) ])"),
    "(con data (Constr 200 []))");
}

TEST(cardano_uplc_builtin_body, unConstrDataSurfacesTagAndFields)
{
  EXPECT_EQ(
    eval_ok("(program 1.0.0 [ (force (force (builtin fstPair))) "
            "[ (builtin unConstrData) (con data (Constr 5 [I 1])) ] ])"),
    "(con integer 5)");
  EXPECT_EQ(
    eval_ok("(program 1.0.0 [ (force (force (builtin sndPair))) "
            "[ (builtin unConstrData) (con data (Constr 5 [I 1, I 2])) ] ])"),
    "(con (list data) [I 1, I 2])");
}

TEST(cardano_uplc_builtin_body, listDataAndUnListDataRoundTrip)
{
  EXPECT_EQ(
    eval_ok("(program 1.0.0 [ (builtin listData) (con (list data) [I 1, I 2]) ])"),
    "(con data (List [I 1, I 2]))");
  EXPECT_EQ(
    eval_ok("(program 1.0.0 [ (builtin unListData) (con data (List [I 3, I 4])) ])"),
    "(con (list data) [I 3, I 4])");
}

TEST(cardano_uplc_builtin_body, mapDataAndUnMapDataRoundTrip)
{
  EXPECT_EQ(
    eval_ok("(program 1.0.0 [ (builtin mapData) "
            "(con (list (pair data data)) [(I 1, B #ff)]) ])"),
    "(con data (Map [(I 1, B #ff)]))");
  EXPECT_EQ(
    eval_ok("(program 1.0.0 [ (builtin unMapData) "
            "(con data (Map [(I 1, I 2)])) ])"),
    "(con (list (pair data data)) [(I 1, I 2)])");
}

TEST(cardano_uplc_builtin_body, chooseDataSelectsByKind)
{
  const char* tmpl =
    "(program 1.0.0 [ [ [ [ [ [ (force (builtin chooseData)) %s ] "
    "(con integer 1) ] (con integer 2) ] (con integer 3) ] (con integer 4) ] (con integer 5) ])";

  char buffer[512];

  std::snprintf(buffer, sizeof(buffer), tmpl, "(con data (Constr 0 []))");
  EXPECT_EQ(eval_ok(buffer), "(con integer 1)");

  std::snprintf(buffer, sizeof(buffer), tmpl, "(con data (Map []))");
  EXPECT_EQ(eval_ok(buffer), "(con integer 2)");

  std::snprintf(buffer, sizeof(buffer), tmpl, "(con data (List []))");
  EXPECT_EQ(eval_ok(buffer), "(con integer 3)");

  std::snprintf(buffer, sizeof(buffer), tmpl, "(con data (I 99))");
  EXPECT_EQ(eval_ok(buffer), "(con integer 4)");

  std::snprintf(buffer, sizeof(buffer), tmpl, "(con data (B #ab))");
  EXPECT_EQ(eval_ok(buffer), "(con integer 5)");
}

TEST(cardano_uplc_builtin_body, equalsDataTrueAndFalse)
{
  EXPECT_EQ(
    eval_ok("(program 1.0.0 [ [ (builtin equalsData) (con data (I 5)) ] (con data (I 5)) ])"),
    "(con bool True)");
  EXPECT_EQ(
    eval_ok("(program 1.0.0 [ [ (builtin equalsData) (con data (I 5)) ] (con data (I 6)) ])"),
    "(con bool False)");
}

TEST(cardano_uplc_builtin_body, mkPairDataBuildsAProtoPair)
{
  EXPECT_EQ(
    eval_ok("(program 1.0.0 [ [ (builtin mkPairData) (con data (I 1)) ] (con data (B #ff)) ])"),
    "(con (pair data data) (I 1, B #ff))");
  EXPECT_EQ(
    eval_ok("(program 1.0.0 [ (force (force (builtin fstPair))) "
            "[ [ (builtin mkPairData) (con data (I 1)) ] (con data (B #ff)) ] ])"),
    "(con data (I 1))");
}

TEST(cardano_uplc_builtin_body, mkNilDataAndMkNilPairDataBuildEmptyLists)
{
  EXPECT_EQ(
    eval_ok("(program 1.0.0 [ (builtin mkNilData) (con unit ()) ])"),
    "(con (list data) [])");
  EXPECT_EQ(
    eval_ok("(program 1.0.0 [ (builtin mkNilPairData) (con unit ()) ])"),
    "(con (list (pair data data)) [])");
}

TEST(cardano_uplc_builtin_body, serialiseDataProducesCanonicalCbor)
{
  EXPECT_EQ(
    eval_ok("(program 1.0.0 [ (builtin serialiseData) (con data (I 5)) ])"),
    "(con bytestring #05)");
  EXPECT_EQ(
    eval_ok("(program 1.0.0 [ (builtin serialiseData) (con data (B #deadbeef)) ])"),
    "(con bytestring #44deadbeef)");
  EXPECT_EQ(
    eval_ok("(program 1.0.0 [ (builtin serialiseData) (con data (Constr 0 [I 1])) ])"),
    "(con bytestring #d8799f01ff)");
}

TEST(cardano_uplc_builtin_body, dataDeconstructorOnWrongShapeIsAScriptError)
{
  cardano_uplc_eval_status_t status = CARDANO_UPLC_EVAL_SUCCESS;
  (void)evaluate_to_render("(program 1.0.0 [ (builtin unIData) (con data (B #ff)) ])", &status);
  EXPECT_EQ(status, CARDANO_UPLC_EVAL_ERROR_TERM);

  status = CARDANO_UPLC_EVAL_SUCCESS;
  (void)evaluate_to_render("(program 1.0.0 [ (builtin unConstrData) (con data (I 1)) ])", &status);
  EXPECT_EQ(status, CARDANO_UPLC_EVAL_ERROR_TERM);

  status = CARDANO_UPLC_EVAL_SUCCESS;
  (void)evaluate_to_render("(program 1.0.0 [ (builtin unBData) (con data (List [])) ])", &status);
  EXPECT_EQ(status, CARDANO_UPLC_EVAL_ERROR_TERM);
}

/* CRYPTO BUILTINS - KNOWN-ANSWER TESTS **********************************/

TEST(cardano_uplc_builtin_body, sha2256KnownAnswers)
{
  EXPECT_EQ(
    eval_ok("(program 1.0.0 [ (builtin sha2_256) (con bytestring #) ])"),
    "(con bytestring #e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855)");
  EXPECT_EQ(
    eval_ok("(program 1.0.0 [ (builtin sha2_256) (con bytestring #616263) ])"),
    "(con bytestring #ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad)");
}

TEST(cardano_uplc_builtin_body, blake2b256KnownAnswers)
{
  EXPECT_EQ(
    eval_ok("(program 1.0.0 [ (builtin blake2b_256) (con bytestring #) ])"),
    "(con bytestring #0e5751c026e543b2e8ab2eb06099daa1d1e5df47778f7787faab45cdf12fe3a8)");
  EXPECT_EQ(
    eval_ok("(program 1.0.0 [ (builtin blake2b_256) (con bytestring #616263) ])"),
    "(con bytestring #bddd813c634239723171ef3fee98579b94964e3bb1cb3e427262c8c068d52319)");
}

TEST(cardano_uplc_builtin_body, blake2b224KnownAnswer)
{
  EXPECT_EQ(
    eval_ok("(program 1.0.0 [ (builtin blake2b_224) (con bytestring #616263) ])"),
    "(con bytestring #9bd237b02a29e43bdd6738afa5b53ff0eee178d6210b618e4511aec8)");
}

TEST(cardano_uplc_builtin_body, sha3256KnownAnswers)
{
  EXPECT_EQ(
    eval_ok("(program 1.0.0 [ (builtin sha3_256) (con bytestring #) ])"),
    "(con bytestring #a7ffc6f8bf1ed76651c14756a061d662f580ff4de43b49fa82d80a4b80f8434a)");
  EXPECT_EQ(
    eval_ok("(program 1.0.0 [ (builtin sha3_256) (con bytestring #616263) ])"),
    "(con bytestring #3a985da74fe225b2045c172d6bd390bd855f086e3e9d525b46bfe24511431532)");
}

TEST(cardano_uplc_builtin_body, keccak256KnownAnswers)
{
  EXPECT_EQ(
    eval_ok("(program 1.0.0 [ (builtin keccak_256) (con bytestring #) ])"),
    "(con bytestring #c5d2460186f7233c927e7db2dcc703c0e500b653ca82273b7bfad8045d85a470)");
  EXPECT_EQ(
    eval_ok("(program 1.0.0 [ (builtin keccak_256) (con bytestring #616263) ])"),
    "(con bytestring #4e03657aea45a94fc7d47ba826c8d667c0d1e6e33a64a036ec44f58fa12d6c45)");
}

TEST(cardano_uplc_builtin_body, ripemd160KnownAnswers)
{
  EXPECT_EQ(
    eval_ok("(program 1.0.0 [ (builtin ripemd_160) (con bytestring #) ])"),
    "(con bytestring #9c1185a5c5e9fc54612808977ee8f548b2258d31)");
  EXPECT_EQ(
    eval_ok("(program 1.0.0 [ (builtin ripemd_160) (con bytestring #616263) ])"),
    "(con bytestring #8eb208f7e05d987a9b044a8e98c6b087f15a0bfc)");
}

TEST(cardano_uplc_builtin_body, verifyEd25519SignatureValidIsTrue)
{
  EXPECT_EQ(
    eval_ok(
      "(program 1.0.0 [ [ [ (builtin verifyEd25519Signature) "
      "(con bytestring #3d4017c3e843895a92b70aa74d1b7ebc9c982ccf2ec4968cc0cd55f12af4660c) ] "
      "(con bytestring #72) ] "
      "(con bytestring #92a009a9f0d4cab8720e820b5f642540a2b27b5416503f8fb3762223ebdb69da085ac1e43e15996e458f3613d0f11d8c387b2eaeb4302aeeb00d291612bb0c00) ])"),
    "(con bool True)");
}

TEST(cardano_uplc_builtin_body, verifyEd25519SignatureTamperedIsFalse)
{
  EXPECT_EQ(
    eval_ok(
      "(program 1.0.0 [ [ [ (builtin verifyEd25519Signature) "
      "(con bytestring #3d4017c3e843895a92b70aa74d1b7ebc9c982ccf2ec4968cc0cd55f12af4660c) ] "
      "(con bytestring #72) ] "
      "(con bytestring #92a009a9f0d4cab8720e820b5f642540a2b27b5416503f8fb3762223ebdb69da085ac1e43e15996e458f3613d0f11d8c387b2eaeb4302aeeb00d291612bb0c01) ])"),
    "(con bool False)");
}

TEST(cardano_uplc_builtin_body, verifyEd25519SignatureWrongKeyLengthIsAScriptError)
{
  cardano_uplc_eval_status_t status = CARDANO_UPLC_EVAL_SUCCESS;
  (void)evaluate_to_render(
    "(program 1.0.0 [ [ [ (builtin verifyEd25519Signature) "
    "(con bytestring #3d4017) ] "
    "(con bytestring #72) ] "
    "(con bytestring #92a009a9f0d4cab8720e820b5f642540a2b27b5416503f8fb3762223ebdb69da085ac1e43e15996e458f3613d0f11d8c387b2eaeb4302aeeb00d291612bb0c00) ])",
    &status);
  EXPECT_EQ(status, CARDANO_UPLC_EVAL_ERROR_TERM);
}

TEST(cardano_uplc_builtin_body, verifyEd25519SignatureWrongSignatureLengthIsAScriptError)
{
  cardano_uplc_eval_status_t status = CARDANO_UPLC_EVAL_SUCCESS;
  (void)evaluate_to_render(
    "(program 1.0.0 [ [ [ (builtin verifyEd25519Signature) "
    "(con bytestring #3d4017c3e843895a92b70aa74d1b7ebc9c982ccf2ec4968cc0cd55f12af4660c) ] "
    "(con bytestring #72) ] "
    "(con bytestring #92a00900) ])",
    &status);
  EXPECT_EQ(status, CARDANO_UPLC_EVAL_ERROR_TERM);
}

TEST(cardano_uplc_builtin_body, verifyEcdsaSecp256k1SignatureValidIsTrue)
{
  EXPECT_EQ(
    eval_ok(
      "(program 1.0.0 [ [ [ (builtin verifyEcdsaSecp256k1Signature) "
      "(con bytestring #0284bf7562262bbd6940085748f3be6afa52ae317155181ece31b66351ccffa4b0) ] "
      "(con bytestring #a0a1a2a3a4a5a6a7a8a9aaabacadaeafb0b1b2b3b4b5b6b7b8b9babbbcbdbebf) ] "
      "(con bytestring #b8ce6c0e1cf885cecd1a17c28c67eaa8ec94d7c7fe89be6cf08db7db759d14a9"
      "7d07482d174a2aeb9ce750dfd61a9acb3d58d75cf78c0c22e709c2b353bed95f) ])"),
    "(con bool True)");
}

TEST(cardano_uplc_builtin_body, verifyEcdsaSecp256k1SignatureTamperedIsFalse)
{
  EXPECT_EQ(
    eval_ok(
      "(program 1.0.0 [ [ [ (builtin verifyEcdsaSecp256k1Signature) "
      "(con bytestring #0284bf7562262bbd6940085748f3be6afa52ae317155181ece31b66351ccffa4b0) ] "
      "(con bytestring #a1a1a2a3a4a5a6a7a8a9aaabacadaeafb0b1b2b3b4b5b6b7b8b9babbbcbdbebf) ] "
      "(con bytestring #b8ce6c0e1cf885cecd1a17c28c67eaa8ec94d7c7fe89be6cf08db7db759d14a9"
      "7d07482d174a2aeb9ce750dfd61a9acb3d58d75cf78c0c22e709c2b353bed95f) ])"),
    "(con bool False)");
}

TEST(cardano_uplc_builtin_body, verifyEcdsaSecp256k1SignatureWrongKeyLengthIsAScriptError)
{
  cardano_uplc_eval_status_t status = CARDANO_UPLC_EVAL_SUCCESS;
  (void)evaluate_to_render(
    "(program 1.0.0 [ [ [ (builtin verifyEcdsaSecp256k1Signature) "
    "(con bytestring #0284bf) ] "
    "(con bytestring #a0a1a2a3a4a5a6a7a8a9aaabacadaeafb0b1b2b3b4b5b6b7b8b9babbbcbdbebf) ] "
    "(con bytestring #b8ce6c0e1cf885cecd1a17c28c67eaa8ec94d7c7fe89be6cf08db7db759d14a9"
    "7d07482d174a2aeb9ce750dfd61a9acb3d58d75cf78c0c22e709c2b353bed95f) ])",
    &status);
  EXPECT_EQ(status, CARDANO_UPLC_EVAL_ERROR_TERM);
}

TEST(cardano_uplc_builtin_body, verifySchnorrSecp256k1SignatureValidIsTrue)
{
  EXPECT_EQ(
    eval_ok(
      "(program 1.0.0 [ [ [ (builtin verifySchnorrSecp256k1Signature) "
      "(con bytestring #f9308a019258c31049344f85f89d5229b531c845836f99b08601f113bce036f9) ] "
      "(con bytestring #0000000000000000000000000000000000000000000000000000000000000000) ] "
      "(con bytestring #e907831f80848d1069a5371b402410364bdf1c5f8307b0084c55f1ce2dca8215"
      "25f66a4a85ea8b71e482a74f382d2ce5ebeee8fdb2172f477df4900d310536c0) ])"),
    "(con bool True)");
}

TEST(cardano_uplc_builtin_body, verifySchnorrSecp256k1SignatureTamperedIsFalse)
{
  EXPECT_EQ(
    eval_ok(
      "(program 1.0.0 [ [ [ (builtin verifySchnorrSecp256k1Signature) "
      "(con bytestring #f9308a019258c31049344f85f89d5229b531c845836f99b08601f113bce036f9) ] "
      "(con bytestring #0000000000000000000000000000000000000000000000000000000000000000) ] "
      "(con bytestring #e807831f80848d1069a5371b402410364bdf1c5f8307b0084c55f1ce2dca8215"
      "25f66a4a85ea8b71e482a74f382d2ce5ebeee8fdb2172f477df4900d310536c0) ])"),
    "(con bool False)");
}

TEST(cardano_uplc_builtin_body, verifySchnorrSecp256k1SignatureWrongSignatureLengthIsAScriptError)
{
  cardano_uplc_eval_status_t status = CARDANO_UPLC_EVAL_SUCCESS;
  (void)evaluate_to_render(
    "(program 1.0.0 [ [ [ (builtin verifySchnorrSecp256k1Signature) "
    "(con bytestring #f9308a019258c31049344f85f89d5229b531c845836f99b08601f113bce036f9) ] "
    "(con bytestring #0000000000000000000000000000000000000000000000000000000000000000) ] "
    "(con bytestring #e907831f) ])",
    &status);
  EXPECT_EQ(status, CARDANO_UPLC_EVAL_ERROR_TERM);
}

/* ARGUMENT BOUNDS **********************************************************/

static std::string
signed_power_of_two(uint32_t bits, bool negative, int64_t delta)
{
  cardano_bigint_t* one    = nullptr;
  cardano_bigint_t* power  = nullptr;
  cardano_bigint_t* offset = nullptr;
  cardano_bigint_t* sum    = nullptr;

  EXPECT_EQ(cardano_bigint_from_int(1, &one), CARDANO_SUCCESS);
  EXPECT_EQ(cardano_bigint_from_int(0, &power), CARDANO_SUCCESS);
  EXPECT_EQ(cardano_bigint_from_int(delta, &offset), CARDANO_SUCCESS);
  EXPECT_EQ(cardano_bigint_from_int(0, &sum), CARDANO_SUCCESS);

  cardano_bigint_shift_left(one, bits, power);

  if (negative)
  {
    cardano_bigint_subtract(offset, power, sum);
  }
  else
  {
    cardano_bigint_add(power, offset, sum);
  }

  const size_t size = cardano_bigint_get_string_size(sum, 10);
  std::string  text(size, '\0');

  EXPECT_EQ(cardano_bigint_to_string(sum, &text[0], size, 10), CARDANO_SUCCESS);
  text.resize(std::strlen(text.c_str()));

  cardano_bigint_unref(&one);
  cardano_bigint_unref(&power);
  cardano_bigint_unref(&offset);
  cardano_bigint_unref(&sum);

  return text;
}

static std::string
filled_bytes(size_t size)
{
  return "(con bytestring #" + std::string(size * 2U, 'a') + ")";
}

static std::string
integer_con(const std::string& digits)
{
  return "(con integer " + digits + ")";
}

static std::string
program_of(const char* builtin, const std::string& a)
{
  return "(program 1.0.0 [ (builtin " + std::string(builtin) + ") " + a + " ])";
}

static std::string
program_of(const char* builtin, const std::string& a, const std::string& b)
{
  return "(program 1.0.0 [ [ (builtin " + std::string(builtin) + ") " + a + " ] " + b + " ])";
}

static std::string
program_of(const char* builtin, const std::string& a, const std::string& b, const std::string& c)
{
  return "(program 1.0.0 [ [ [ (builtin " + std::string(builtin) + ") " + a + " ] " + b + " ] " + c + " ])";
}

static cardano_uplc_eval_status_t
status_under(const std::string& source, cardano_uplc_builtin_semantics_t semantics)
{
  cardano_uplc_arena_t*         arena   = new_arena();
  const cardano_uplc_program_t* program = nullptr;
  size_t                        offset  = 0U;

  EXPECT_EQ(cardano_uplc_parse_program(arena, source.c_str(), source.size(), &program, &offset), CARDANO_SUCCESS)
    << "failed to parse at offset " << offset;

  cardano_uplc_cost_model_t model;
  model.machine  = cardano_uplc_machine_costs_default(CARDANO_UPLC_COST_MODEL_VERSION_V3);
  model.builtins = cardano_uplc_builtin_costs_v3();

  const cardano_uplc_budget_t initial = { 100000000000LL, 100000000000LL };
  cardano_uplc_eval_result_t  result  = {};

  EXPECT_EQ(
    cardano_uplc_int_evaluate_with_costs(arena, program, &model, semantics, 12U, initial, &result),
    CARDANO_SUCCESS);

  const cardano_uplc_eval_status_t status = result.status;

  cardano_uplc_arena_free(&arena);

  return status;
}

static const uint32_t INTEGER_ARG_BITS      = 262143U;
static const size_t   BYTE_STRING_ARG_MAX   = 65536U;
static const size_t   WRITE_BITS_INPUT_MAX  = 4096U;
static const uint32_t BLS_SCALAR_BOUND_BITS = 4095U;
static const uint32_t EXP_MOD_BOUND_BITS    = 8191U;

static const char* const G1_GENERATOR =
  "0x97f1d3a73197d7942695638c4fa9ac0fc3688c4f9774b905a14e3a3f171bac586c55e83ff97a1aeffb3af00adb22c6bb";
static const char* const G2_GENERATOR =
  "0x93e02b6052719f607dacd3a088274f65596bd0d09920b61ab5da61bbdc7f5049334cf11213945d57e5ac7d055d042b7e"
  "024aa2b2f08f0a91260805272dc51051c6e47ad4fa403b02b4510b647ae3d1770bac0326a805bbefd48056c8c121bdb8";

static const cardano_uplc_value_t*
signed_power_of_two_value(cardano_uplc_arena_t* arena, uint32_t bits, bool negative, int64_t delta)
{
  cardano_bigint_t*        one      = nullptr;
  cardano_bigint_t*        power    = nullptr;
  cardano_bigint_t*        offset   = nullptr;
  cardano_bigint_t*        sum      = nullptr;
  cardano_uplc_constant_t* constant = nullptr;
  cardano_uplc_value_t*    value    = nullptr;

  EXPECT_EQ(cardano_bigint_from_int(1, &one), CARDANO_SUCCESS);
  EXPECT_EQ(cardano_bigint_from_int(0, &power), CARDANO_SUCCESS);
  EXPECT_EQ(cardano_bigint_from_int(delta, &offset), CARDANO_SUCCESS);
  EXPECT_EQ(cardano_bigint_from_int(0, &sum), CARDANO_SUCCESS);

  cardano_bigint_shift_left(one, bits, power);

  if (negative)
  {
    cardano_bigint_subtract(offset, power, sum);
  }
  else
  {
    cardano_bigint_add(power, offset, sum);
  }

  EXPECT_EQ(cardano_uplc_constant_new_integer(arena, sum, &constant), CARDANO_SUCCESS);
  EXPECT_EQ(cardano_uplc_value_new_constant(arena, constant, &value), CARDANO_SUCCESS);

  cardano_bigint_unref(&one);
  cardano_bigint_unref(&power);
  cardano_bigint_unref(&offset);
  cardano_bigint_unref(&sum);

  return value;
}

static const cardano_uplc_budget_t kUnlimitedBudget = { INT64_MAX, INT64_MAX };

static cardano_uplc_int_builtin_outcome_t
run_under(
  cardano_uplc_arena_t*            arena,
  cardano_uplc_builtin_semantics_t semantics,
  cardano_uplc_builtin_t           func,
  const cardano_uplc_value_t*      first,
  const cardano_uplc_value_t*      second)
{
  cardano_uplc_machine_costs_t    machine = cardano_uplc_machine_costs_default(CARDANO_UPLC_COST_MODEL_VERSION_V3);
  cardano_uplc_builtin_costs_t    costs   = cardano_uplc_builtin_costs_v3();
  cardano_uplc_step_accumulator_t acc;
  const cardano_uplc_value_t*     out     = nullptr;
  cardano_error_t                 host    = CARDANO_ERROR_GENERIC;
  const cardano_uplc_value_t*     args[2] = { first, second };

  EXPECT_EQ(cardano_uplc_step_accumulator_init(&acc, &machine), CARDANO_SUCCESS);

  const cardano_uplc_int_builtin_outcome_t outcome =
    cardano_uplc_int_builtin_run(arena, &acc, kUnlimitedBudget, &costs, semantics, func, args, 2U, &out, &host);

  EXPECT_EQ(host, CARDANO_SUCCESS);

  return outcome;
}

TEST(cardano_uplc_builtin_bounds, integerArgumentsAreBoundedUnderVariantsDAndE)
{
  cardano_uplc_arena_t*       arena   = new_arena();
  const cardano_uplc_value_t* max_int = signed_power_of_two_value(arena, INTEGER_ARG_BITS, false, -1);
  const cardano_uplc_value_t* above   = signed_power_of_two_value(arena, INTEGER_ARG_BITS, false, 0);
  const cardano_uplc_value_t* min_int = signed_power_of_two_value(arena, INTEGER_ARG_BITS, true, 0);
  const cardano_uplc_value_t* below   = signed_power_of_two_value(arena, INTEGER_ARG_BITS, true, -1);
  const cardano_uplc_value_t* far     = signed_power_of_two_value(arena, INTEGER_ARG_BITS + 1U, false, 0);
  const cardano_uplc_value_t* zero    = int_value(arena, 0);

  EXPECT_EQ(run_under(arena, CARDANO_UPLC_SEMANTICS_D, CARDANO_UPLC_BUILTIN_ADD_INTEGER, max_int, zero), CARDANO_UPLC_BUILTIN_OUTCOME_OK);
  EXPECT_EQ(run_under(arena, CARDANO_UPLC_SEMANTICS_E, CARDANO_UPLC_BUILTIN_ADD_INTEGER, min_int, zero), CARDANO_UPLC_BUILTIN_OUTCOME_OK);
  EXPECT_EQ(run_under(arena, CARDANO_UPLC_SEMANTICS_D, CARDANO_UPLC_BUILTIN_ADD_INTEGER, above, zero), CARDANO_UPLC_BUILTIN_OUTCOME_SCRIPT_ERROR);
  EXPECT_EQ(run_under(arena, CARDANO_UPLC_SEMANTICS_E, CARDANO_UPLC_BUILTIN_SUBTRACT_INTEGER, zero, below), CARDANO_UPLC_BUILTIN_OUTCOME_SCRIPT_ERROR);
  EXPECT_EQ(run_under(arena, CARDANO_UPLC_SEMANTICS_D, CARDANO_UPLC_BUILTIN_LESS_THAN_INTEGER, zero, far), CARDANO_UPLC_BUILTIN_OUTCOME_SCRIPT_ERROR);

  EXPECT_EQ(run_under(arena, CARDANO_UPLC_SEMANTICS_C, CARDANO_UPLC_BUILTIN_ADD_INTEGER, above, zero), CARDANO_UPLC_BUILTIN_OUTCOME_OK);
  EXPECT_EQ(run_under(arena, CARDANO_UPLC_SEMANTICS_F, CARDANO_UPLC_BUILTIN_SUBTRACT_INTEGER, zero, below), CARDANO_UPLC_BUILTIN_OUTCOME_OK);
  EXPECT_EQ(run_under(arena, CARDANO_UPLC_SEMANTICS_G, CARDANO_UPLC_BUILTIN_LESS_THAN_INTEGER, zero, far), CARDANO_UPLC_BUILTIN_OUTCOME_OK);
  EXPECT_EQ(run_under(arena, CARDANO_UPLC_SEMANTICS_D, CARDANO_UPLC_BUILTIN_EQUALS_INTEGER, above, zero), CARDANO_UPLC_BUILTIN_OUTCOME_OK);

  cardano_uplc_arena_free(&arena);
}

TEST(cardano_uplc_builtin_bounds, consByteStringBoundsItsByteUnderVariantD)
{
  cardano_uplc_arena_t*       arena   = new_arena();
  const cardano_uplc_value_t* max_int = signed_power_of_two_value(arena, INTEGER_ARG_BITS, false, -1);
  const cardano_uplc_value_t* above   = signed_power_of_two_value(arena, INTEGER_ARG_BITS, false, 0);
  const cardano_uplc_value_t* tail    = bytes_value(arena, std::string("\x01", 1));

  EXPECT_EQ(run_under(arena, CARDANO_UPLC_SEMANTICS_D, CARDANO_UPLC_BUILTIN_CONS_BYTE_STRING, max_int, tail), CARDANO_UPLC_BUILTIN_OUTCOME_OK);
  EXPECT_EQ(run_under(arena, CARDANO_UPLC_SEMANTICS_D, CARDANO_UPLC_BUILTIN_CONS_BYTE_STRING, above, tail), CARDANO_UPLC_BUILTIN_OUTCOME_SCRIPT_ERROR);
  EXPECT_EQ(run_under(arena, CARDANO_UPLC_SEMANTICS_F, CARDANO_UPLC_BUILTIN_CONS_BYTE_STRING, above, tail), CARDANO_UPLC_BUILTIN_OUTCOME_OK);

  cardano_uplc_arena_free(&arena);
}

TEST(cardano_uplc_builtin_bounds, aMistypedBoundedArgumentIsLeftToTheBody)
{
  EXPECT_EQ(status_under(program_of("addInteger", "(con bytestring #01)", integer_con("1")), CARDANO_UPLC_SEMANTICS_D), CARDANO_UPLC_EVAL_ERROR_TERM);
  EXPECT_EQ(status_under(program_of("sha2_256", integer_con("1")), CARDANO_UPLC_SEMANTICS_G), CARDANO_UPLC_EVAL_ERROR_TERM);
}

TEST(cardano_uplc_builtin_bounds, byteStringArgumentsAreBoundedUnderVariantsDToG)
{
  const std::string at_limit = filled_bytes(BYTE_STRING_ARG_MAX);
  const std::string above    = filled_bytes(BYTE_STRING_ARG_MAX + 1U);
  const std::string small    = "(con bytestring #01)";

  EXPECT_EQ(status_under(program_of("sha2_256", at_limit), CARDANO_UPLC_SEMANTICS_G), CARDANO_UPLC_EVAL_SUCCESS);
  EXPECT_EQ(status_under(program_of("sha2_256", above), CARDANO_UPLC_SEMANTICS_D), CARDANO_UPLC_EVAL_ERROR_TERM);
  EXPECT_EQ(status_under(program_of("sha2_256", above), CARDANO_UPLC_SEMANTICS_G), CARDANO_UPLC_EVAL_ERROR_TERM);
  EXPECT_EQ(status_under(program_of("appendByteString", small, above), CARDANO_UPLC_SEMANTICS_F), CARDANO_UPLC_EVAL_ERROR_TERM);
  EXPECT_EQ(status_under(program_of("andByteString", "(con bool False)", small, above), CARDANO_UPLC_SEMANTICS_E), CARDANO_UPLC_EVAL_ERROR_TERM);

  EXPECT_EQ(status_under(program_of("sha2_256", above), CARDANO_UPLC_SEMANTICS_C), CARDANO_UPLC_EVAL_SUCCESS);
  EXPECT_EQ(status_under(program_of("appendByteString", small, above), CARDANO_UPLC_SEMANTICS_B), CARDANO_UPLC_EVAL_SUCCESS);
  EXPECT_EQ(status_under(program_of("lengthOfByteString", above), CARDANO_UPLC_SEMANTICS_G), CARDANO_UPLC_EVAL_SUCCESS);
}

TEST(cardano_uplc_builtin_bounds, aBoundedArgumentFailsBeforeAnyCostIsSpent)
{
  cardano_uplc_arena_t*           arena   = new_arena();
  cardano_uplc_machine_costs_t    machine = cardano_uplc_machine_costs_default(CARDANO_UPLC_COST_MODEL_VERSION_V3);
  cardano_uplc_builtin_costs_t    costs   = cardano_uplc_builtin_costs_v3();
  cardano_uplc_step_accumulator_t acc;
  const cardano_uplc_value_t*     out  = nullptr;
  cardano_error_t                 host = CARDANO_ERROR_GENERIC;

  ASSERT_EQ(cardano_uplc_step_accumulator_init(&acc, &machine), CARDANO_SUCCESS);

  const cardano_uplc_value_t* args[1] = { bytes_value(arena, std::string(BYTE_STRING_ARG_MAX + 1U, 'a')) };

  EXPECT_EQ(
    cardano_uplc_int_builtin_run(arena, &acc, kUnlimitedBudget, &costs, CARDANO_UPLC_SEMANTICS_G, CARDANO_UPLC_BUILTIN_SHA2_256, args, 1U, &out, &host),
    CARDANO_UPLC_BUILTIN_OUTCOME_SCRIPT_ERROR);
  EXPECT_EQ(host, CARDANO_SUCCESS);
  EXPECT_EQ(out, nullptr);
  EXPECT_EQ(cardano_uplc_step_accumulator_spent(&acc).cpu, 0);
  EXPECT_EQ(cardano_uplc_step_accumulator_spent(&acc).mem, 0);

  EXPECT_EQ(
    cardano_uplc_int_builtin_run(arena, &acc, kUnlimitedBudget, &costs, CARDANO_UPLC_SEMANTICS_G, static_cast<cardano_uplc_builtin_t>(CARDANO_UPLC_BUILTIN_COUNT), args, 1U, &out, &host),
    CARDANO_UPLC_BUILTIN_OUTCOME_UNSUPPORTED);

  cardano_uplc_arena_free(&arena);
}

TEST(cardano_uplc_builtin_bounds, writeBitsBoundsItsInputUnderVariantsDToG)
{
  const std::string indices = "(con (list integer) [0])";
  const std::string bit     = "(con bool True)";

  EXPECT_EQ(status_under(program_of("writeBits", filled_bytes(WRITE_BITS_INPUT_MAX), indices, bit), CARDANO_UPLC_SEMANTICS_G), CARDANO_UPLC_EVAL_SUCCESS);
  EXPECT_EQ(status_under(program_of("writeBits", filled_bytes(WRITE_BITS_INPUT_MAX + 1U), indices, bit), CARDANO_UPLC_SEMANTICS_D), CARDANO_UPLC_EVAL_ERROR_TERM);
  EXPECT_EQ(status_under(program_of("writeBits", filled_bytes(WRITE_BITS_INPUT_MAX + 1U), indices, bit), CARDANO_UPLC_SEMANTICS_C), CARDANO_UPLC_EVAL_SUCCESS);
}

TEST(cardano_uplc_builtin_bounds, shiftAndRotateBoundTheirCountUnderVariantsDToG)
{
  const std::string bytes    = "(con bytestring #0102)";
  const char* const names[2] = { "shiftByteString", "rotateByteString" };

  for (const char* name: names)
  {
    EXPECT_EQ(status_under(program_of(name, bytes, integer_con("9223372036854775807")), CARDANO_UPLC_SEMANTICS_G), CARDANO_UPLC_EVAL_SUCCESS) << name;
    EXPECT_EQ(status_under(program_of(name, bytes, integer_con("-9223372036854775808")), CARDANO_UPLC_SEMANTICS_F), CARDANO_UPLC_EVAL_SUCCESS) << name;
    EXPECT_EQ(status_under(program_of(name, bytes, integer_con("9223372036854775808")), CARDANO_UPLC_SEMANTICS_G), CARDANO_UPLC_EVAL_ERROR_TERM) << name;
    EXPECT_EQ(status_under(program_of(name, bytes, integer_con("-9223372036854775809")), CARDANO_UPLC_SEMANTICS_D), CARDANO_UPLC_EVAL_ERROR_TERM) << name;
    EXPECT_EQ(status_under(program_of(name, bytes, integer_con("9223372036854775808")), CARDANO_UPLC_SEMANTICS_C), CARDANO_UPLC_EVAL_SUCCESS) << name;
  }
}

TEST(cardano_uplc_builtin_bounds, sliceByteStringRequiresSigned64BitCountsInEveryVariant)
{
  const std::string bytes = "(con bytestring #010203)";

  EXPECT_EQ(
    eval_ok(program_of("sliceByteString", integer_con("9223372036854775807"), integer_con("1"), bytes).c_str()),
    "(con bytestring #)");
  EXPECT_EQ(
    eval_ok(program_of("sliceByteString", integer_con("1"), integer_con("9223372036854775807"), bytes).c_str()),
    "(con bytestring #0203)");
  EXPECT_EQ(
    eval_ok(program_of("sliceByteString", integer_con("-9223372036854775808"), integer_con("1"), bytes).c_str()),
    "(con bytestring #01)");

  EXPECT_EQ(status_under(program_of("sliceByteString", integer_con("9223372036854775808"), integer_con("1"), bytes), CARDANO_UPLC_SEMANTICS_A), CARDANO_UPLC_EVAL_ERROR_TERM);
  EXPECT_EQ(status_under(program_of("sliceByteString", integer_con("0"), integer_con("-9223372036854775809"), bytes), CARDANO_UPLC_SEMANTICS_C), CARDANO_UPLC_EVAL_ERROR_TERM);
  EXPECT_EQ(status_under(program_of("sliceByteString", integer_con("9223372036854775808"), integer_con("1"), bytes), CARDANO_UPLC_SEMANTICS_G), CARDANO_UPLC_EVAL_ERROR_TERM);
}

TEST(cardano_uplc_builtin_bounds, constrDataBoundsItsTagUnderVariantsDToG)
{
  const std::string fields = "(con (list data) [])";

  EXPECT_EQ(status_under(program_of("constrData", integer_con("18446744073709551615"), fields), CARDANO_UPLC_SEMANTICS_G), CARDANO_UPLC_EVAL_SUCCESS);
  EXPECT_EQ(status_under(program_of("constrData", integer_con("18446744073709551616"), fields), CARDANO_UPLC_SEMANTICS_G), CARDANO_UPLC_EVAL_ERROR_TERM);
  EXPECT_EQ(status_under(program_of("constrData", integer_con("-1"), fields), CARDANO_UPLC_SEMANTICS_D), CARDANO_UPLC_EVAL_ERROR_TERM);
  EXPECT_EQ(status_under(program_of("constrData", integer_con("18446744073709551616"), fields), CARDANO_UPLC_SEMANTICS_B), CARDANO_UPLC_EVAL_SUCCESS);
}

TEST(cardano_uplc_builtin_bounds, scalarMulBoundsItsScalarUnderVariantsDToG)
{
  const std::string max_scalar = integer_con(signed_power_of_two(BLS_SCALAR_BOUND_BITS, false, -1));
  const std::string min_scalar = integer_con(signed_power_of_two(BLS_SCALAR_BOUND_BITS, true, 0));
  const std::string above      = integer_con(signed_power_of_two(BLS_SCALAR_BOUND_BITS, false, 0));
  const std::string below      = integer_con(signed_power_of_two(BLS_SCALAR_BOUND_BITS, true, -1));
  const std::string g1         = "(con bls12_381_G1_element " + std::string(G1_GENERATOR) + ")";
  const std::string g2         = "(con bls12_381_G2_element " + std::string(G2_GENERATOR) + ")";

  EXPECT_EQ(status_under(program_of("bls12_381_G1_scalarMul", max_scalar, g1), CARDANO_UPLC_SEMANTICS_G), CARDANO_UPLC_EVAL_SUCCESS);
  EXPECT_EQ(status_under(program_of("bls12_381_G1_scalarMul", min_scalar, g1), CARDANO_UPLC_SEMANTICS_E), CARDANO_UPLC_EVAL_SUCCESS);
  EXPECT_EQ(status_under(program_of("bls12_381_G1_scalarMul", above, g1), CARDANO_UPLC_SEMANTICS_G), CARDANO_UPLC_EVAL_ERROR_TERM);
  EXPECT_EQ(status_under(program_of("bls12_381_G1_scalarMul", below, g1), CARDANO_UPLC_SEMANTICS_D), CARDANO_UPLC_EVAL_ERROR_TERM);
  EXPECT_EQ(status_under(program_of("bls12_381_G1_scalarMul", above, g1), CARDANO_UPLC_SEMANTICS_C), CARDANO_UPLC_EVAL_SUCCESS);

  EXPECT_EQ(status_under(program_of("bls12_381_G2_scalarMul", max_scalar, g2), CARDANO_UPLC_SEMANTICS_G), CARDANO_UPLC_EVAL_SUCCESS);
  EXPECT_EQ(status_under(program_of("bls12_381_G2_scalarMul", min_scalar, g2), CARDANO_UPLC_SEMANTICS_F), CARDANO_UPLC_EVAL_SUCCESS);
  EXPECT_EQ(status_under(program_of("bls12_381_G2_scalarMul", above, g2), CARDANO_UPLC_SEMANTICS_E), CARDANO_UPLC_EVAL_ERROR_TERM);
  EXPECT_EQ(status_under(program_of("bls12_381_G2_scalarMul", below, g2), CARDANO_UPLC_SEMANTICS_G), CARDANO_UPLC_EVAL_ERROR_TERM);
  EXPECT_EQ(status_under(program_of("bls12_381_G2_scalarMul", above, g2), CARDANO_UPLC_SEMANTICS_C), CARDANO_UPLC_EVAL_SUCCESS);
}

TEST(cardano_uplc_builtin_bounds, multiScalarMulBoundsEveryScalarInEveryVariant)
{
  const std::string max_scalar = signed_power_of_two(BLS_SCALAR_BOUND_BITS, false, -1);
  const std::string min_scalar = signed_power_of_two(BLS_SCALAR_BOUND_BITS, true, 0);
  const std::string above      = signed_power_of_two(BLS_SCALAR_BOUND_BITS, false, 0);
  const std::string below      = signed_power_of_two(BLS_SCALAR_BOUND_BITS, true, -1);
  const std::string g1_points  = "(con (list bls12_381_G1_element) [" + std::string(G1_GENERATOR) + "])";
  const std::string g2_points  = "(con (list bls12_381_G2_element) [" + std::string(G2_GENERATOR) + "])";

  const auto scalars = [](const std::string& a, const std::string& b)
  {
    return "(con (list integer) [" + a + ", " + b + "])";
  };

  EXPECT_EQ(status_under(program_of("bls12_381_G1_multiScalarMul", scalars(max_scalar, min_scalar), g1_points), CARDANO_UPLC_SEMANTICS_A), CARDANO_UPLC_EVAL_SUCCESS);
  EXPECT_EQ(status_under(program_of("bls12_381_G1_multiScalarMul", scalars(max_scalar, above), g1_points), CARDANO_UPLC_SEMANTICS_A), CARDANO_UPLC_EVAL_ERROR_TERM);
  EXPECT_EQ(status_under(program_of("bls12_381_G1_multiScalarMul", scalars(below, "1"), g1_points), CARDANO_UPLC_SEMANTICS_G), CARDANO_UPLC_EVAL_ERROR_TERM);

  EXPECT_EQ(status_under(program_of("bls12_381_G2_multiScalarMul", scalars(min_scalar, max_scalar), g2_points), CARDANO_UPLC_SEMANTICS_C), CARDANO_UPLC_EVAL_SUCCESS);
  EXPECT_EQ(status_under(program_of("bls12_381_G2_multiScalarMul", scalars("1", below), g2_points), CARDANO_UPLC_SEMANTICS_B), CARDANO_UPLC_EVAL_ERROR_TERM);
  EXPECT_EQ(status_under(program_of("bls12_381_G2_multiScalarMul", scalars(above, "1"), g2_points), CARDANO_UPLC_SEMANTICS_G), CARDANO_UPLC_EVAL_ERROR_TERM);
}

TEST(cardano_uplc_builtin_bounds, multiScalarMulRejectsANonIntegerScalar)
{
  cardano_uplc_arena_t*    arena       = new_arena();
  cardano_uplc_type_t*     int_type    = nullptr;
  cardano_uplc_type_t*     point_type  = nullptr;
  cardano_uplc_constant_t* scalar_list = nullptr;
  cardano_uplc_constant_t* point_list  = nullptr;
  cardano_uplc_value_t*    scalars     = nullptr;
  cardano_uplc_value_t*    points      = nullptr;

  const cardano_uplc_value_t*    stray   = bytes_value(arena, std::string("\x01", 1));
  const cardano_uplc_constant_t* items[] = { stray->as.constant };

  ASSERT_EQ(cardano_uplc_type_new(arena, CARDANO_UPLC_TYPE_INTEGER, nullptr, nullptr, &int_type), CARDANO_SUCCESS);
  ASSERT_EQ(cardano_uplc_type_new(arena, CARDANO_UPLC_TYPE_BLS_G1, nullptr, nullptr, &point_type), CARDANO_SUCCESS);
  ASSERT_EQ(cardano_uplc_constant_new_list(arena, int_type, items, 1U, &scalar_list), CARDANO_SUCCESS);
  ASSERT_EQ(cardano_uplc_constant_new_list(arena, point_type, nullptr, 0U, &point_list), CARDANO_SUCCESS);
  ASSERT_EQ(cardano_uplc_value_new_constant(arena, scalar_list, &scalars), CARDANO_SUCCESS);
  ASSERT_EQ(cardano_uplc_value_new_constant(arena, point_list, &points), CARDANO_SUCCESS);

  EXPECT_EQ(
    run_under(arena, CARDANO_UPLC_SEMANTICS_G, CARDANO_UPLC_BUILTIN_BLS12_381_G1_MULTI_SCALAR_MUL, scalars, points),
    CARDANO_UPLC_BUILTIN_OUTCOME_SCRIPT_ERROR);

  cardano_uplc_arena_free(&arena);
}

TEST(cardano_uplc_builtin_bounds, expModIntegerBoundsItsOperandsInEveryVariant)
{
  const std::string max_operand = integer_con(signed_power_of_two(EXP_MOD_BOUND_BITS, false, -1));
  const std::string min_operand = integer_con(signed_power_of_two(EXP_MOD_BOUND_BITS, true, 0));
  const std::string above       = integer_con(signed_power_of_two(EXP_MOD_BOUND_BITS, false, 0));
  const std::string below       = integer_con(signed_power_of_two(EXP_MOD_BOUND_BITS, true, -1));
  const std::string one         = integer_con("1");
  const std::string three       = integer_con("3");
  const std::string seven       = integer_con("7");

  EXPECT_EQ(status_under(program_of("expModInteger", three, one, max_operand), CARDANO_UPLC_SEMANTICS_G), CARDANO_UPLC_EVAL_SUCCESS);
  EXPECT_EQ(status_under(program_of("expModInteger", three, one, above), CARDANO_UPLC_SEMANTICS_A), CARDANO_UPLC_EVAL_ERROR_TERM);

  EXPECT_EQ(status_under(program_of("expModInteger", max_operand, one, seven), CARDANO_UPLC_SEMANTICS_C), CARDANO_UPLC_EVAL_SUCCESS);
  EXPECT_EQ(status_under(program_of("expModInteger", min_operand, one, seven), CARDANO_UPLC_SEMANTICS_G), CARDANO_UPLC_EVAL_SUCCESS);
  EXPECT_EQ(status_under(program_of("expModInteger", above, one, seven), CARDANO_UPLC_SEMANTICS_B), CARDANO_UPLC_EVAL_ERROR_TERM);
  EXPECT_EQ(status_under(program_of("expModInteger", below, one, seven), CARDANO_UPLC_SEMANTICS_G), CARDANO_UPLC_EVAL_ERROR_TERM);

  EXPECT_EQ(status_under(program_of("expModInteger", three, max_operand, seven), CARDANO_UPLC_SEMANTICS_E), CARDANO_UPLC_EVAL_SUCCESS);
  EXPECT_EQ(status_under(program_of("expModInteger", three, min_operand, seven), CARDANO_UPLC_SEMANTICS_G), CARDANO_UPLC_EVAL_SUCCESS);
  EXPECT_EQ(status_under(program_of("expModInteger", three, above, seven), CARDANO_UPLC_SEMANTICS_G), CARDANO_UPLC_EVAL_ERROR_TERM);
  EXPECT_EQ(status_under(program_of("expModInteger", three, below, seven), CARDANO_UPLC_SEMANTICS_C), CARDANO_UPLC_EVAL_ERROR_TERM);

  EXPECT_EQ(eval_ok(program_of("expModInteger", above, below, one).c_str()), "(con integer 0)");
}

/* VALUE CANONICAL FORM ******************************************************/

TEST(cardano_uplc_int_value_element_type, buildsThePolicyTokenPairType)
{
  // Arrange
  cardano_uplc_arena_t*      arena = new_arena();
  const cardano_uplc_type_t* type  = nullptr;

  // Act
  const cardano_error_t result = cardano_uplc_int_value_element_type(arena, &type);

  // Assert
  EXPECT_EQ(result, CARDANO_SUCCESS);
  ASSERT_NE(type, nullptr);
  EXPECT_EQ(type->kind, CARDANO_UPLC_TYPE_PAIR);
  ASSERT_NE(type->fst, nullptr);
  EXPECT_EQ(type->fst->kind, CARDANO_UPLC_TYPE_BYTE_STRING);
  ASSERT_NE(type->snd, nullptr);
  EXPECT_EQ(type->snd->kind, CARDANO_UPLC_TYPE_LIST);
  EXPECT_EQ(type->snd->snd, nullptr);
  ASSERT_NE(type->snd->fst, nullptr);
  EXPECT_EQ(type->snd->fst->kind, CARDANO_UPLC_TYPE_PAIR);
  ASSERT_NE(type->snd->fst->fst, nullptr);
  EXPECT_EQ(type->snd->fst->fst->kind, CARDANO_UPLC_TYPE_BYTE_STRING);
  ASSERT_NE(type->snd->fst->snd, nullptr);
  EXPECT_EQ(type->snd->fst->snd->kind, CARDANO_UPLC_TYPE_INTEGER);

  // Cleanup
  cardano_uplc_arena_free(&arena);
}

TEST(cardano_uplc_int_value_element_type, propagatesEveryAllocationFailure)
{
  // Arrange
  bool succeeded = false;
  int  failures  = 0;

  // Act / Assert
  for (int nth = 0; (nth < 16) && !succeeded; ++nth)
  {
    cardano_uplc_arena_t* arena = nullptr;
    ASSERT_EQ(cardano_uplc_arena_new(8U, &arena), CARDANO_SUCCESS);

    const cardano_uplc_type_t* type = nullptr;

    reset_allocators_run_count();
    set_malloc_limit(nth);
    cardano_set_allocators(fail_malloc_at_limit, realloc, free);

    const cardano_error_t result = cardano_uplc_int_value_element_type(arena, &type);

    cardano_set_allocators(malloc, realloc, free);
    reset_limited_malloc();

    if (result == CARDANO_SUCCESS)
    {
      EXPECT_NE(type, nullptr);
      succeeded = true;
    }
    else
    {
      EXPECT_EQ(result, CARDANO_ERROR_MEMORY_ALLOCATION_FAILED) << "allocation " << nth;
      EXPECT_EQ(type, nullptr);
      ++failures;
    }

    cardano_uplc_arena_free(&arena);
  }

  EXPECT_TRUE(succeeded);
  EXPECT_EQ(failures, 5);
}

TEST(cardano_uplc_int_value_entries_are_canonical, rejectsInvalidArguments)
{
  // Arrange
  cardano_uplc_arena_t* arena = new_arena();

  // Act / Assert
  EXPECT_FALSE(cardano_uplc_int_value_entries_are_canonical(nullptr, nullptr, 0U));
  EXPECT_FALSE(cardano_uplc_int_value_entries_are_canonical(arena, nullptr, 1U));
  EXPECT_TRUE(cardano_uplc_int_value_entries_are_canonical(arena, nullptr, 0U));

  cardano_uplc_arena_free(&arena);
}

TEST(cardano_uplc_int_value_entries_are_canonical, rejectsMalformedEntries)
{
  // Arrange
  cardano_uplc_arena_t*    arena   = new_arena();
  cardano_uplc_type_t*     int_ty  = nullptr;
  cardano_uplc_constant_t* integer = nullptr;
  cardano_uplc_constant_t* key     = nullptr;
  cardano_uplc_constant_t* tokens  = nullptr;
  cardano_uplc_constant_t* entry   = nullptr;

  ASSERT_EQ(cardano_uplc_type_new(arena, CARDANO_UPLC_TYPE_INTEGER, nullptr, nullptr, &int_ty), CARDANO_SUCCESS);
  ASSERT_EQ(cardano_uplc_constant_new_integer_small(arena, 1, &integer), CARDANO_SUCCESS);
  ASSERT_EQ(cardano_uplc_int_constant_new_byte_string_copy(arena, nullptr, 0U, &key), CARDANO_SUCCESS);

  const cardano_uplc_constant_t* token_items[1] = { integer };
  ASSERT_EQ(cardano_uplc_constant_new_list(arena, int_ty, token_items, 1U, &tokens), CARDANO_SUCCESS);
  ASSERT_EQ(cardano_uplc_constant_new_pair(arena, key, tokens, &entry), CARDANO_SUCCESS);

  const cardano_uplc_constant_t* not_a_pair[1] = { integer };
  const cardano_uplc_constant_t* bad_token[1]  = { entry };

  // Act / Assert
  EXPECT_FALSE(cardano_uplc_int_value_entries_are_canonical(arena, not_a_pair, 1U));
  EXPECT_FALSE(cardano_uplc_int_value_entries_are_canonical(arena, bad_token, 1U));

  cardano_uplc_arena_free(&arena);
}

/* BATCH 7 BUILTINS *********************************************************/

static const size_t MULTI_INDEX_ARRAY_MAX_INDICES = 1024U;
static const size_t POLICY_FILTER_MAX_IDS         = 256U;

static const char* const THREE_POLICY_VALUE =
  "(con value [(#01, [(#aa, 1), (#bb, 2)]), (#02, [(#aa, -3)]), (#03, [(#cc, 4)])])";

/**
 * \brief Builds a list constant of the given element type holding the same item
 *        count times.
 */
static std::string
repeated_list(const char* element_type, const char* item, size_t count)
{
  std::string items;

  for (size_t i = 0U; i < count; ++i)
  {
    items += (i > 0U) ? ", " : "";
    items += item;
  }

  return "(con (list " + std::string(element_type) + ") [" + items + "])";
}

static std::string
multi_index_program(const std::string& array, const std::string& indices)
{
  return "(program 1.0.0 [ [ (force (builtin multiIndexArray)) " + array + " ] " + indices + " ])";
}

static cardano_uplc_eval_status_t
status_of(const std::string& source)
{
  cardano_uplc_eval_status_t status = CARDANO_UPLC_EVAL_SUCCESS;
  (void)evaluate_to_render(source.c_str(), &status);
  return status;
}

/**
 * \brief Parses a constant into a value living in the given arena.
 */
static const cardano_uplc_value_t*
parsed_constant_value(cardano_uplc_arena_t* arena, const std::string& constant)
{
  const std::string             source  = "(program 1.0.0 " + constant + ")";
  const cardano_uplc_program_t* program = nullptr;
  size_t                        offset  = 0U;
  cardano_uplc_value_t*         value   = nullptr;

  EXPECT_EQ(cardano_uplc_parse_program(arena, source.c_str(), source.size(), &program, &offset), CARDANO_SUCCESS);
  EXPECT_EQ(cardano_uplc_value_new_constant(arena, program->term->as.constant, &value), CARDANO_SUCCESS);

  return value;
}

/**
 * \brief Runs a builtin with every allocation from the nth onwards failing, for
 *        every n until the run succeeds, and checks each failure surfaces as a host
 *        error.
 */
static void
expect_allocation_failures_are_host_errors(cardano_uplc_builtin_t func, const std::string& first, const std::string& second, size_t arg_count)
{
  bool succeeded = false;

  for (int nth = 0; (nth < 64) && !succeeded; ++nth)
  {
    cardano_uplc_arena_t* arena = nullptr;
    ASSERT_EQ(cardano_uplc_arena_new(8U, &arena), CARDANO_SUCCESS);

    cardano_uplc_machine_costs_t    machine = cardano_uplc_machine_costs_default(CARDANO_UPLC_COST_MODEL_VERSION_V3);
    cardano_uplc_builtin_costs_t    costs   = cardano_uplc_builtin_costs_v3();
    cardano_uplc_step_accumulator_t acc;
    const cardano_uplc_value_t*     out     = nullptr;
    cardano_error_t                 host    = CARDANO_SUCCESS;
    const cardano_uplc_value_t*     args[2] = { parsed_constant_value(arena, first), (arg_count > 1U) ? parsed_constant_value(arena, second) : nullptr };

    ASSERT_EQ(cardano_uplc_step_accumulator_init(&acc, &machine), CARDANO_SUCCESS);

    reset_allocators_run_count();
    set_malloc_limit(nth);
    cardano_set_allocators(fail_malloc_at_limit, realloc, free);

    const cardano_uplc_int_builtin_outcome_t outcome =
      cardano_uplc_int_builtin_run(arena, &acc, kUnlimitedBudget, &costs, CARDANO_UPLC_SEMANTICS_G, func, args, arg_count, &out, &host);

    cardano_set_allocators(malloc, realloc, free);
    reset_limited_malloc();

    if (outcome == CARDANO_UPLC_BUILTIN_OUTCOME_OK)
    {
      EXPECT_EQ(host, CARDANO_SUCCESS);
      EXPECT_NE(out, nullptr);
      succeeded = true;
    }
    else
    {
      EXPECT_EQ(outcome, CARDANO_UPLC_BUILTIN_OUTCOME_SCRIPT_ERROR) << "allocation " << nth;
      EXPECT_EQ(host, CARDANO_ERROR_MEMORY_ALLOCATION_FAILED) << "allocation " << nth;
    }

    cardano_uplc_arena_free(&arena);
  }

  EXPECT_TRUE(succeeded);
}

TEST(cardano_uplc_builtin_body, multiIndexArrayReturnsTheElementsInIndexOrder)
{
  EXPECT_EQ(
    eval_ok(multi_index_program("(con (array integer) [10, 20, 30])", "(con (list integer) [2, 0, 2])").c_str()),
    "(con (list integer) [30, 10, 30])");
  EXPECT_EQ(
    eval_ok(multi_index_program("(con (array bytestring) [#00, #ff01])", "(con (list integer) [1])").c_str()),
    "(con (list bytestring) [#ff01])");
  EXPECT_EQ(
    eval_ok(multi_index_program("(con (array integer) [10])", "(con (list integer) [])").c_str()),
    "(con (list integer) [])");
  EXPECT_EQ(
    eval_ok(multi_index_program("(con (array bool) [])", "(con (list integer) [])").c_str()),
    "(con (list bool) [])");
}

TEST(cardano_uplc_builtin_body, multiIndexArrayOutOfBoundsIsAScriptError)
{
  const std::string array = "(con (array integer) [10, 20, 30])";

  EXPECT_EQ(status_of(multi_index_program(array, "(con (list integer) [0, -1])")), CARDANO_UPLC_EVAL_ERROR_TERM);
  EXPECT_EQ(status_of(multi_index_program(array, "(con (list integer) [3])")), CARDANO_UPLC_EVAL_ERROR_TERM);
  EXPECT_EQ(status_of(multi_index_program(array, "(con (list integer) [18446744073709551616])")), CARDANO_UPLC_EVAL_ERROR_TERM);
  EXPECT_EQ(status_of(multi_index_program(array, "(con (list integer) [-18446744073709551616])")), CARDANO_UPLC_EVAL_ERROR_TERM);
  EXPECT_EQ(status_of(multi_index_program("(con (array integer) [])", "(con (list integer) [0])")), CARDANO_UPLC_EVAL_ERROR_TERM);
}

TEST(cardano_uplc_builtin_body, multiIndexArrayAcceptsAtMostTheIndexLimit)
{
  const std::string array = "(con (array integer) [7])";

  EXPECT_EQ(status_of(multi_index_program(array, repeated_list("integer", "0", MULTI_INDEX_ARRAY_MAX_INDICES))), CARDANO_UPLC_EVAL_SUCCESS);
  EXPECT_EQ(status_of(multi_index_program(array, repeated_list("integer", "0", MULTI_INDEX_ARRAY_MAX_INDICES + 1U))), CARDANO_UPLC_EVAL_ERROR_TERM);
}

TEST(cardano_uplc_builtin_body, multiIndexArrayRejectsMistypedArguments)
{
  EXPECT_EQ(status_of(multi_index_program("(con (list integer) [1, 2])", "(con (list integer) [0])")), CARDANO_UPLC_EVAL_ERROR_TERM);
  EXPECT_EQ(status_of(multi_index_program("(con (array integer) [1, 2])", "(con (array integer) [0])")), CARDANO_UPLC_EVAL_ERROR_TERM);
  EXPECT_EQ(status_of(multi_index_program("(con (array integer) [1, 2])", "(con (list bool) [])")), CARDANO_UPLC_EVAL_ERROR_TERM);
  EXPECT_EQ(status_of(multi_index_program("(con (array integer) [1, 2])", "(con integer 0)")), CARDANO_UPLC_EVAL_ERROR_TERM);
}

TEST(cardano_uplc_builtin_body, policiesListsThePolicyIdsInOrder)
{
  EXPECT_EQ(eval_ok(program_of("policies", THREE_POLICY_VALUE).c_str()), "(con (list bytestring) [#01, #02, #03])");
  EXPECT_EQ(eval_ok(program_of("policies", "(con value [])").c_str()), "(con (list bytestring) [])");
  EXPECT_EQ(status_of(program_of("policies", "(con (list bytestring) [#01])")), CARDANO_UPLC_EVAL_ERROR_TERM);
}

TEST(cardano_uplc_builtin_body, assetCountCountsEveryToken)
{
  EXPECT_EQ(eval_ok(program_of("assetCount", THREE_POLICY_VALUE).c_str()), "(con integer 4)");
  EXPECT_EQ(eval_ok(program_of("assetCount", "(con value [])").c_str()), "(con integer 0)");
  EXPECT_EQ(status_of(program_of("assetCount", "(con integer 4)")), CARDANO_UPLC_EVAL_ERROR_TERM);
}

TEST(cardano_uplc_builtin_body, keepPoliciesKeepsOnlyTheListedPolicies)
{
  EXPECT_EQ(
    eval_ok(program_of("keepPolicies", "(con (list bytestring) [#03, #01, #03, #ff])", THREE_POLICY_VALUE).c_str()),
    "(con value [(#01, [(#aa, 1), (#bb, 2)]), (#03, [(#cc, 4)])])");
  EXPECT_EQ(eval_ok(program_of("keepPolicies", "(con (list bytestring) [])", THREE_POLICY_VALUE).c_str()), "(con value [])");
  EXPECT_EQ(eval_ok(program_of("keepPolicies", "(con (list bytestring) [#01])", "(con value [])").c_str()), "(con value [])");
  EXPECT_EQ(
    eval_ok(program_of("keepPolicies", "(con (list bytestring) [#" + std::string(66U, '0') + "])", THREE_POLICY_VALUE).c_str()),
    "(con value [])");
}

TEST(cardano_uplc_builtin_body, dropPoliciesRemovesTheListedPolicies)
{
  EXPECT_EQ(
    eval_ok(program_of("dropPolicies", "(con (list bytestring) [#02, #02, #ff])", THREE_POLICY_VALUE).c_str()),
    "(con value [(#01, [(#aa, 1), (#bb, 2)]), (#03, [(#cc, 4)])])");
  EXPECT_EQ(
    eval_ok(program_of("dropPolicies", "(con (list bytestring) [])", THREE_POLICY_VALUE).c_str()),
    "(con value [(#01, [(#aa, 1), (#bb, 2)]), (#02, [(#aa, -3)]), (#03, [(#cc, 4)])])");
  EXPECT_EQ(eval_ok(program_of("dropPolicies", "(con (list bytestring) [#01, #02, #03])", THREE_POLICY_VALUE).c_str()), "(con value [])");
}

TEST(cardano_uplc_builtin_body, policyFiltersAcceptAtMostThePolicyIdLimit)
{
  const char* const names[2] = { "keepPolicies", "dropPolicies" };

  for (const char* name: names)
  {
    EXPECT_EQ(status_of(program_of(name, repeated_list("bytestring", "#01", POLICY_FILTER_MAX_IDS), THREE_POLICY_VALUE)), CARDANO_UPLC_EVAL_SUCCESS) << name;
    EXPECT_EQ(status_of(program_of(name, repeated_list("bytestring", "#01", POLICY_FILTER_MAX_IDS + 1U), THREE_POLICY_VALUE)), CARDANO_UPLC_EVAL_ERROR_TERM) << name;
    EXPECT_EQ(status_of(program_of(name, repeated_list("bytestring", "#ff", POLICY_FILTER_MAX_IDS + 1U), "(con value [])")), CARDANO_UPLC_EVAL_ERROR_TERM) << name;
  }
}

TEST(cardano_uplc_builtin_body, policyFiltersRejectMistypedArguments)
{
  const char* const names[2] = { "keepPolicies", "dropPolicies" };

  for (const char* name: names)
  {
    EXPECT_EQ(status_of(program_of(name, "(con (list integer) [])", THREE_POLICY_VALUE)), CARDANO_UPLC_EVAL_ERROR_TERM) << name;
    EXPECT_EQ(status_of(program_of(name, "(con (array bytestring) [#01])", THREE_POLICY_VALUE)), CARDANO_UPLC_EVAL_ERROR_TERM) << name;
    EXPECT_EQ(status_of(program_of(name, "(con (list bytestring) [#01])", "(con integer 1)")), CARDANO_UPLC_EVAL_ERROR_TERM) << name;
  }
}

/**
 * \brief Prices a builtin with the default V3 costs over arguments parsed from text.
 */
static cardano_uplc_budget_t
batch7_cost(cardano_uplc_builtin_t func, const std::string& first, const std::string& second)
{
  cardano_uplc_arena_t*              arena   = new_arena();
  const cardano_uplc_builtin_costs_t costs   = cardano_uplc_builtin_costs_v3();
  const cardano_uplc_value_t*        args[2] = { parsed_constant_value(arena, first), second.empty() ? nullptr : parsed_constant_value(arena, second) };
  const cardano_uplc_budget_t        budget  = cardano_uplc_builtin_cost(&costs, func, args, second.empty() ? 1U : 2U, false);

  cardano_uplc_arena_free(&arena);

  return budget;
}

TEST(cardano_uplc_builtin_cost, multiIndexArrayIsQuadraticInTheIndexCount)
{
  const cardano_uplc_budget_t budget = batch7_cost(
    CARDANO_UPLC_BUILTIN_MULTI_INDEX_ARRAY,
    "(con (array bytestring) [#0001020304050607, #08])",
    "(con (list integer) [1, 18446744073709551616])");

  EXPECT_EQ(budget.cpu, 326163 + (12304 * 2) + (2 * 2 * 2));
  EXPECT_EQ(budget.mem, 4 + (3 * 2));
}

TEST(cardano_uplc_builtin_cost, policiesIsLinearInThePolicyCount)
{
  const cardano_uplc_budget_t budget = batch7_cost(CARDANO_UPLC_BUILTIN_POLICIES, THREE_POLICY_VALUE, "");

  EXPECT_EQ(budget.cpu, 930912 + (13220 * 3));
  EXPECT_EQ(budget.mem, 4 + (3 * 3));
}

TEST(cardano_uplc_builtin_cost, assetCountIsConstant)
{
  const cardano_uplc_budget_t budget = batch7_cost(CARDANO_UPLC_BUILTIN_ASSET_COUNT, THREE_POLICY_VALUE, "");

  EXPECT_EQ(budget.cpu, 129043);
  EXPECT_EQ(budget.mem, 10);
}

TEST(cardano_uplc_builtin_cost, policyFiltersMultiplyTheIdCountByTheOuterDepth)
{
  const std::string two_long_ids = "(con (list bytestring) [#" + std::string(64U, 'a') + ", #" + std::string(64U, 'b') + "])";
  const std::string five_policies =
    "(con value [(#01, [(#aa, 1)]), (#02, [(#aa, 1)]), (#03, [(#aa, 1)]), (#04, [(#aa, 1)]), (#05, [(#aa, 1)])])";

  const cardano_uplc_budget_t keep = batch7_cost(CARDANO_UPLC_BUILTIN_KEEP_POLICIES, two_long_ids, THREE_POLICY_VALUE);
  EXPECT_EQ(keep.cpu, 335279 + (57077 * 2 * 2));
  EXPECT_EQ(keep.mem, 32 + (32 * 2 * 2));

  const cardano_uplc_budget_t keep_five = batch7_cost(CARDANO_UPLC_BUILTIN_KEEP_POLICIES, "(con (list bytestring) [#01])", five_policies);
  EXPECT_EQ(keep_five.cpu, 335279 + (57077 * 3));
  EXPECT_EQ(keep_five.mem, 32 + (32 * 3));

  const cardano_uplc_budget_t drop_empty = batch7_cost(CARDANO_UPLC_BUILTIN_DROP_POLICIES, two_long_ids, "(con value [])");
  EXPECT_EQ(drop_empty.cpu, 345402 + (57932 * 2));
  EXPECT_EQ(drop_empty.mem, 32 + (36 * 2));

  const cardano_uplc_budget_t drop_mistyped = batch7_cost(CARDANO_UPLC_BUILTIN_DROP_POLICIES, "(con (list bytestring) [#01])", "(con integer 1)");
  EXPECT_EQ(drop_mistyped.cpu, 345402 + 57932);
  EXPECT_EQ(drop_mistyped.mem, 32 + 36);
}

TEST(cardano_uplc_builtin_cost, batch7BuiltinsPriceMissingArgumentsAsEmpty)
{
  cardano_uplc_arena_t*              arena    = new_arena();
  const cardano_uplc_builtin_costs_t costs    = cardano_uplc_builtin_costs_v3();
  const cardano_uplc_value_t*        args[2]  = { delay_value(arena), int_value(arena, 1) };
  const size_t                       counts[] = { 0U, 1U, 2U };

  for (const size_t count: counts)
  {
    EXPECT_EQ(cardano_uplc_builtin_cost(&costs, CARDANO_UPLC_BUILTIN_MULTI_INDEX_ARRAY, nullptr, count, false).cpu, 326163) << count;
    EXPECT_EQ(cardano_uplc_builtin_cost(&costs, CARDANO_UPLC_BUILTIN_POLICIES, nullptr, count, false).cpu, 930912) << count;
    EXPECT_EQ(cardano_uplc_builtin_cost(&costs, CARDANO_UPLC_BUILTIN_KEEP_POLICIES, nullptr, count, false).cpu, 335279) << count;
    EXPECT_EQ(cardano_uplc_builtin_cost(&costs, CARDANO_UPLC_BUILTIN_POLICIES, args, count, false).cpu, 930912) << count;
    EXPECT_EQ(cardano_uplc_builtin_cost(&costs, CARDANO_UPLC_BUILTIN_DROP_POLICIES, args, count, false).cpu, 345402) << count;
  }

  cardano_uplc_arena_free(&arena);
}

TEST(cardano_uplc_builtin_body, batch7AllocationFailuresAreHostErrors)
{
  expect_allocation_failures_are_host_errors(CARDANO_UPLC_BUILTIN_MULTI_INDEX_ARRAY, "(con (array integer) [10, 20])", "(con (list integer) [1, 0])", 2U);
  expect_allocation_failures_are_host_errors(CARDANO_UPLC_BUILTIN_POLICIES, THREE_POLICY_VALUE, "", 1U);
  expect_allocation_failures_are_host_errors(CARDANO_UPLC_BUILTIN_ASSET_COUNT, THREE_POLICY_VALUE, "", 1U);
  expect_allocation_failures_are_host_errors(CARDANO_UPLC_BUILTIN_KEEP_POLICIES, "(con (list bytestring) [#02])", THREE_POLICY_VALUE, 2U);
  expect_allocation_failures_are_host_errors(CARDANO_UPLC_BUILTIN_DROP_POLICIES, "(con (list bytestring) [#02])", THREE_POLICY_VALUE, 2U);
}
