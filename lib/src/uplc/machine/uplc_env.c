/**
 * \file uplc_env.c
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

#include "uplc_env.h"
#include "uplc_env_inline.h"

#include "../arena/uplc_arena.h"

#include <stddef.h>

/* DEFINITIONS ***************************************************************/

cardano_error_t
cardano_uplc_env_extend(
  cardano_uplc_arena_t*       arena,
  const cardano_uplc_env_t*   env,
  const cardano_uplc_value_t* value,
  const cardano_uplc_env_t**  out)
{
  if ((arena == NULL) || (value == NULL) || (out == NULL))
  {
    return CARDANO_ERROR_POINTER_IS_NULL;
  }

  const cardano_uplc_env_t* result = cardano_uplc_int_env_push(arena, env, value);

  if (result == NULL)
  {
    return CARDANO_ERROR_MEMORY_ALLOCATION_FAILED;
  }

  *out = result;

  return CARDANO_SUCCESS;
}

cardano_error_t
cardano_uplc_env_lookup(
  const cardano_uplc_env_t*    env,
  uint64_t                     index,
  const cardano_uplc_value_t** out)
{
  if (out == NULL)
  {
    return CARDANO_ERROR_POINTER_IS_NULL;
  }

  const cardano_uplc_value_t* value = cardano_uplc_int_env_get(env, index);

  if (value == NULL)
  {
    return CARDANO_ERROR_ELEMENT_NOT_FOUND;
  }

  *out = value;

  return CARDANO_SUCCESS;
}
