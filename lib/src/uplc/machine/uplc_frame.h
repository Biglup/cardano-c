/**
 * \file uplc_frame.h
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

#ifndef BIGLUP_LABS_INCLUDE_CARDANO_UPLC_MACHINE_UPLC_FRAME_H
#define BIGLUP_LABS_INCLUDE_CARDANO_UPLC_MACHINE_UPLC_FRAME_H

/* INCLUDES ******************************************************************/

#include "uplc_env.h"
#include "uplc_frame_kind.h"
#include "uplc_value.h"

#include "../ast/uplc_term.h"
#include <cardano/typedefs.h>

/* DECLARATIONS **************************************************************/

#ifdef __cplusplus
extern "C" {
#endif /* __cplusplus */

/**
 * \brief A CEK continuation frame.
 *
 * Frames live in one contiguous stack rather than in linked arena nodes: a
 * continuation is used exactly once, so a popped frame can be overwritten.
 *
 * - AWAIT_FUN_TERM: \c env and \c as.term, the argument still to compute.
 * - AWAIT_ARG: \c as.value, the function waiting for its argument.
 * - AWAIT_FUN_VALUE: \c as.value, the argument waiting for its function.
 * - FORCE: no payload.
 * - CONSTR: \c env, \c as.term, the constr term, \c resolved, an array with room
 *   for every field value, and \c index, the field being computed.
 * - CASES: \c env and \c as.term, the case term.
 */
typedef struct cardano_uplc_frame_t
{
    cardano_uplc_frame_kind_t kind;
    size_t                    index;
    const cardano_uplc_env_t* env;

    // cppcheck-suppress misra-c2012-19.2; Reason: tagged union is the VM value and cost-shape representation
    union
    {
        const cardano_uplc_term_t*  term;
        const cardano_uplc_value_t* value;
        // cppcheck-suppress misra-c2012-19.2; Reason: tagged union is the VM value and cost-shape representation
    } as;

    const cardano_uplc_value_t** resolved;
} cardano_uplc_frame_t;

#ifdef __cplusplus
}
#endif /* __cplusplus */

#endif /* BIGLUP_LABS_INCLUDE_CARDANO_UPLC_MACHINE_UPLC_FRAME_H */
