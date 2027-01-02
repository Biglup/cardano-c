/**
 * \file uplc_env_inline.h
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

#ifndef BIGLUP_LABS_INCLUDE_CARDANO_UPLC_MACHINE_UPLC_ENV_INLINE_H
#define BIGLUP_LABS_INCLUDE_CARDANO_UPLC_MACHINE_UPLC_ENV_INLINE_H

/* INCLUDES ******************************************************************/

#include "uplc_env.h"

#include "../arena/uplc_arena_inline.h"

#include <stddef.h>

/* DECLARATIONS **************************************************************/

#ifdef __cplusplus
extern "C" {
#endif /* __cplusplus */

/**
 * \brief Inline core of \ref cardano_uplc_env_extend.
 *
 * \param[in] arena The arena to allocate from. Must not be NULL.
 * \param[in] env The environment to extend, or NULL for the empty one.
 * \param[in] value The value to bind. Must not be NULL.
 *
 * \return The new environment, or NULL when the arena cannot serve it.
 */
static inline const cardano_uplc_env_t*
cardano_uplc_int_env_push(cardano_uplc_arena_t* arena, const cardano_uplc_env_t* env, const cardano_uplc_value_t* value)
{
  const bool          is_new_chunk = (env == NULL) || (env->count >= (size_t)CARDANO_UPLC_ENV_CHUNK_SLOTS);
  const size_t        slots_offset = offsetof(cardano_uplc_env_t, slots);
  const size_t        kept         = is_new_chunk ? (size_t)0 : env->count;
  cardano_uplc_env_t* result       = (cardano_uplc_env_t*)cardano_uplc_int_arena_node(arena, slots_offset + ((kept + (size_t)1) * sizeof(result->slots[0])));

  if (result == NULL)
  {
    return NULL;
  }

  for (size_t i = (size_t)0; i < kept; ++i)
  {
    result->slots[i] = env->slots[i];
  }

  result->slots[kept] = value;
  result->count       = kept + (size_t)1;
  result->next        = is_new_chunk ? env : env->next;

  return result;
}

/**
 * \brief Inline core of \ref cardano_uplc_env_lookup.
 *
 * \param[in] env The environment, or NULL for the empty one.
 * \param[in] index The one-based de Bruijn index.
 *
 * \return The bound value, or NULL when \p index is not bound.
 */
static inline const cardano_uplc_value_t*
cardano_uplc_int_env_get(const cardano_uplc_env_t* env, const uint64_t index)
{
  const cardano_uplc_env_t* current   = env;
  uint64_t                  remaining = index;

  if (index == 0U)
  {
    return NULL;
  }

  while (current != NULL)
  {
    if (remaining <= (uint64_t)current->count)
    {
      return current->slots[current->count - (size_t)remaining];
    }

    remaining -= (uint64_t)current->count;
    current   = current->next;
  }

  return NULL;
}

#ifdef __cplusplus
}
#endif /* __cplusplus */

#endif /* BIGLUP_LABS_INCLUDE_CARDANO_UPLC_MACHINE_UPLC_ENV_INLINE_H */
