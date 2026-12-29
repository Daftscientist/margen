//! The bound API set: which IDL files are generated, in which interface group, and which crate exports each group.
//!
//! Every file of the bound set is listed here by its path below `webkit/Source/WebCore`. Files that are not listed are still
//! parsed (so that every type name is known) but generate nothing; a member that needs one of their types is skipped and the
//! coverage report names the type. The groups and the reasoning behind them are described in docs/BINDINGS.md, section 17.

/// One interface group: one C header, one C++ glue file, one Rust module, exported by one crate.
#[derive(Clone, Copy, Debug, PartialEq, Eq, PartialOrd, Ord, Hash)]
pub struct Group(pub usize);

pub struct GroupInfo {
    /// File and module name (`dom` gives `margen/dom.h`, `dom_glue.cpp`, `dom.rs`).
    pub name: &'static str,
    /// The crate whose build compiles this group's glue and exports its functions.
    pub crate_name: &'static str,
    /// One line for humans.
    pub title: &'static str,
    /// IDL files of the group, relative to `webkit/Source/WebCore`.
    pub files: &'static [&'static str],
}

/// The groups in layer order: a group may use the types of the groups before it, never after it.
pub const GROUPS: &[GroupInfo] = &[
    GroupInfo { name: "runtime", crate_name: "domtree", title: "Strings, status codes, errors and shared value types", files: &[] },
    GroupInfo {
        name: "dom",
        crate_name: "domtree",
        title: "DOM core: nodes, documents, elements, events (mouse, keyboard and the others of UI Events too), mutation observers, ranges",
        files: &[
            "accessibility/AccessibilityRole.idl",
            "accessibility/AriaAttributes.idl",
            "dom/AbortController.idl",
            "dom/AbortSignal.idl",
            "dom/AbstractRange.idl",
            "dom/AddEventListenerOptions.idl",
            "dom/AriaNotifyOptions.idl",
            "dom/Attr.idl",
            "dom/CDATASection.idl",
            "dom/CharacterData.idl",
            "dom/ChildNode.idl",
            "dom/Comment.idl",
            "dom/CompositionEvent.idl",
            "dom/CustomEvent.idl",
            "dom/DOMImplementation.idl",
            "dom/Document.idl",
            "dom/DocumentAndElementEventHandlers.idl",
            "dom/DocumentFragment.idl",
            "dom/DocumentOrShadowRoot.idl",
            "dom/DocumentType.idl",
            "dom/Element.idl",
            "dom/ElementCreationOptions.idl",
            "dom/Event.idl",
            "dom/EventInit.idl",
            "dom/EventListener.idl",
            "dom/EventListenerOptions.idl",
            "dom/EventModifierInit.idl",
            "dom/EventTarget.idl",
            "dom/FocusEvent.idl",
            "dom/GlobalEventHandlers.idl",
            "dom/ImportNodeOptions.idl",
            "dom/KeyboardEvent.idl",
            "dom/MouseEvent.idl",
            "dom/MouseEventInit.idl",
            "dom/MutationCallback.idl",
            "dom/MutationObserver.idl",
            "dom/MutationRecord.idl",
            "dom/NamedNodeMap.idl",
            "dom/Node.idl",
            "dom/NodeFilter.idl",
            "dom/NodeIterator.idl",
            "dom/NodeList.idl",
            "dom/NonDocumentTypeChildNode.idl",
            "dom/NonElementParentNode.idl",
            "dom/ParentNode.idl",
            "dom/ProcessingInstruction.idl",
            "dom/Range.idl",
            "dom/ShadowRoot.idl",
            "dom/ShadowRootInit.idl",
            "dom/ShadowRootMode.idl",
            "dom/SlotAssignmentMode.idl",
            "dom/Slotable.idl",
            "dom/StaticRange.idl",
            "dom/Text.idl",
            "dom/TextEvent.idl",
            "dom/TreeWalker.idl",
            "dom/UIEvent.idl",
            "dom/UIEventInit.idl",
            "dom/WheelEvent.idl",
            "dom/XMLDocument.idl",
            "html/DOMTokenList.idl",
            "html/HTMLCollection.idl",
        ],
    },
    GroupInfo {
        name: "html",
        crate_name: "markdom",
        title: "HTML elements, forms and inputs, HTML parts of Document, markup parsing (innerHTML)",
        files: &[
            "dom/CommandEvent.idl",
            "dom/Document+HTML.idl",
            "dom/Document+HTMLObsolete.idl",
            "dom/Element+DOMParsing.idl",
            "dom/ElementContentEditable.idl",
            "dom/FocusOptions.idl",
            "dom/FormDataEvent.idl",
            "dom/GetHTMLOptions.idl",
            "dom/InnerHTML.idl",
            "dom/Range+DOMParsing.idl",
            "dom/ToggleEvent.idl",
            "html/DOMFormData.idl",
            "html/HTMLAnchorElement.idl",
            "html/HTMLAreaElement.idl",
            "html/HTMLBRElement.idl",
            "html/HTMLBaseElement.idl",
            "html/HTMLBodyElement+Compat.idl",
            "html/HTMLBodyElement.idl",
            "html/HTMLButtonElement.idl",
            "html/HTMLDListElement.idl",
            "html/HTMLDataElement.idl",
            "html/HTMLDataListElement.idl",
            "html/HTMLDetailsElement.idl",
            "html/HTMLDirectoryElement.idl",
            "html/HTMLDivElement.idl",
            "html/HTMLDocument.idl",
            "html/HTMLElement.idl",
            "html/HTMLFieldSetElement.idl",
            "html/HTMLFontElement.idl",
            "html/HTMLFormControlsCollection.idl",
            "html/HTMLFormElement.idl",
            "html/HTMLHRElement.idl",
            "html/HTMLHeadElement.idl",
            "html/HTMLHeadingElement.idl",
            "html/HTMLHtmlElement.idl",
            "html/HTMLHyperlinkElementUtils.idl",
            "html/HTMLImageElement.idl",
            "html/HTMLInputElement.idl",
            "html/HTMLLIElement.idl",
            "html/HTMLLabelElement.idl",
            "html/HTMLLegendElement.idl",
            "html/HTMLLinkElement.idl",
            "html/HTMLMapElement.idl",
            "html/HTMLMenuElement.idl",
            "html/HTMLMetaElement.idl",
            "html/HTMLMeterElement.idl",
            "html/HTMLModElement.idl",
            "html/HTMLOListElement.idl",
            "html/HTMLOptGroupElement.idl",
            "html/HTMLOptionElement.idl",
            "html/HTMLOptionsCollection.idl",
            "html/HTMLOrSVGOrMathMLElement.idl",
            "html/HTMLOutputElement.idl",
            "html/HTMLParagraphElement.idl",
            "html/HTMLPictureElement.idl",
            "html/HTMLPreElement.idl",
            "html/HTMLProgressElement.idl",
            "html/HTMLQuoteElement.idl",
            "html/HTMLScriptElement.idl",
            "html/HTMLSelectElement.idl",
            "html/HTMLSelectedContentElement.idl",
            "html/HTMLSlotElement.idl",
            "html/HTMLSourceElement.idl",
            "html/HTMLSpanElement.idl",
            "html/HTMLStyleElement.idl",
            "html/HTMLTableCaptionElement.idl",
            "html/HTMLTableCellElement.idl",
            "html/HTMLTableColElement.idl",
            "html/HTMLTableElement.idl",
            "html/HTMLTableRowElement.idl",
            "html/HTMLTableSectionElement.idl",
            "html/HTMLTemplateElement.idl",
            "html/HTMLTextAreaElement.idl",
            "html/HTMLTimeElement.idl",
            "html/HTMLTitleElement.idl",
            "html/HTMLUListElement.idl",
            "html/HTMLUnknownElement.idl",
            "html/HyperlinkElementUtils.idl",
            "html/PopoverInvokerElement.idl",
            "html/RadioNodeList.idl",
            "html/SubmitEvent.idl",
            "html/ValidityState.idl",
            "dom/DOMStringMap.idl",
        ],
    },
    GroupInfo {
        name: "svg",
        crate_name: "svgdom",
        title: "SVG: the elements, their animated attributes, lengths, transforms, matrices and lists",
        files: &[
            "svg/Document+SVG.idl",
            "svg/SVGAElement.idl",
            "svg/SVGAngle.idl",
            "svg/SVGAnimateElement.idl",
            "svg/SVGAnimateMotionElement.idl",
            "svg/SVGAnimateTransformElement.idl",
            "svg/SVGAnimatedAngle.idl",
            "svg/SVGAnimatedBoolean.idl",
            "svg/SVGAnimatedEnumeration.idl",
            "svg/SVGAnimatedInteger.idl",
            "svg/SVGAnimatedLength.idl",
            "svg/SVGAnimatedLengthList.idl",
            "svg/SVGAnimatedNumber.idl",
            "svg/SVGAnimatedNumberList.idl",
            "svg/SVGAnimatedPreserveAspectRatio.idl",
            "svg/SVGAnimatedRect.idl",
            "svg/SVGAnimatedString.idl",
            "svg/SVGAnimatedTransformList.idl",
            "svg/SVGAnimationElement.idl",
            "svg/SVGCircleElement.idl",
            "svg/SVGClipPathElement.idl",
            "svg/SVGComponentTransferFunctionElement.idl",
            "svg/SVGDefsElement.idl",
            "svg/SVGDescElement.idl",
            "svg/SVGElement.idl",
            "svg/SVGEllipseElement.idl",
            "svg/SVGFEBlendElement.idl",
            "svg/SVGFEColorMatrixElement.idl",
            "svg/SVGFEComponentTransferElement.idl",
            "svg/SVGFECompositeElement.idl",
            "svg/SVGFEConvolveMatrixElement.idl",
            "svg/SVGFEDiffuseLightingElement.idl",
            "svg/SVGFEDisplacementMapElement.idl",
            "svg/SVGFEDistantLightElement.idl",
            "svg/SVGFEDropShadowElement.idl",
            "svg/SVGFEFloodElement.idl",
            "svg/SVGFEFuncAElement.idl",
            "svg/SVGFEFuncBElement.idl",
            "svg/SVGFEFuncGElement.idl",
            "svg/SVGFEFuncRElement.idl",
            "svg/SVGFEGaussianBlurElement.idl",
            "svg/SVGFEImageElement.idl",
            "svg/SVGFEMergeElement.idl",
            "svg/SVGFEMergeNodeElement.idl",
            "svg/SVGFEMorphologyElement.idl",
            "svg/SVGFEOffsetElement.idl",
            "svg/SVGFEPointLightElement.idl",
            "svg/SVGFESpecularLightingElement.idl",
            "svg/SVGFESpotLightElement.idl",
            "svg/SVGFETileElement.idl",
            "svg/SVGFETurbulenceElement.idl",
            "svg/SVGFilterElement.idl",
            "svg/SVGFilterPrimitiveStandardAttributes.idl",
            "svg/SVGFitToViewBox.idl",
            "svg/SVGForeignObjectElement.idl",
            "svg/SVGGElement.idl",
            "svg/SVGGeometryElement.idl",
            "svg/SVGGradientElement.idl",
            "svg/SVGGraphicsElement.idl",
            "svg/SVGImageElement.idl",
            "svg/SVGLength.idl",
            "svg/SVGLengthList.idl",
            "svg/SVGLineElement.idl",
            "svg/SVGLinearGradientElement.idl",
            "svg/SVGMPathElement.idl",
            "svg/SVGMarkerElement.idl",
            "svg/SVGMaskElement.idl",
            "svg/SVGMatrix.idl",
            "svg/SVGMetadataElement.idl",
            "svg/SVGNumber.idl",
            "svg/SVGNumberList.idl",
            "svg/SVGPathElement.idl",
            "svg/SVGPatternElement.idl",
            "svg/SVGPoint.idl",
            "svg/SVGPointList.idl",
            "svg/SVGPolygonElement.idl",
            "svg/SVGPolylineElement.idl",
            "svg/SVGPreserveAspectRatio.idl",
            "svg/SVGRadialGradientElement.idl",
            "svg/SVGRect.idl",
            "svg/SVGRectElement.idl",
            "svg/SVGSVGElement.idl",
            "svg/SVGScriptElement.idl",
            "svg/SVGSetElement.idl",
            "svg/SVGStopElement.idl",
            "svg/SVGStringList.idl",
            "svg/SVGStyleElement.idl",
            "svg/SVGSwitchElement.idl",
            "svg/SVGSymbolElement.idl",
            "svg/SVGTSpanElement.idl",
            "svg/SVGTests.idl",
            "svg/SVGTextContentElement.idl",
            "svg/SVGTextElement.idl",
            "svg/SVGTextPathElement.idl",
            "svg/SVGTextPositioningElement.idl",
            "svg/SVGTitleElement.idl",
            "svg/SVGTransform.idl",
            "svg/SVGTransformList.idl",
            "svg/SVGURIReference.idl",
            "svg/SVGUnitTypes.idl",
            "svg/SVGUseElement.idl",
            "svg/SVGViewElement.idl",
            "svg/SVGZoomAndPan.idl",
            "margen/SVG2.idl",
            "margen/SVGFetchAttributes.idl",
            "margen/SVGPathData.idl",
        ],
    },
    GroupInfo {
        name: "cssom",
        crate_name: "cssstyle",
        title: "CSSOM: style declarations, style sheets, rules, media lists, media query lists, the CSS namespace",
        files: &[
            "dom/DocumentOrShadowRoot+CSSOM.idl",
            "dom/cssom/CSSConditionRule.idl",
            "dom/cssom/CSSContainerRule.idl",
            "dom/cssom/CSSCounterStyleRule.idl",
            "dom/cssom/CSSFontFaceDescriptors.idl",
            "dom/cssom/CSSFontFaceRule.idl",
            "dom/cssom/CSSFontFeatureValuesRule.idl",
            "dom/cssom/CSSFontPaletteValuesRule.idl",
            "dom/cssom/CSSFunctionDeclarations.idl",
            "dom/cssom/CSSFunctionDescriptors.idl",
            "dom/cssom/CSSFunctionRule.idl",
            "dom/cssom/CSSGroupingRule.idl",
            "dom/cssom/CSSImportRule.idl",
            "dom/cssom/CSSKeyframeRule.idl",
            "dom/cssom/CSSKeyframesRule.idl",
            "dom/cssom/CSSLayerBlockRule.idl",
            "dom/cssom/CSSLayerStatementRule.idl",
            "dom/cssom/CSSMediaRule.idl",
            "dom/cssom/CSSNamespaceRule.idl",
            "dom/cssom/CSSNestedDeclarations.idl",
            "dom/cssom/CSSPageDescriptors.idl",
            "dom/cssom/CSSPageRule.idl",
            "dom/cssom/CSSPositionTryDescriptors.idl",
            "dom/cssom/CSSPositionTryRule.idl",
            "dom/cssom/CSSPropertyRule.idl",
            "dom/cssom/CSSRule.idl",
            "dom/cssom/CSSRuleList.idl",
            "dom/cssom/CSSScopeRule.idl",
            "dom/cssom/CSSStartingStyleRule.idl",
            "dom/cssom/CSSStyleDeclaration.idl",
            "dom/cssom/CSSStyleProperties.idl",
            "dom/cssom/CSSStyleRule.idl",
            "dom/cssom/CSSStyleSheet.idl",
            "dom/cssom/CSSSupportsRule.idl",
            "dom/cssom/CSSViewTransitionRule.idl",
            "dom/cssom/DOMCSSCustomPropertyDescriptor.idl",
            "dom/cssom/DOMCSSNamespace+CSSPropertiesandValues.idl",
            "dom/cssom/DOMCSSNamespace.idl",
            "dom/cssom/ElementCSSInlineStyle.idl",
            "dom/cssom/LinkStyle.idl",
            "dom/cssom/MediaList.idl",
            "dom/cssom/MediaQueryListEvent.idl",
            "dom/cssom/StyleSheet.idl",
            "dom/cssom/StyleSheetList.idl",
            "style/query/MediaQueryList.idl",
        ],
    },
    GroupInfo {
        name: "web_animations",
        crate_name: "animtimeline",
        title: "Web Animations: animations, effects, timelines, CSS animations and transitions",
        files: &[
            "animation/Animatable.idl",
            "animation/AnimationEffect.idl",
            "animation/AnimationPlaybackEvent.idl",
            "animation/AnimationPlaybackEventInit.idl",
            "animation/AnimationTimeline.idl",
            "animation/CSSAnimation.idl",
            "animation/CSSAnimationEvent.idl",
            "animation/CSSTransition.idl",
            "animation/CSSTransitionEvent.idl",
            "animation/CompositeOperationOrAuto.idl",
            "animation/ComputedEffectTiming.idl",
            "animation/DocumentOrShadowRoot+WebAnimations.idl",
            "animation/Document+WebAnimations.idl",
            "animation/DocumentTimeline.idl",
            "animation/DocumentTimelineOptions.idl",
            "animation/EffectTiming.idl",
            "animation/FillMode.idl",
            "animation/GetAnimationsOptions.idl",
            "animation/GlobalEventHandlers+CSSAnimations.idl",
            "animation/GlobalEventHandlers+CSSTransitions.idl",
            "animation/KeyframeAnimationOptions.idl",
            "animation/KeyframeEffect.idl",
            "animation/KeyframeEffectOptions.idl",
            "animation/OptionalEffectTiming.idl",
            "animation/PlaybackDirection.idl",
            "animation/ScrollTimeline.idl",
            "animation/ScrollTimelineOptions.idl",
            "animation/TimelineRangeOffset.idl",
            "animation/ViewTimeline.idl",
            "animation/ViewTimelineOptions.idl",
            "animation/WebAnimation.idl",
            "platform/animation/CompositeOperation.idl",
            "platform/animation/IterationCompositeOperation.idl",
            "platform/animation/ScrollAxis.idl",
            "margen/WebAnimations.idl",
        ],
    },
    GroupInfo {
        name: "cssom_view",
        crate_name: "boxlayout",
        title: "CSSOM View and Geometry: DOMRect, DOMPoint, DOMQuad, DOMMatrix, element geometry and scrolling",
        files: &[
            "dom/CaretPosition.idl",
            "dom/CaretPositionFromPointOptions.idl",
            "dom/CheckVisibilityOptions.idl",
            "dom/DOMPoint.idl",
            "dom/DOMPointInit.idl",
            "dom/DOMPointReadOnly.idl",
            "dom/DOMQuad.idl",
            "dom/DOMQuadInit.idl",
            "dom/DOMRect.idl",
            "dom/DOMRectInit.idl",
            "dom/DOMRectList.idl",
            "dom/DOMRectReadOnly.idl",
            "dom/Document+CSSOMView.idl",
            "dom/Document+CaretPositionFromPoint.idl",
            "dom/Element+CSSOMView.idl",
            "dom/Range+CSSOMView.idl",
            "dom/cssom/DOMMatrix.idl",
            "dom/cssom/DOMMatrix2DInit.idl",
            "dom/cssom/DOMMatrixInit.idl",
            "dom/cssom/DOMMatrixReadOnly.idl",
            "html/HTMLElement+CSSOMView.idl",
            "html/HTMLImageElement+CSSOMView.idl",
            "page/ScrollBehavior.idl",
            "page/ScrollIntoViewOptions.idl",
            "page/ScrollLogicalPosition.idl",
            "page/ScrollOptions.idl",
            "page/ScrollToOptions.idl",
        ],
    },
    GroupInfo {
        name: "ui_events",
        crate_name: "pagerun",
        title: "The UI Events that carry data to transfer: input and clipboard events",
        files: &[
            "dom/ClipboardEvent.idl",
            "dom/InputEvent.idl",
        ],
    },
    GroupInfo {
        name: "pointer_events",
        crate_name: "pagerun",
        title: "Pointer Events: PointerEvent and pointer capture",
        files: &["dom/Element+PointerEvents.idl", "dom/GlobalEventHandlers+PointerEvents.idl", "dom/PointerEvent.idl"],
    },
    GroupInfo {
        name: "drag_drop",
        crate_name: "pagerun",
        title: "Drag and drop: DragEvent and DataTransfer",
        files: &["dom/DataTransfer.idl", "dom/DataTransferItem.idl", "dom/DataTransferItemList.idl", "dom/DragEvent.idl"],
    },
    GroupInfo {
        name: "selection",
        crate_name: "pagerun",
        title: "Selection API",
        files: &["dom/Document+Selection.idl", "dom/GlobalEventHandlers+Selection.idl", "page/DOMSelection.idl", "page/GetComposedRangesOptions.idl"],
    },
    GroupInfo {
        name: "resize_observer",
        crate_name: "pagerun",
        title: "Resize Observer",
        files: &[
            "page/ResizeObserver.idl",
            "page/ResizeObserverBoxOptions.idl",
            "page/ResizeObserverCallback.idl",
            "page/ResizeObserverEntry.idl",
            "page/ResizeObserverOptions.idl",
            "page/ResizeObserverSize.idl",
        ],
    },
    GroupInfo {
        name: "intersection_observer",
        crate_name: "pagerun",
        title: "Intersection Observer",
        files: &["page/IntersectionObserver.idl", "page/IntersectionObserverCallback.idl", "page/IntersectionObserverEntry.idl"],
    },
];

