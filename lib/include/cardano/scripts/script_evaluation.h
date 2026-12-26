/**
 * \file script_evaluation.h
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

#ifndef BIGLUP_LABS_INCLUDE_CARDANO_SCRIPT_EVALUATION_H
#define BIGLUP_LABS_INCLUDE_CARDANO_SCRIPT_EVALUATION_H

#include <cardano/buffer.h>
#include <cardano/error.h>
#include <cardano/export.h>
#include <cardano/plutus_data/plutus_list.h>
#include <cardano/protocol_params/cost_model.h>

#ifdef __cplusplus
extern "C" {
#endif

/** \brief Immutable, reference-counted evaluation result owning all VM allocations. */
typedef struct cardano_script_evaluation_t cardano_script_evaluation_t;

/** \brief Script outcome, distinct from errors returned by the host API. */
typedef enum
{
  CARDANO_SCRIPT_EVALUATION_SUCCESS             = 0, /**< A value was produced. */
  CARDANO_SCRIPT_EVALUATION_ERROR               = 1, /**< The script failed. */
  CARDANO_SCRIPT_EVALUATION_OUT_OF_BUDGET       = 2, /**< CPU or memory budget exhausted. */
  CARDANO_SCRIPT_EVALUATION_UNSUPPORTED_BUILTIN = 3  /**< This VM does not implement a reached builtin. */
} cardano_script_evaluation_status_t;

/**
 * \brief Evaluates a standalone, single-CBOR-wrapped Plutus program.
 *
 * Uses the same ledger decoder, cost-model selection and CEK evaluator as native
 * transaction evaluation. Language, program-version and builtin availability
 * are checked against protocol_major. No transaction context is synthesized:
 * callers supply data arguments in application order (for example datum,
 * redeemer, context). A successful value is not necessarily ledger validation
 * success; transaction validation imposes additional rules.
 *
 * All inputs are borrowed for this synchronous call. The immutable result owns
 * its VM arena and snapshots of the parameters. Later input mutations cannot
 * change the result. The arena's internal allocation ceiling applies independently of execution memory units; those
 * units are a ledger cost measure, not a process-memory limit.
 *
 * \param[in] script_bytes Exactly one CBOR bytestring containing flat program bytes.
 * \param[in] script_size Byte count; raw flat and double-wrapped forms are rejected.
 * \param[in] language Plutus V1 through V4.
 * \param[in] protocol_major Ledger major protocol version.
 * \param[in] cost_model Required model for this language; no implicit default is used.
 * \param[in] parameters Optional data arguments applied left to right; NULL means none.
 * \param[in] cpu_budget Nonnegative maximum CPU steps.
 * \param[in] memory_budget Nonnegative maximum execution memory units.
 * \param[out] evaluation Owned result on success, NULL on every host error.
 * \return CARDANO_SUCCESS for every script outcome, including failure and exhaustion.
 * Host errors include pointer/argument errors, invalid script encoding, cost-model
 * mismatch, allocation failure or the arena ceiling being exceeded.
 */
CARDANO_EXPORT cardano_error_t cardano_script_evaluate(
  const byte_t*                     script_bytes,
  size_t                            script_size,
  cardano_plutus_language_version_t language,
  uint64_t                          protocol_major,
  const cardano_cost_model_t*       cost_model,
  const cardano_plutus_list_t*      parameters,
  int64_t                           cpu_budget,
  int64_t                           memory_budget,
  cardano_script_evaluation_t**     evaluation);

/** \brief Returns the script status; NULL returns CARDANO_SCRIPT_EVALUATION_ERROR.
 * \param[in] evaluation Borrowed result.
 * \return The script outcome.
 */
CARDANO_EXPORT cardano_script_evaluation_status_t cardano_script_evaluation_get_status(const cardano_script_evaluation_t* evaluation);

/** \brief Reads charged execution units, including on script failure or exhaustion.
 * Charges may exceed the supplied budget because the machine charges in batches.
 * \param[in] evaluation Borrowed result.
 * \param[out] cpu_steps Charged CPU steps.
 * \param[out] memory_units Charged memory units.
 * \return CARDANO_SUCCESS or CARDANO_ERROR_POINTER_IS_NULL (outputs unchanged).
 */
CARDANO_EXPORT cardano_error_t cardano_script_evaluation_get_spent(
  const cardano_script_evaluation_t* evaluation,
  int64_t*                           cpu_steps,
  int64_t*                           memory_units);

/** \brief Encodes the resulting value as a single-CBOR-wrapped program.
 * Preserves the input program's version. Some VM values (for example BLS values)
 * have no flat encoding: evaluation can succeed while this operation fails.
 * \param[in] evaluation Borrowed result.
 * \param[out] cbor Owned buffer on success, NULL on failure.
 * \return CARDANO_SUCCESS, CARDANO_ERROR_ILLEGAL_STATE for a non-success outcome,
 * CARDANO_ERROR_INVALID_ARGUMENT for an unencodable value, or a pointer/allocation error.
 */
CARDANO_EXPORT cardano_error_t cardano_script_evaluation_to_cbor(const cardano_script_evaluation_t* evaluation, cardano_buffer_t** cbor);

/**
 * \brief Takes a reference. NULL is a no-op.
 * \param[in] evaluation Result to retain.
 */
CARDANO_EXPORT void cardano_script_evaluation_ref(cardano_script_evaluation_t* evaluation);
/** \brief Releases a reference and clears the pointer. NULL is a no-op.
 * \param[in,out] evaluation Result to release. The last reference releases the VM arena.
 */
CARDANO_EXPORT void cardano_script_evaluation_unref(cardano_script_evaluation_t** evaluation);
/** \brief Returns the reference count, or zero for NULL.
 * \param[in] evaluation Borrowed result.
 * \return Reference count.
 */
CARDANO_EXPORT size_t cardano_script_evaluation_refcount(const cardano_script_evaluation_t* evaluation);

#ifdef __cplusplus
}
#endif
#endif
