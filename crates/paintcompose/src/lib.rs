//! The paint stage above render (G7 decision L1): the document paint driver split from `LocalFrameView::paint`,
//! G5's renderer paint bodies (`paint/g5/**`), the painters and `PaintInfo`, and, under the `compositing`
//! feature, the compositing attachments. It paints into `paintlist`'s abstract `GraphicsContext` and does not
//! reach a raster backend. Package X-PC fills it.