pub const RUNTIME: Group = Group(0);

/// The crates that compile the glue of their groups, with their directory below the repository root. Each keeps the
/// generated files of its groups in its own `webapi/` directory, so that the C++ it compiles is its own file (one owner
/// per file, docs/ARCHITECTURE.md). A group whose crate is not listed (it does not exist yet, or does not compile the
/// glue yet) is written to [`UNWIRED_DIR`]; moving a group into its crate is adding the crate here and regenerating.
pub const WIRED_CRATES: &[(&str, &str)] = &[
    ("domtree", "crates/domtree"),
    ("markdom", "crates/markdom"),
    ("svgdom", "crates/svgdom"),
    ("cssstyle", "crates/cssstyle"),
    ("animtimeline", "crates/animtimeline"),
    ("boxlayout", "crates/boxlayout"),
];

/// Where the files of groups whose crate does not compile them yet are written, below the repository root.
pub const UNWIRED_DIR: &str = "crates/internal/margen-bindgen/generated";

/// Where the C++ layer is written, below the repository root: the `margen` crate, which links every wired group into
/// one library and ships the one header that wraps them all (`margen/web.hpp`, see `emit_hpp.rs`).
pub const CPP_DIR: &str = "crates/margen/webapi";

/// Where the Python package's and the JavaScript package's generated modules are written, below the repository root. The
/// directories hold hand-written files too (the runtime layers).
pub const PYTHON_DIR: &str = "bindings/python/src/margen";
pub const JS_DIR: &str = "bindings/js/lib";
/// Where the generated parts of the Python package's compiled module are written, beside the C file that includes them.
pub const PYTHON_NATIVE_DIR: &str = "bindings/python/native";

