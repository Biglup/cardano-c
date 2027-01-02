/**
 * \file uplc_arena_inline.h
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

#ifndef BIGLUP_LABS_INCLUDE_CARDANO_UPLC_ARENA_UPLC_ARENA_INLINE_H
#define BIGLUP_LABS_INCLUDE_CARDANO_UPLC_ARENA_UPLC_ARENA_INLINE_H

/* INCLUDES ******************************************************************/

#include "uplc_arena.h"

#include "../uplc_compiler.h"

#include <stddef.h>
#include <stdint.h>

/* DECLARATIONS **************************************************************/

#ifdef __cplusplus
extern "C" {
#endif /* __cplusplus */

/**
 * \brief Header of one arena block; the payload follows it in memory.
 */
typedef struct cardano_uplc_arena_block_t
{
    struct cardano_uplc_arena_block_t* next;
    size_t                             capacity;
    byte_t*                            payload;
} cardano_uplc_arena_block_t;

/**
 * \brief Intrusive list node holding one refcounted object to release.
 */
typedef struct cardano_uplc_arena_unref_node_t
{
    struct cardano_uplc_arena_unref_node_t* next;
    void*                                   object;
    cardano_uplc_arena_unref_t              unref;
} cardano_uplc_arena_unref_node_t;

/**
 * \brief The arena.
 *
 * \c cursor and \c limit delimit the free part of the current block, the head
 * of \c blocks. \c limit also accounts for the byte ceiling. Both are NULL while
 * there is no block. \c retired_bytes counts everything charged outside the
 * current block.
 */
struct cardano_uplc_arena_t
{
    byte_t*                          cursor;
    byte_t*                          limit;
    cardano_uplc_arena_block_t*      blocks;
    cardano_uplc_arena_block_t*      spares;
    cardano_uplc_arena_unref_node_t* unrefs;
    size_t                           block_size;
    size_t                           retired_bytes;
    size_t                           byte_ceiling;
};

/**
 * \brief Serves an allocation the current block cannot.
 *
 * \param[in] arena The arena to allocate from. Must not be NULL.
 * \param[in] size The number of bytes to allocate.
 * \param[in] effective_align The alignment, a power of two.
 *
 * \return The memory, or NULL when the byte ceiling or the backing allocator
 *         refuses the request.
 */
void*
cardano_uplc_int_arena_alloc_slow(cardano_uplc_arena_t* arena, size_t size, size_t effective_align);

/**
 * \brief Inline counterpart of \ref cardano_uplc_arena_alloc.
 *
 * Makes no argument checks: the evaluator and the decoder call it for nodes
 * whose size and alignment are compile-time constants.
 *
 * \param[in] arena The arena to allocate from. Must not be NULL.
 * \param[in] size The number of bytes to allocate.
 * \param[in] align The alignment, a power of two.
 *
 * \return The memory, or NULL on failure.
 */
static inline void*
cardano_uplc_int_arena_bump(cardano_uplc_arena_t* arena, const size_t size, const size_t align)
{
  // cppcheck-suppress misra-c2012-11.4; Reason: integer-pointer conversion for arena alignment bookkeeping
  const uintptr_t start = (uintptr_t)arena->cursor;
  // cppcheck-suppress misra-c2012-11.4; Reason: integer-pointer conversion for arena alignment bookkeeping
  const uintptr_t limit = (uintptr_t)arena->limit;
  const size_t    pad   = (size_t)((~start + 1U) & ((uintptr_t)align - 1U));
  const size_t    room  = (size_t)(limit - start);

  if (CARDANO_UPLC_INT_LIKELY((start != 0U) && (pad <= room) && (size <= (room - pad))))
  {
    // cppcheck-suppress misra-c2012-18.4; Reason: pointer arithmetic over a contiguous arena buffer
    byte_t* result = arena->cursor + pad;

    // cppcheck-suppress misra-c2012-18.4; Reason: pointer arithmetic over a contiguous arena buffer
    arena->cursor = result + size;

    return result;
  }

  return cardano_uplc_int_arena_alloc_slow(arena, size, align);
}

/**
 * \brief Allocates a pointer-aligned node.
 *
 * \param[in] arena The arena to allocate from. Must not be NULL.
 * \param[in] size The number of bytes to allocate. Must not be zero.
 *
 * \return The memory, or NULL on failure.
 */
static inline void*
cardano_uplc_int_arena_node(cardano_uplc_arena_t* arena, const size_t size)
{
  return cardano_uplc_int_arena_bump(arena, size, sizeof(uint64_t));
}

#ifdef __cplusplus
}
#endif /* __cplusplus */

#endif /* BIGLUP_LABS_INCLUDE_CARDANO_UPLC_ARENA_UPLC_ARENA_INLINE_H */
