# G1 P3 review integration record

PR #10 preserves the published history. New fixes are additive commits, checked against the original implementation at `a91b5934`.

## For Z8

These compatibility entry points are defined in `page/LocalFrameServices.cpp`. They retain a dependency on the page translation unit; the following is an inventory for the closing cut, not an exemption from G1.

| Entry point | Callers | Closing work |
| --- | --- | --- |
| `HTMLDocument(LocalFrame*, ...)` | Inline `HTMLDocument::create(LocalFrame*, ...)` in `html/HTMLDocument.h`; lower callers in `dom/DOMImplementation.cpp` (`createHTMLDocument`, `createDocument`) and `dom/Document.cpp` (`createCloned`, `ensureTemplateDocument`); hosted factory in `LocalFrameServices::createDocumentForMIMEType` | Route detached lower callers through the existing `HostConstruction` constructor/factory without introducing ambiguous `nullptr` overloads. |
| `TextDocument(LocalFrame*, ...)` | Inline `TextDocument::create` in `html/TextDocument.h`; `dom/DOMImplementation.cpp::createDocument`; hosted factory in `LocalFrameServices::createDocumentForMIMEType` | Provide the matching host-typed creation path for lower callers. |
| `ImageDocument(LocalFrame&, ...)` | Inline `ImageDocument::create` in `html/ImageDocument.h`; hosted factory in `LocalFrameServices::createDocumentForMIMEType` | Keep the legacy frame entry point in page; use the existing `ImageDocument(DocumentHost&, const Settings&, ...)` constructor for lower creation. No current lower caller of the frame factory was found. |
| `HTMLDocument::createSynthesizedDocument(LocalFrame&, ...)` | Declaration in `html/HTMLDocument.h`; no call sites in the current WebCore tree | Keep the compatibility entry point in page; expose a host-typed factory if a lower caller needs synthesized creation. |
| `HTMLFrameOwnerElement::contentFrame()` | `dom/ContainerNodeAlgorithms.cpp::assertConnectedSubrameCountIsConsistent`; `rendering/RenderWidget.cpp::setWidget` and `remoteFrame`; page callers remain compatible | Convert lower callers to `contentBrowsingContext()`, keeping remote-frame discrimination in a service boundary. |

The constructor delegation and frame-owner wrapper were compared with `a91b5934`: these page dependencies existed before P3, but still must be removed from lower callers to complete G1.

## Published non-bisectable commits

- `f496276a`: changes `PopupMenu::show` to `LocalFrameViewBase&`; `EmptyPopupMenu::show` is repaired in `735e055b`.
- `35c07929`: drops the transitive `FormSubmission.h` include from `HTMLFormElement.h`; `ContextMenuController.cpp` receives its explicit include in `e2b088f3`.

These historical commits do not compile independently. They are retained as directed; the branch is neither rebased nor force-pushed.