/// The directory, below the repository root, that holds the generated files of `g`: `<crate>/webapi` for a wired crate,
/// [`UNWIRED_DIR`] otherwise.
pub fn output_dir(g: Group) -> String {
    let crate_name = info(g).crate_name;
    match WIRED_CRATES.iter().find(|(name, _)| *name == crate_name) {
        Some((_, dir)) => format!("{dir}/webapi"),
        None => UNWIRED_DIR.to_string(),
    }
}

/// The groups whose C functions a crate compiles (their files are written to a crate, not to [`UNWIRED_DIR`]): what
/// `libmargen` exports, and so what the C++, Python and JavaScript layers wrap.
pub fn wired() -> Vec<Group> {
    all().filter(|g| *g != RUNTIME && output_dir(*g) != UNWIRED_DIR).collect()
}

/// Every directory that [`output_path`] writes into, sorted.
pub fn output_dirs() -> Vec<String> {
    let mut dirs: Vec<String> = all().map(output_dir).collect();
    dirs.push(UNWIRED_DIR.to_string());
    dirs.push(CPP_DIR.to_string());
    dirs.sort();
    dirs.dedup();
    dirs
}

/// Where a generated file is written, below the repository root. `name` is the file's name in the generator's output
/// ([`crate::Output::files`]): `margen/<group>.h` (the C header), `glue/<group>.cpp` (the C++ that implements it),
/// `glue/glue/<group>.h` (its C++ conversions, which the groups above include as `glue/<group>.h`) and `rust/<group>.rs`,
/// plus the shared runtime files (`margen/common.h`, `glue/MargenGlue.h`, `glue/runtime.cpp`, `rust/runtime.rs`), which
/// belong to the runtime group's crate. In the directory of a group each file keeps its name, except that the
/// conversions header sits next to the C++ file (`glue/<group>.h`), so one include root, the directory itself, serves
/// both `margen/...` and `glue/...` includes. `rust/mod.rs`, the module tree of all groups that the tests compile, stays
/// in [`UNWIRED_DIR`]. The C++ layer (`cpp/web.hpp`, `cpp/web_runtime.hpp`) goes to [`CPP_DIR`]`/margen`.
pub fn output_path(name: &str) -> String {
    let (dir, rest) = name.split_once('/').unwrap_or(("", name));
    match dir {
        "cpp" => return format!("{CPP_DIR}/margen/{rest}"),
        "api" => return format!("{CPP_DIR}/{rest}"),
        "python" => return format!("{PYTHON_DIR}/{rest}"),
        "js" => return format!("{JS_DIR}/{rest}"),
        "python-native" => return format!("{PYTHON_NATIVE_DIR}/{rest}"),
        _ => {}
    }
    let file = rest.strip_prefix("glue/").unwrap_or(rest);
    let stem = file.rsplit_once('.').map_or(file, |(stem, _)| stem);
    let group = match stem {
        "common" | "MargenGlue" => Some(RUNTIME),
        _ => by_name(stem),
    };
    let base = match group {
        Some(g) => output_dir(g),
        None => UNWIRED_DIR.to_string(),
    };
    format!("{base}/{dir}/{file}")
}

pub fn info(g: Group) -> &'static GroupInfo {
    &GROUPS[g.0]
}

/// The group of an IDL file, or `None` if the file is outside the bound set.
pub fn group_of_file(path: &str) -> Option<Group> {
    GROUPS.iter().position(|g| g.files.contains(&path)).map(Group)
}

pub fn by_name(name: &str) -> Option<Group> {
    GROUPS.iter().position(|g| g.name == name).map(Group)
}

pub fn all() -> impl Iterator<Item = Group> {
    (0..GROUPS.len()).map(Group)
}
