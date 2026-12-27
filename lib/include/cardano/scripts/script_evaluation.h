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

/* INCLUDES ******************************************************************/

#include <cardano/buffer.h>
#include <cardano/error.h>
#include <cardano/export.h>
#include <cardano/plutus_data/plutus_list.h>
#include <cardano/protocol_params/cost_model.h>
#include <cardano/scripts/script_evaluation_status.h>

/* DECLARATIONS **************************************************************/

#ifdef __cplusplus
extern "C" {
#endif /* __cplusplus */

/**
 * \brief Immutable, reference-counted evaluation result.
 */
typedef struct cardano_script_evaluation_t cardano_script_evaluation_t;

/**
 * \brief Evaluates a single-CBOR-wrapped Plutus program.
 *
 * Uses ledger language/protocol checks and an explicit cost model. The result
 * owns its arena and argument snapshots. Callers supply any script context;
 * successful evaluation does not establish transaction validity. For Plutus V3 and V4
 * the ledger also requires the result to be the unit constant, which is not checked here.
 *
 * A script that is not closed, or whose Plutus Core version is not available for the language
 * and protocol version, is reported as CARDANO_SCRIPT_EVALUATION_ERROR with nothing spent,
 * because the ledger fails it without running it.
 *
 * Deeply nested scripts, data constants, arguments and results recurse on the C stack. Terms may
 * nest 4096 levels and data 8192 levels, also combined. Threads that handle untrusted scripts or
 * arguments need a stack of at least 4 MB in optimized builds; the default of secondary threads
 * can be smaller, for example 512 KB on macOS.
 *
 * An evaluation may use at most 512 MB of memory. A script that needs more fails with
 * CARDANO_ERROR_MEMORY_ALLOCATION_FAILED even when its budget is not exhausted.
 *
 * \param[in] script_bytes Borrowed CBOR-wrapped flat program.
 * \param[in] script_size Script byte count.
 * \param[in] language Plutus V1 through V4.
 * \param[in] protocol_major Ledger major protocol version.
 * \param[in] cost_model Required model matching the language.
 * \param[in] parameters Borrowed data arguments in application order; NULL means none.
 * \param[in] cpu_budget Nonnegative CPU limit.
 * \param[in] memory_budget Nonnegative execution-unit limit, not a process-memory cap.
 * \param[out] evaluation Owned result on success; NULL on host failure.
 *
 * \return CARDANO_SUCCESS for any script outcome, or a native host error.
 */
CARDANO_NODISCARD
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

/**
 * \brief Gets the script outcome.
 * \param[in] evaluation Borrowed result.
 * \return Status, or CARDANO_SCRIPT_EVALUATION_ERROR for NULL.
 */
CARDANO_NODISCARD
CARDANO_EXPORT cardano_script_evaluation_status_t cardano_script_evaluation_get_status(const cardano_script_evaluation_t* evaluation);

/**
 * \brief Reads spent units, including after failure or budget exhaustion.
 * Batched charges may exceed the supplied limits.
 *
 * \param[in] evaluation Borrowed result.
 * \param[out] cpu_steps Charged CPU steps.
 * \param[out] memory_units Charged memory units.
 * \return CARDANO_SUCCESS, or CARDANO_ERROR_POINTER_IS_NULL with outputs unchanged.
 */
CARDANO_NODISCARD
CARDANO_EXPORT cardano_error_t cardano_script_evaluation_get_spent(
  const cardano_script_evaluation_t* evaluation,
  int64_t*                           cpu_steps,
  int64_t*                           memory_units);

/**
 * \brief Encodes the result as CBOR, preserving the input program version.
 *
 * The result is expanded into a term on each call. A small script can produce a value whose term is
 * exponentially larger, so the expansion is limited to 4096 levels and 1048576 units. A term or data node
 * counts one unit, and a constant also counts its size in 8-byte words.
 *
 * \param[in] evaluation Borrowed result.
 * \param[out] cbor Owned buffer on success; NULL on failure.
 * \return CARDANO_SUCCESS, CARDANO_ERROR_ILLEGAL_STATE for a non-success outcome,
 * CARDANO_ERROR_INVALID_ARGUMENT for an unencodable value or one whose expanded term is too deep or too large,
 * or a native pointer/allocation error.
 */
CARDANO_NODISCARD
CARDANO_EXPORT cardano_error_t cardano_script_evaluation_to_cbor(const cardano_script_evaluation_t* evaluation, cardano_buffer_t** cbor);

/**
 * \brief Retains a result.
 * \param[in] evaluation Result to retain; NULL is a no-op.
 */
CARDANO_EXPORT void cardano_script_evaluation_ref(cardano_script_evaluation_t* evaluation);

/**
 * \brief Releases a reference and clears the pointer.
 * \param[in,out] evaluation Result to release; NULL is a no-op.
 */
CARDANO_EXPORT void cardano_script_evaluation_unref(cardano_script_evaluation_t** evaluation);

/**
 * \brief Gets the reference count.
 * \param[in] evaluation Borrowed result.
 * \return Reference count, or zero for NULL.
 */
CARDANO_NODISCARD
CARDANO_EXPORT size_t cardano_script_evaluation_refcount(const cardano_script_evaluation_t* evaluation);

#ifdef __cplusplus
}
#endif /* __cplusplus */

#endif /* BIGLUP_LABS_INCLUDE_CARDANO_SCRIPT_EVALUATION_H */
