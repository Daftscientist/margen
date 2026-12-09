// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors
#pragma once

#include <memory>

namespace WebCore {

class Document;

namespace Style {
class StyleScopeInvalidationServices;
}

namespace StyleCompose {

// G4 P3/P11b: creates the document's live style services (render facts, actions and the scope invalidation operations)
// and binds them to the document's style scope. Compose calls it when it creates the document's render state, so a
// document with a render tree always has them and one without keeps the lower detached services. Idempotent per document.
void bindDocumentStyleServices(Document&);

// Decoration hook of the binding: when set, bindDocumentStyleServices hands the live services to it and binds what it
// returns (a decorator that counts or edits what the lower code is told). The plumbing checks use it to observe the first
// style resolution of a page. It is consulted only here, when a document's services are created; the lower layer never
// sees it. Returns the previous hook.
using DocumentServicesDecorator = std::unique_ptr<Style::StyleScopeInvalidationServices> (*)(std::unique_ptr<Style::StyleScopeInvalidationServices>&& live, Document&);
DocumentServicesDecorator setDocumentServicesDecorator(DocumentServicesDecorator);

} // namespace StyleCompose
} // namespace WebCore
