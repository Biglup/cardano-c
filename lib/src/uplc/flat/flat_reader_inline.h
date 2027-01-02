/**
 * \file flat_reader_inline.h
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

#ifndef BIGLUP_LABS_INCLUDE_CARDANO_UPLC_FLAT_FLAT_READER_INLINE_H
#define BIGLUP_LABS_INCLUDE_CARDANO_UPLC_FLAT_FLAT_READER_INLINE_H

/* INCLUDES ******************************************************************/

#include "flat_reader.h"

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/* DECLARATIONS **************************************************************/

#ifdef __cplusplus
extern "C" {
#endif /* __cplusplus */

/**
 * \brief Inline core of \ref cardano_uplc_flat_reader_bits8.
 *
 * \param[in,out] reader The reader. Must not be NULL.
 * \param[in] count The number of bits to read, from 1 to 8.
 * \param[out] value On success, the bits.
 *
 * \return \c false when the stream is exhausted; the reader does not move then.
 */
static inline bool
cardano_uplc_int_flat_bits(cardano_uplc_flat_reader_t* reader, const uint32_t count, uint8_t* value)
{
  const size_t   byte_pos = reader->byte_pos;
  const uint32_t end      = (uint32_t)reader->bit_pos + count;
  const uint32_t advance  = end >> 3U;
  uint32_t       window   = 0U;

  if (byte_pos >= reader->size)
  {
    return false;
  }

  window = (uint32_t)reader->buffer[byte_pos] << 8U;

  if (end > 8U)
  {
    if ((reader->size - byte_pos) < (size_t)2)
    {
      return false;
    }

    window |= (uint32_t)reader->buffer[byte_pos + (size_t)1];
  }

  *value = (uint8_t)((window >> (16U - end)) & ((1U << count) - 1U));

  reader->byte_pos = byte_pos + (size_t)advance;
  reader->bit_pos  = (uint8_t)(end & 7U);

  return true;
}

/**
 * \brief Reads a word, without a call when it fits one group.
 *
 * \param[in,out] reader The reader. Must not be NULL.
 * \param[out] value On success, the word.
 *
 * \return \ref CARDANO_SUCCESS, or what \ref cardano_uplc_flat_reader_word returns.
 */
static inline cardano_error_t
cardano_uplc_int_flat_word(cardano_uplc_flat_reader_t* reader, size_t* value)
{
  const cardano_uplc_flat_reader_t start = *reader;
  uint8_t                          group = 0U;

  if (!cardano_uplc_int_flat_bits(reader, 8U, &group))
  {
    return CARDANO_ERROR_DECODING;
  }

  if ((group & 0x80U) == 0U)
  {
    *value = (size_t)group;

    return CARDANO_SUCCESS;
  }

  *reader = start;

  return cardano_uplc_flat_reader_word(reader, value);
}

#ifdef __cplusplus
}
#endif /* __cplusplus */

#endif /* BIGLUP_LABS_INCLUDE_CARDANO_UPLC_FLAT_FLAT_READER_INLINE_H */
