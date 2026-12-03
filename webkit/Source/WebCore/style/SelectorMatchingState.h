/*
 * Copyright (C) 2021 Apple Inc. All rights reserved.
 *
 * Redistribution and use in source and binary forms, with or without
 * modification, are permitted provided that the following conditions
 * are met:
 * 1.  Redistributions of source code must retain the above copyright
 *     notice, this list of conditions and the following disclaimer.
 * 2.  Redistributions in binary form must reproduce the above copyright
 *     notice, this list of conditions and the following disclaimer in the
 *     documentation and/or other materials provided with the distribution.
 *
 * THIS SOFTWARE IS PROVIDED BY APPLE INC. AND ITS CONTRIBUTORS ``AS IS'' AND ANY
 * EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT LIMITED TO, THE IMPLIED
 * WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR PURPOSE ARE
 * DISCLAIMED. IN NO EVENT SHALL APPLE INC. OR ITS CONTRIBUTORS BE LIABLE FOR ANY
 * DIRECT, INDIRECT, INCIDENTAL, SPECIAL, EXEMPLARY, OR CONSEQUENTIAL DAMAGES
 * (INCLUDING, BUT NOT LIMITED TO, PROCUREMENT OF SUBSTITUTE GOODS OR SERVICES;
 * LOSS OF USE, DATA, OR PROFITS; OR BUSINESS INTERRUPTION) HOWEVER CAUSED AND ON
 * ANY THEORY OF LIABILITY, WHETHER IN CONTRACT, STRICT LIABILITY, OR TORT
 * (INCLUDING NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY OUT OF THE USE OF THIS
 * SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.
 */

#pragma once

#include "ContainerQueryEvaluator.h"
#include "SelectorMatchCaches.h"
#include <WebCore/ContainerQuery.h>
#include <wtf/HashMap.h>

namespace WebCore::Style {

// G3 D3 (O4): the ancestor filter and the :has() caches are dom/selectors/SelectorMatchCaches.h (querySelector uses them
// too); the style layer adds the container query evaluation state.
struct SelectorMatchingState : SelectorMatchCaches {
    ContainerQueryEvaluationState containerQueryEvaluationState;
};

// Transitional (D15): the spellings that selector matching used while it lived in style/.
using WebCore::HasPseudoClassCacheKey;
using WebCore::HasPseudoClassFilterKey;
using WebCore::HasPseudoClassMatch;
using WebCore::makeHasPseudoClassCacheKey;
using WebCore::makeHasPseudoClassFilterKey;

}
