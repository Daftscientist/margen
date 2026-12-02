# Late capabilities and cached typed handles

Renderer binding never seals installation. Each base capability can attach
after renderer creation, and using one capability does not seal another.
require(kind) inspects availability without claiming use. Returning a base
client pointer, using a capability-gated family handle, or beginning execution
marks that capability used. Installing over a live client always returns Busy.
After first use it also returns Busy after detachment, so a used service cannot
be replaced. An unused service can be detached and installed again.

Dispatch registration has a separate lifetime: each typed family is installed
once per context. A cached handle owns a stable slot even when acquired before
installation; a late install fills that slot. installFamily accepts an optional
RenderStageKind. Native layout families pass Layout: their cached handles
return null until layout attaches, and return null again on detachment.
A family without a kind is context-scoped. No hot call searches the family map.

detachService(kind) returns Busy during execution. Otherwise it removes the
capability before callbacks, notifies bound renderers, and for layout invokes
attachment teardown and releases per-renderer layout state. Renderer identity,
tree inspection and the other capabilities survive. Immutable dispatch tables
live until context/handle teardown and must not own attachment algorithm state.
After shutdown all handles return null. Replacement after first use requires a
new context, rather than silently changing the service behind cached callers.

The plumbing test binds a bare tree, caches an absent typed family, installs
its dispatch and layout later, executes it, detaches layout, checks attachment
destruction and cached-handle revocation, then verifies renderer lookup remains
available and replacement of the used service fails. It also checks an unused
service can reattach, and another capability can attach after layout was used.
