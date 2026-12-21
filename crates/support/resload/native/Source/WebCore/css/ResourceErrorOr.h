// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors
#pragma once

#include <WebCore/ResourceError.h>
#include <wtf/Expected.h>
#include <wtf/OptionSet.h>

namespace WebCore {

template<typename T>
using ResourceErrorOr = Expected<T, ResourceError>;

} // namespace WebCore
