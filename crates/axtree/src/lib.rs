//! Accessibility (G7 design section 0, decision L2): `AXObjectCache`, the accessibility object classes, the
//! AT-SPI bridge, the isolated tree and text markers. It reaches the interaction runtime only through the
//! dom-level `AccessibilityRuntimeHost`; the page runtime reaches it only through `AXNotificationSink`.
//! Package X-AX fills it.
