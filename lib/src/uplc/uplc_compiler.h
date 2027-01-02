/**
 * \file uplc_compiler.h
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

#ifndef BIGLUP_LABS_INCLUDE_CARDANO_UPLC_COMPILER_H
#define BIGLUP_LABS_INCLUDE_CARDANO_UPLC_COMPILER_H

/* MACROS ********************************************************************/

/**
 * \def CARDANO_UPLC_INT_NOINLINE
 * \brief Keeps a rarely used function out of its callers.
 *
 * \def CARDANO_UPLC_INT_ALWAYS_INLINE
 * \brief Inlines a function whatever its size.
 *
 * \def CARDANO_UPLC_INT_LIKELY
 * \brief Marks a condition that nearly always holds.
 */
#if defined(__GNUC__) || defined(__clang__)
#define CARDANO_UPLC_INT_NOINLINE      __attribute__((noinline))
#define CARDANO_UPLC_INT_ALWAYS_INLINE inline __attribute__((always_inline))
#define CARDANO_UPLC_INT_LIKELY(x)     (__builtin_expect(!!(x), 1) != 0)
#elif defined(_MSC_VER)
#define CARDANO_UPLC_INT_NOINLINE      __declspec(noinline)
#define CARDANO_UPLC_INT_ALWAYS_INLINE __forceinline
#define CARDANO_UPLC_INT_LIKELY(x)     (x)
#else
#define CARDANO_UPLC_INT_NOINLINE
#define CARDANO_UPLC_INT_ALWAYS_INLINE inline
#define CARDANO_UPLC_INT_LIKELY(x)     (x)
#endif

#endif /* BIGLUP_LABS_INCLUDE_CARDANO_UPLC_COMPILER_H */
