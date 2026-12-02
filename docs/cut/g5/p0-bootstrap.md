# Integrated context bootstrap

RenderObject's normal base construction calls P0's named
attachIntegratedRenderStageServices(Document&, RenderObject&) hook. With the
upper registrar linked, the first renderer creates and publishes one context
for its document; all subsequent renderers bind to the same context. Factories
only allocate clients and do not call the partially constructed renderer.
No factory is registered in native builds, where explicit scopes/bindings remain
available and no integrated context is created.

P0's registry retains the context while any automatically bound renderer lives.
It retains neither document nor renderers. RenderObject::destroy calls the
paired detach hook before willBeDestroyed and derived destruction. The common\nRenderObject::willBeDestroyed entry also detaches idempotently: deferred\nRenderTreeBuilder destruction bypasses destroy() and eventually deletes the\nalready torn-down renderer directly. This removes stale identities before\nallocation reuse, while the renderer is still alive, so upper
callbacks see a live renderer. The last renderer removes document lookup before
shutting down and releasing its context. Navigation or document/tree teardown
therefore invalidates cached handles; a replacement tree gets a fresh context.
An explicit RenderTreeStageScope keeps its existing ownership and shutdown rules.

The only integration in RenderObject.cpp is this named pair of lifecycle hooks,
required by the lead's PR #22 decision. Engine.cpp is unchanged. G7 can move upper
factory registration to MargenComposition.cpp when that composition root lands.
The plumbing test uses an ordinary page, checks both view and child bindings,
runs layout, then navigates and checks the old context/handles were revoked.
