/**
 * \file bigint_internal.h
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

#ifndef BIGLUP_LABS_INCLUDE_CARDANO_COMMON_BIGINT_INTERNAL_H
#define BIGLUP_LABS_INCLUDE_CARDANO_COMMON_BIGINT_INTERNAL_H

/* INCLUDES ******************************************************************/

#include <cardano/common/bigint.h>

#include <stdbool.h>

/* DECLARATIONS **************************************************************/

#ifdef __cplusplus
extern "C" {
#endif /* __cplusplus */

/**
 * \brief Computes either the quotient or the remainder of a division.
 *
 * Unlike \ref cardano_bigint_divide_and_reminder it needs no second result, and it
 * can round down.
 *
 * \param[in] dividend The dividend. Must not be NULL.
 * \param[in] divisor The divisor. Must be neither NULL nor zero.
 * \param[in] is_floor Whether the quotient is rounded down rather than towards zero.
 * \param[in] want_quotient Whether to compute the quotient rather than the remainder.
 * \param[out] result The quotient or the remainder. Must not be NULL.
 */
void
cardano_int_bigint_divide(
  const cardano_bigint_t* dividend,
  const cardano_bigint_t* divisor,
  bool                    is_floor,
  bool                    want_quotient,
  cardano_bigint_t*       result);

#ifdef __cplusplus
}
#endif /* __cplusplus */

#endif /* BIGLUP_LABS_INCLUDE_CARDANO_COMMON_BIGINT_INTERNAL_H */
