set_property(DIRECTORY . PROPERTY FOLDER "WebCore")

include(Headers.cmake)
include(WebCoreMacros.cmake)

add_subdirectory(PAL/pal)

list(APPEND WebCore_UNIFIED_SOURCE_LIST_FILES
    "Sources.txt"
)

set(WebCore_PRIVATE_INCLUDE_DIRECTORIES
    "${CMAKE_BINARY_DIR}"
    "${WebCore_PRIVATE_FRAMEWORK_HEADERS_DIR}"
    "${WebCore_DERIVED_SOURCES_DIR}"
    "${WEBCORE_DIR}"
    "${WEBCORE_DIR}/accessibility"
    "${WEBCORE_DIR}/accessibility/isolatedtree"
    "${WEBCORE_DIR}/animation"
    "${WEBCORE_DIR}/automation"
    "${WEBCORE_DIR}/bindings"
    "${WEBCORE_DIR}/bindings/js"
    "${WEBCORE_DIR}/bridge"
    "${WEBCORE_DIR}/contentextensions"
    "${WEBCORE_DIR}/crypto"
    "${WEBCORE_DIR}/css"
    "${WEBCORE_DIR}/css/calc"
    "${WEBCORE_DIR}/css/deprecated-cssom"
    "${WEBCORE_DIR}/css/parser"
    "${WEBCORE_DIR}/css/query"
    "${WEBCORE_DIR}/css/typedom"
    "${WEBCORE_DIR}/css/typedom/color"
    "${WEBCORE_DIR}/css/typedom/numeric"
    "${WEBCORE_DIR}/css/typedom/transform"
    "${WEBCORE_DIR}/css/values"
    "${WEBCORE_DIR}/css/values/backgrounds"
    "${WEBCORE_DIR}/css/values/borders"
    "${WEBCORE_DIR}/css/values/color"
    "${WEBCORE_DIR}/css/values/color-adjust"
    "${WEBCORE_DIR}/css/values/content"
    "${WEBCORE_DIR}/css/values/counter-styles"
    "${WEBCORE_DIR}/css/values/easing"
    "${WEBCORE_DIR}/css/values/filter-effects"
    "${WEBCORE_DIR}/css/values/fonts"
    "${WEBCORE_DIR}/css/values/grid"
    "${WEBCORE_DIR}/css/values/images"
    "${WEBCORE_DIR}/css/values/masking"
    "${WEBCORE_DIR}/css/values/motion"
    "${WEBCORE_DIR}/css/values/non-standard"
    "${WEBCORE_DIR}/css/values/primitives"
    "${WEBCORE_DIR}/css/values/shapes"
    "${WEBCORE_DIR}/css/values/text-decoration"
    "${WEBCORE_DIR}/cssjit"
    "${WEBCORE_DIR}/dom"
    "${WEBCORE_DIR}/dom/messageports"
    "${WEBCORE_DIR}/domjit"
    "${WEBCORE_DIR}/editing"
    "${WEBCORE_DIR}/fileapi"
    "${WEBCORE_DIR}/history"
    "${WEBCORE_DIR}/html"
    "${WEBCORE_DIR}/html/canvas"
    "${WEBCORE_DIR}/html/closewatcher"
    "${WEBCORE_DIR}/html/forms"
    "${WEBCORE_DIR}/html/parser"
    "${WEBCORE_DIR}/html/shadow"
    "${WEBCORE_DIR}/html/track"
    "${WEBCORE_DIR}/inspector"
    "${WEBCORE_DIR}/layout"
    "${WEBCORE_DIR}/layout/formattingContexts"
    "${WEBCORE_DIR}/layout/formattingContexts/block"
    "${WEBCORE_DIR}/layout/formattingContexts/block/tablewrapper"
    "${WEBCORE_DIR}/layout/formattingContexts/flex"
    "${WEBCORE_DIR}/layout/formattingContexts/grid"
    "${WEBCORE_DIR}/layout/floats"
    "${WEBCORE_DIR}/layout/formattingContexts/inline"
    "${WEBCORE_DIR}/layout/formattingContexts/inline/display"
    "${WEBCORE_DIR}/layout/formattingContexts/inline/invalidation"
    "${WEBCORE_DIR}/layout/formattingContexts/inline/ruby"
    "${WEBCORE_DIR}/layout/formattingContexts/inline/text"
    "${WEBCORE_DIR}/layout/integration"
    "${WEBCORE_DIR}/layout/integration/flex"
    "${WEBCORE_DIR}/layout/integration/grid"
    "${WEBCORE_DIR}/layout/integration/inline"
    "${WEBCORE_DIR}/layout/layouttree"
    "${WEBCORE_DIR}/layout/formattingContexts/table"
    "${WEBCORE_DIR}/loader"
    "${WEBCORE_DIR}/loader/archive"
    "${WEBCORE_DIR}/loader/archive/mhtml"
    "${WEBCORE_DIR}/loader/cache"
    "${WEBCORE_DIR}/loader/icon"
    "${WEBCORE_DIR}/mathml"
    "${WEBCORE_DIR}/page"
    "${WEBCORE_DIR}/page/csp"
    "${WEBCORE_DIR}/page/scrolling"
    "${WEBCORE_DIR}/page/text-extraction"
    "${WEBCORE_DIR}/platform"
    "${WEBCORE_DIR}/platform/animation"
    "${WEBCORE_DIR}/platform/animation/values"
    "${WEBCORE_DIR}/platform/animation/values/paths"
    "${WEBCORE_DIR}/platform/animation/values/shapes"
    "${WEBCORE_DIR}/platform/audio"
    "${WEBCORE_DIR}/platform/encryptedmedia"
    "${WEBCORE_DIR}/platform/gamepad"
    "${WEBCORE_DIR}/platform/graphics"
    "${WEBCORE_DIR}/platform/graphics/cpu/arm"
    "${WEBCORE_DIR}/platform/graphics/cpu/arm/filters"
    "${WEBCORE_DIR}/platform/graphics/displaylists"
    "${WEBCORE_DIR}/platform/graphics/filters"
    "${WEBCORE_DIR}/platform/graphics/filters/software"
    "${WEBCORE_DIR}/platform/graphics/controls"
    "${WEBCORE_DIR}/platform/graphics/iso"
    "${WEBCORE_DIR}/platform/graphics/opentype"
    "${WEBCORE_DIR}/platform/graphics/transforms"
    "${WEBCORE_DIR}/platform/mediacapabilities"
    "${WEBCORE_DIR}/platform/mediarecorder"
    "${WEBCORE_DIR}/platform/mediastream"
    "${WEBCORE_DIR}/platform/mediarecorder"
    "${WEBCORE_DIR}/platform/mock"
    "${WEBCORE_DIR}/platform/network"
    "${WEBCORE_DIR}/platform/sql"
    "${WEBCORE_DIR}/platform/text"
    "${WEBCORE_DIR}/platform/xr"
    "${WEBCORE_DIR}/plugins"
    "${WEBCORE_DIR}/rendering"
    "${WEBCORE_DIR}/rendering/line"
    "${WEBCORE_DIR}/rendering/mathml"
    "${WEBCORE_DIR}/rendering/shapes"
    "${WEBCORE_DIR}/rendering/style"
    "${WEBCORE_DIR}/rendering/svg"
    "${WEBCORE_DIR}/rendering/svg/legacy"
    "${WEBCORE_DIR}/rendering/updating"
    "${WEBCORE_DIR}/replay"
    "${WEBCORE_DIR}/storage"
    "${WEBCORE_DIR}/style"
    "${WEBCORE_DIR}/style/calc"
    "${WEBCORE_DIR}/style/computed"
    "${WEBCORE_DIR}/style/computed/data"
    "${WEBCORE_DIR}/style/values"
    "${WEBCORE_DIR}/style/values/align"
    "${WEBCORE_DIR}/style/values/anchor-position"
    "${WEBCORE_DIR}/style/values/animations"
    "${WEBCORE_DIR}/style/values/backgrounds"
    "${WEBCORE_DIR}/style/values/borders"
    "${WEBCORE_DIR}/style/values/box"
    "${WEBCORE_DIR}/style/values/break"
    "${WEBCORE_DIR}/style/values/color-adjust"
    "${WEBCORE_DIR}/style/values/color"
    "${WEBCORE_DIR}/style/values/contain"
    "${WEBCORE_DIR}/style/values/content"
    "${WEBCORE_DIR}/style/values/counter-styles"
    "${WEBCORE_DIR}/style/values/css2"
    "${WEBCORE_DIR}/style/values/display"
    "${WEBCORE_DIR}/style/values/easing"
    "${WEBCORE_DIR}/style/values/fill-stroke"
    "${WEBCORE_DIR}/style/values/filter-effects"
    "${WEBCORE_DIR}/style/values/flexbox"
    "${WEBCORE_DIR}/style/values/fonts"
    "${WEBCORE_DIR}/style/values/grid"
    "${WEBCORE_DIR}/style/values/images"
    "${WEBCORE_DIR}/style/values/images/kinds"
    "${WEBCORE_DIR}/style/values/inline"
    "${WEBCORE_DIR}/style/values/line-grid"
    "${WEBCORE_DIR}/style/values/lists"
    "${WEBCORE_DIR}/style/values/masking"
    "${WEBCORE_DIR}/style/values/math"
    "${WEBCORE_DIR}/style/values/motion"
    "${WEBCORE_DIR}/style/values/multicol"
    "${WEBCORE_DIR}/style/values/non-standard"
    "${WEBCORE_DIR}/style/values/outline"
    "${WEBCORE_DIR}/style/values/overflow"
    "${WEBCORE_DIR}/style/values/page"
    "${WEBCORE_DIR}/style/values/pointerevents"
    "${WEBCORE_DIR}/style/values/position"
    "${WEBCORE_DIR}/style/values/primitives"
    "${WEBCORE_DIR}/style/values/rhythm"
    "${WEBCORE_DIR}/style/values/scroll-animations"
    "${WEBCORE_DIR}/style/values/scroll-snap"
    "${WEBCORE_DIR}/style/values/scrollbars"
    "${WEBCORE_DIR}/style/values/shapes"
    "${WEBCORE_DIR}/style/values/size-adjust"
    "${WEBCORE_DIR}/style/values/sizing"
    "${WEBCORE_DIR}/style/values/speech"
    "${WEBCORE_DIR}/style/values/svg"
    "${WEBCORE_DIR}/style/values/text"
    "${WEBCORE_DIR}/style/values/text-decoration"
    "${WEBCORE_DIR}/style/values/transforms"
    "${WEBCORE_DIR}/style/values/transforms/functions"
    "${WEBCORE_DIR}/style/values/transitions"
    "${WEBCORE_DIR}/style/values/ui"
    "${WEBCORE_DIR}/style/values/view-transitions"
    "${WEBCORE_DIR}/style/values/viewport"
    "${WEBCORE_DIR}/style/values/will-change"
    "${WEBCORE_DIR}/svg"
    "${WEBCORE_DIR}/svg/animation"
    "${WEBCORE_DIR}/svg/graphics"
    "${WEBCORE_DIR}/svg/graphics/filters"
    "${WEBCORE_DIR}/svg/properties"
    "${WEBCORE_DIR}/testing"
    "${WEBCORE_DIR}/websockets"
    "${WEBCORE_DIR}/workers"
    "${WEBCORE_DIR}/worklets"
    "${WEBCORE_DIR}/xml"
    "${WEBCORE_DIR}/xml/parser"
)

set(WebCore_IDL_INCLUDES
    css
    dom
    fileapi
    html
    inspector
    loader
    page
    plugins
    storage
    svg
    workers
    xml


    bindings/js

    css/typedom

    css/typedom/color
    css/typedom/numeric
    css/typedom/transform

    html/canvas
    html/closewatcher
    html/shadow
    html/track

    loader/appcache
)

set(WebCore_NON_SVG_IDL_FILES













    Modules/highlight/Highlight.idl
    Modules/highlight/HighlightRegistry.idl

































    animation/AnimationEffect.idl
    animation/AnimationFrameRatePreset.idl
    animation/AnimationPlaybackEvent.idl
    animation/AnimationPlaybackEventInit.idl
    animation/AnimationTimeline.idl
    animation/CSSAnimation.idl
    animation/CSSAnimationEvent.idl
    animation/CSSTransition.idl
    animation/CSSTransitionEvent.idl
    animation/CompositeOperation.idl
    animation/CompositeOperationOrAuto.idl
    animation/ComputedEffectTiming.idl
    animation/CustomAnimationOptions.idl
    animation/CustomEffect.idl
    animation/CustomEffectCallback.idl
    animation/DocumentTimeline.idl
    animation/DocumentTimelineOptions.idl
    animation/EffectTiming.idl
    animation/FillMode.idl
    animation/GetAnimationsOptions.idl
    animation/IterationCompositeOperation.idl
    animation/KeyframeAnimationOptions.idl
    animation/KeyframeEffect.idl
    animation/KeyframeEffectOptions.idl
    animation/OptionalEffectTiming.idl
    animation/PlaybackDirection.idl
    animation/ScrollAxis.idl
    animation/ScrollTimeline.idl
    animation/ScrollTimelineOptions.idl
    animation/TimelineRangeOffset.idl
    animation/ViewTimeline.idl
    animation/ViewTimelineOptions.idl
    animation/WebAnimation.idl




    css/CSSConditionRule.idl
    css/CSSContainerRule.idl
    css/CSSCounterStyleRule.idl
    css/CSSFontFaceDescriptors.idl
    css/CSSFontFaceRule.idl
    css/CSSFontFeatureValuesRule.idl
    css/CSSFontPaletteValuesRule.idl
    css/CSSFunctionDeclarations.idl
    css/CSSFunctionDescriptors.idl
    css/CSSFunctionRule.idl
    css/CSSGroupingRule.idl
    css/CSSImportRule.idl
    css/CSSKeyframeRule.idl
    css/CSSKeyframesRule.idl
    css/CSSLayerBlockRule.idl
    css/CSSLayerStatementRule.idl
    css/CSSMediaRule.idl
    css/CSSNamespaceRule.idl
    css/CSSNestedDeclarations.idl
    css/CSSPageDescriptors.idl
    css/CSSPageRule.idl
    css/CSSPaintCallback.idl
    css/CSSPaintSize.idl
    css/CSSPositionTryDescriptors.idl
    css/CSSPositionTryRule.idl
    css/CSSPropertyRule.idl
    css/CSSRule.idl
    css/CSSRuleList.idl
    css/CSSScopeRule.idl
    css/CSSStartingStyleRule.idl
    css/CSSStyleDeclaration.idl
    css/CSSStyleProperties.idl
    css/CSSStyleRule.idl
    css/CSSStyleSheet.idl
    css/CSSSupportsRule.idl
    css/CSSViewTransitionRule.idl
    css/DOMCSSCustomPropertyDescriptor.idl
    css/DOMCSSNamespace.idl
    css/DOMMatrix.idl
    css/DOMMatrix2DInit.idl
    css/DOMMatrixInit.idl
    css/DOMMatrixReadOnly.idl
    css/FontFace.idl
    css/FontFaceSet.idl
    css/MediaList.idl
    css/MediaQueryList.idl
    css/MediaQueryListEvent.idl
    css/StyleMedia.idl
    css/StyleSheet.idl
    css/StyleSheetList.idl

    css/deprecated-cssom/DeprecatedCSSOMCounter.idl
    css/deprecated-cssom/DeprecatedCSSOMPrimitiveValue.idl
    css/deprecated-cssom/DeprecatedCSSOMRGBColor.idl
    css/deprecated-cssom/DeprecatedCSSOMRect.idl
    css/deprecated-cssom/DeprecatedCSSOMValue.idl
    css/deprecated-cssom/DeprecatedCSSOMValueList.idl

    css/typedom/CSSNumericValue.idl
    css/typedom/CSSOMKeywordValue.idl
    css/typedom/CSSOMVariableReferenceValue.idl
    css/typedom/CSSStyleImageValue.idl
    css/typedom/CSSStyleValue.idl
    css/typedom/CSSUnitValue.idl
    css/typedom/CSSUnparsedValue.idl
    css/typedom/StylePropertyMap.idl
    css/typedom/StylePropertyMapReadOnly.idl

    css/typedom/color/CSSHSL.idl
    css/typedom/color/CSSHWB.idl
    css/typedom/color/CSSLCH.idl
    css/typedom/color/CSSLab.idl
    css/typedom/color/CSSOKLCH.idl
    css/typedom/color/CSSOKLab.idl
    css/typedom/color/CSSOMColor.idl
    css/typedom/color/CSSOMColorValue.idl
    css/typedom/color/CSSRGB.idl

    css/typedom/numeric/CSSMathClamp.idl
    css/typedom/numeric/CSSMathInvert.idl
    css/typedom/numeric/CSSMathMax.idl
    css/typedom/numeric/CSSMathMin.idl
    css/typedom/numeric/CSSMathNegate.idl
    css/typedom/numeric/CSSMathOperator.idl
    css/typedom/numeric/CSSMathProduct.idl
    css/typedom/numeric/CSSMathSum.idl
    css/typedom/numeric/CSSMathValue.idl
    css/typedom/numeric/CSSNumericArray.idl
    css/typedom/numeric/CSSNumericBaseType.idl
    css/typedom/numeric/CSSNumericType.idl

    css/typedom/transform/CSSMatrixComponent.idl
    css/typedom/transform/CSSMatrixComponentOptions.idl
    css/typedom/transform/CSSPerspective.idl
    css/typedom/transform/CSSRotate.idl
    css/typedom/transform/CSSScale.idl
    css/typedom/transform/CSSSkew.idl
    css/typedom/transform/CSSSkewX.idl
    css/typedom/transform/CSSSkewY.idl
    css/typedom/transform/CSSTransformComponent.idl
    css/typedom/transform/CSSTransformValue.idl
    css/typedom/transform/CSSTranslate.idl

    dom/AbortAlgorithm.idl
    dom/AbortController.idl
    dom/AbortSignal.idl
    dom/AbstractRange.idl
    dom/AddEventListenerOptions.idl
    dom/AriaNotifyOptions.idl
    dom/Attr.idl
    dom/BeforeUnloadEvent.idl
    dom/BroadcastChannel.idl
    dom/CDATASection.idl
    dom/CaretPosition.idl
    dom/CaretPositionFromPointOptions.idl
    dom/CharacterData.idl
    dom/CheckVisibilityOptions.idl
    dom/ClipboardEvent.idl
    dom/CommandEvent.idl
    dom/Comment.idl
    dom/CompositionEvent.idl
    dom/ContentVisibilityAutoStateChangeEvent.idl
    dom/CreateHTMLCallback.idl
    dom/CreateScriptCallback.idl
    dom/CreateScriptURLCallback.idl
    dom/CustomElementRegistry.idl
    dom/CustomEvent.idl
    dom/CustomStateSet.idl
    dom/DOMException.idl
    dom/DOMImplementation.idl
    dom/DOMPoint.idl
    dom/DOMPointInit.idl
    dom/DOMPointReadOnly.idl
    dom/DOMQuad.idl
    dom/DOMQuadInit.idl
    dom/DOMRect.idl
    dom/DOMRectInit.idl
    dom/DOMRectList.idl
    dom/DOMRectReadOnly.idl
    dom/DOMStringList.idl
    dom/DOMStringMap.idl
    dom/DataTransfer.idl
    dom/DataTransferItem.idl
    dom/DataTransferItemList.idl
    dom/DeviceMotionEvent.idl
    dom/DeviceOrientationEvent.idl
    dom/DeviceOrientationOrMotionPermissionState.idl
    dom/Document.idl
    dom/DocumentFragment.idl
    dom/DocumentType.idl
    dom/DragEvent.idl
    dom/Element.idl
    dom/ElementCreationOptions.idl
    dom/ElementInternals.idl
    dom/ErrorEvent.idl
    dom/Event.idl
    dom/EventInit.idl
    dom/EventListenerOptions.idl
    dom/EventModifierInit.idl
    dom/EventTarget.idl
    dom/FocusEvent.idl
    dom/FocusOptions.idl
    dom/FormDataEvent.idl
    dom/FullscreenOptions.idl
    dom/GetHTMLOptions.idl
    dom/HashChangeEvent.idl
    dom/IdleDeadline.idl
    dom/IdleRequestCallback.idl
    dom/IdleRequestOptions.idl
    dom/ImportNodeOptions.idl
    dom/InputEvent.idl
    dom/KeyboardEvent.idl
    dom/MapperCallback.idl
    dom/MessageChannel.idl
    dom/MessageEvent.idl
    dom/MessagePort.idl
    dom/MouseEvent.idl
    dom/MouseEventInit.idl
    dom/MutationCallback.idl
    dom/MutationEvent.idl
    dom/MutationObserver.idl
    dom/MutationRecord.idl
    dom/NamedNodeMap.idl
    dom/Node.idl
    dom/NodeFilter.idl
    dom/NodeIterator.idl
    dom/NodeList.idl
    dom/Observable.idl
    dom/ObservableInspector.idl
    dom/ObservableInspectorAbortCallback.idl
    dom/PageRevealEvent.idl
    dom/PageSwapEvent.idl
    dom/PageTransitionEvent.idl
    dom/PointerEvent.idl
    dom/PointerLockOptions.idl
    dom/PopStateEvent.idl
    dom/PredicateCallback.idl
    dom/ProcessingInstruction.idl
    dom/ProgressEvent.idl
    dom/PromiseRejectionEvent.idl
    dom/Range.idl
    dom/ReducerCallback.idl
    dom/RequestAnimationFrameCallback.idl
    dom/SecurityPolicyViolationEvent.idl
    dom/SecurityPolicyViolationEventDisposition.idl
    dom/ShadowRoot.idl
    dom/ShadowRootInit.idl
    dom/ShadowRootMode.idl
    dom/SlotAssignmentMode.idl
    dom/StartViewTransitionOptions.idl
    dom/StaticRange.idl
    dom/StringCallback.idl
    dom/SubscribeOptions.idl
    dom/Subscriber.idl
    dom/SubscriberCallback.idl
    dom/SubscriptionObserver.idl
    dom/SubscriptionObserverCallback.idl
    dom/Text.idl
    dom/TextDecoder.idl
    dom/TextDecoderStream.idl
    dom/TextDecoderStreamDecoder.idl
    dom/TextEncoder.idl
    dom/TextEncoderStream.idl
    dom/TextEncoderStreamEncoder.idl
    dom/TextEvent.idl
    dom/ToggleEvent.idl
    dom/Touch.idl
    dom/TouchEvent.idl
    dom/TouchList.idl
    dom/TreeWalker.idl
    dom/TrustedHTML.idl
    dom/TrustedScript.idl
    dom/TrustedScriptURL.idl
    dom/TrustedTypePolicy.idl
    dom/TrustedTypePolicyFactory.idl
    dom/TrustedTypePolicyOptions.idl
    dom/UIEvent.idl
    dom/UIEventInit.idl
    dom/ValidityStateFlags.idl
    dom/ViewTransition.idl
    dom/ViewTransitionTypeSet.idl
    dom/ViewTransitionUpdateCallback.idl
    dom/VisibilityState.idl
    dom/VisitorCallback.idl
    dom/WheelEvent.idl
    dom/XMLDocument.idl

    fileapi/Blob.idl
    fileapi/BlobCallback.idl
    fileapi/BlobPropertyBag.idl
    fileapi/EndingType.idl
    fileapi/File.idl
    fileapi/FileList.idl

    html/CaptionDisplaySettingsOptions.idl
    html/DOMFormData.idl
    html/DOMTokenList.idl
    html/DOMURL.idl
    html/HTMLAllCollection.idl
    html/HTMLAnchorElement.idl
    html/HTMLAreaElement.idl
    html/HTMLAttachmentElement.idl
    html/HTMLAudioElement.idl
    html/HTMLBRElement.idl
    html/HTMLBaseElement.idl
    html/HTMLBodyElement.idl
    html/HTMLButtonElement.idl
    html/HTMLCollection.idl
    html/HTMLDListElement.idl
    html/HTMLDataElement.idl
    html/HTMLDataListElement.idl
    html/HTMLDetailsElement.idl
    html/HTMLDialogElement.idl
    html/HTMLDirectoryElement.idl
    html/HTMLDivElement.idl
    html/HTMLDocument.idl
    html/HTMLElement.idl
    html/HTMLEmbedElement.idl
    html/HTMLFieldSetElement.idl
    html/HTMLFontElement.idl
    html/HTMLFormControlsCollection.idl
    html/HTMLFormElement.idl
    html/HTMLFrameElement.idl
    html/HTMLFrameSetElement.idl
    html/HTMLHRElement.idl
    html/HTMLHeadElement.idl
    html/HTMLHeadingElement.idl
    html/HTMLHtmlElement.idl
    html/HTMLIFrameElement.idl
    html/HTMLImageElement.idl
    html/HTMLInputElement.idl
    html/HTMLLIElement.idl
    html/HTMLLabelElement.idl
    html/HTMLLegendElement.idl
    html/HTMLLinkElement.idl
    html/HTMLMapElement.idl
    html/HTMLMarqueeElement.idl
    html/HTMLMediaElement.idl
    html/HTMLMenuElement.idl
    html/HTMLMetaElement.idl
    html/HTMLMeterElement.idl
    html/HTMLModElement.idl
    html/HTMLOListElement.idl
    html/HTMLObjectElement.idl
    html/HTMLOptGroupElement.idl
    html/HTMLOptionElement.idl
    html/HTMLOptionsCollection.idl
    html/HTMLOutputElement.idl
    html/HTMLParagraphElement.idl
    html/HTMLParamElement.idl
    html/HTMLPictureElement.idl
    html/HTMLPreElement.idl
    html/HTMLProgressElement.idl
    html/HTMLQuoteElement.idl
    html/HTMLScriptElement.idl
    html/HTMLSelectElement.idl
    html/HTMLSelectedContentElement.idl
    html/HTMLSlotElement.idl
    html/HTMLSourceElement.idl
    html/HTMLSpanElement.idl
    html/HTMLStyleElement.idl
    html/HTMLTableCaptionElement.idl
    html/HTMLTableCellElement.idl
    html/HTMLTableColElement.idl
    html/HTMLTableElement.idl
    html/HTMLTableRowElement.idl
    html/HTMLTableSectionElement.idl
    html/HTMLTemplateElement.idl
    html/HTMLTextAreaElement.idl
    html/HTMLTimeElement.idl
    html/HTMLTitleElement.idl
    html/HTMLTrackElement.idl
    html/HTMLUListElement.idl
    html/HTMLUnknownElement.idl
    html/HTMLVideoElement.idl
    html/ImageBitmap.idl
    html/ImageBitmapOptions.idl
    html/ImageData.idl
    html/ImageDataPixelFormat.idl
    html/ImageDataSettings.idl
    html/MediaController.idl
    html/MediaEncryptedEvent.idl
    html/MediaError.idl
    html/Origin.idl
    html/RadioNodeList.idl
    html/ResolvedCaptionDisplaySettingsOptions.idl
    html/SubmitEvent.idl
    html/TextMetrics.idl
    html/TimeRanges.idl
    html/URLSearchParams.idl
    html/UserActivation.idl
    html/ValidityState.idl
    html/VideoFrameMetadata.idl
    html/VideoFrameRequestCallback.idl
    html/VoidCallback.idl


    html/closewatcher/CloseWatcher.idl



    loader/COEPInheritenceViolationReportBody.idl
    loader/CORPViolationReportBody.idl


    page/BarProp.idl
    page/Crypto.idl
    page/DOMSelection.idl
    page/DOMWindow.idl
    page/EventCounts.idl
    page/EventSource.idl
    page/FragmentDirective.idl
    page/GetComposedRangesOptions.idl
    page/History.idl
    page/IsLoggedIn.idl
    page/IntersectionObserver.idl
    page/IntersectionObserverCallback.idl
    page/IntersectionObserverEntry.idl
    page/LargestContentfulPaint.idl
    page/Location.idl
    page/NavigateEvent.idl
    page/Navigation.idl
    page/NavigationActivation.idl
    page/NavigationCurrentEntryChangeEvent.idl
    page/NavigationDestination.idl
    page/NavigationHistoryEntry.idl
    page/NavigationInterceptHandler.idl
    page/NavigationNavigationType.idl
    page/NavigationTransition.idl
    page/Navigator.idl
    page/NavigatorUABrandVersion.idl
    page/NavigatorUAData.idl
    page/Performance.idl
    page/PerformanceEntry.idl
    page/PerformanceEventTiming.idl
    page/PerformanceMark.idl
    page/PerformanceMarkOptions.idl
    page/PerformanceMeasure.idl
    page/PerformanceMeasureOptions.idl
    page/PerformanceObserver.idl
    page/PerformanceObserverCallback.idl
    page/PerformanceObserverEntryList.idl
    page/PerformanceNavigation.idl
    page/PerformanceNavigationTiming.idl
    page/PerformancePaintTiming.idl
    page/PerformanceResourceTiming.idl
    page/PerformanceServerTiming.idl
    page/PerformanceTiming.idl
    page/ResizeObserver.idl
    page/ResizeObserverBoxOptions.idl
    page/ResizeObserverCallback.idl
    page/ResizeObserverEntry.idl
    page/ResizeObserverOptions.idl
    page/ResizeObserverSize.idl
    page/Screen.idl
    page/ScreenOrientation.idl
    page/ScrollBehavior.idl
    page/ScrollIntoViewOptions.idl
    page/ScrollLogicalPosition.idl
    page/ScrollOptions.idl
    page/ScrollToOptions.idl
    page/ShadowRealmGlobalScope.idl
    page/ShareData.idl
    page/StructuredSerializeOptions.idl
    page/UADataValues.idl
    page/UALowEntropyJSON.idl
    page/UndoItem.idl
    page/UndoManager.idl
    page/VisualViewport.idl
    page/WebKitBuffer.idl
    page/WebKitBufferNamespace.idl
    page/WebKitJSHandle.idl
    page/WebKitNodeSnapshot.idl
    page/WebKitPoint.idl
    page/WindowPostMessageOptions.idl
    page/WorkerNavigator.idl

    page/csp/CSPViolationReportBody.idl








)

set(WebCore_SVG_IDL_FILES
    svg/SVGAElement.idl
    svg/SVGAngle.idl
    svg/SVGAnimateElement.idl
    svg/SVGAnimateMotionElement.idl
    svg/SVGAnimateTransformElement.idl
    svg/SVGAnimatedAngle.idl
    svg/SVGAnimatedBoolean.idl
    svg/SVGAnimatedEnumeration.idl
    svg/SVGAnimatedInteger.idl
    svg/SVGAnimatedLength.idl
    svg/SVGAnimatedLengthList.idl
    svg/SVGAnimatedNumber.idl
    svg/SVGAnimatedNumberList.idl
    svg/SVGAnimatedPreserveAspectRatio.idl
    svg/SVGAnimatedRect.idl
    svg/SVGAnimatedString.idl
    svg/SVGAnimatedTransformList.idl
    svg/SVGAnimationElement.idl
    svg/SVGCircleElement.idl
    svg/SVGClipPathElement.idl
    svg/SVGComponentTransferFunctionElement.idl
    svg/SVGDefsElement.idl
    svg/SVGDescElement.idl
    svg/SVGElement.idl
    svg/SVGEllipseElement.idl
    svg/SVGFEBlendElement.idl
    svg/SVGFEColorMatrixElement.idl
    svg/SVGFEComponentTransferElement.idl
    svg/SVGFECompositeElement.idl
    svg/SVGFEConvolveMatrixElement.idl
    svg/SVGFEDiffuseLightingElement.idl
    svg/SVGFEDisplacementMapElement.idl
    svg/SVGFEDistantLightElement.idl
    svg/SVGFEDropShadowElement.idl
    svg/SVGFEFloodElement.idl
    svg/SVGFEFuncAElement.idl
    svg/SVGFEFuncBElement.idl
    svg/SVGFEFuncGElement.idl
    svg/SVGFEFuncRElement.idl
    svg/SVGFEGaussianBlurElement.idl
    svg/SVGFEImageElement.idl
    svg/SVGFEMergeElement.idl
    svg/SVGFEMergeNodeElement.idl
    svg/SVGFEMorphologyElement.idl
    svg/SVGFEOffsetElement.idl
    svg/SVGFEPointLightElement.idl
    svg/SVGFESpecularLightingElement.idl
    svg/SVGFESpotLightElement.idl
    svg/SVGFETileElement.idl
    svg/SVGFETurbulenceElement.idl
    svg/SVGFilterElement.idl
    svg/SVGForeignObjectElement.idl
    svg/SVGGElement.idl
    svg/SVGGeometryElement.idl
    svg/SVGGradientElement.idl
    svg/SVGGraphicsElement.idl
    svg/SVGImageElement.idl
    svg/SVGLength.idl
    svg/SVGLengthList.idl
    svg/SVGLineElement.idl
    svg/SVGLinearGradientElement.idl
    svg/SVGMPathElement.idl
    svg/SVGMarkerElement.idl
    svg/SVGMaskElement.idl
    svg/SVGMatrix.idl
    svg/SVGMetadataElement.idl
    svg/SVGNumber.idl
    svg/SVGNumberList.idl
    svg/SVGPathElement.idl
    svg/SVGPathSeg.idl
    svg/SVGPathSegArcAbs.idl
    svg/SVGPathSegArcRel.idl
    svg/SVGPathSegClosePath.idl
    svg/SVGPathSegCurvetoCubicAbs.idl
    svg/SVGPathSegCurvetoCubicRel.idl
    svg/SVGPathSegCurvetoCubicSmoothAbs.idl
    svg/SVGPathSegCurvetoCubicSmoothRel.idl
    svg/SVGPathSegCurvetoQuadraticAbs.idl
    svg/SVGPathSegCurvetoQuadraticRel.idl
    svg/SVGPathSegCurvetoQuadraticSmoothAbs.idl
    svg/SVGPathSegCurvetoQuadraticSmoothRel.idl
    svg/SVGPathSegLinetoAbs.idl
    svg/SVGPathSegLinetoHorizontalAbs.idl
    svg/SVGPathSegLinetoHorizontalRel.idl
    svg/SVGPathSegLinetoRel.idl
    svg/SVGPathSegLinetoVerticalAbs.idl
    svg/SVGPathSegLinetoVerticalRel.idl
    svg/SVGPathSegList.idl
    svg/SVGPathSegMovetoAbs.idl
    svg/SVGPathSegMovetoRel.idl
    svg/SVGPatternElement.idl
    svg/SVGPoint.idl
    svg/SVGPointList.idl
    svg/SVGPolygonElement.idl
    svg/SVGPolylineElement.idl
    svg/SVGPreserveAspectRatio.idl
    svg/SVGRadialGradientElement.idl
    svg/SVGRect.idl
    svg/SVGRectElement.idl
    svg/SVGSVGElement.idl
    svg/SVGScriptElement.idl
    svg/SVGSetElement.idl
    svg/SVGStopElement.idl
    svg/SVGStringList.idl
    svg/SVGStyleElement.idl
    svg/SVGSwitchElement.idl
    svg/SVGSymbolElement.idl
    svg/SVGTSpanElement.idl
    svg/SVGTextContentElement.idl
    svg/SVGTextElement.idl
    svg/SVGTextPathElement.idl
    svg/SVGTextPositioningElement.idl
    svg/SVGTitleElement.idl
    svg/SVGTransform.idl
    svg/SVGTransformList.idl
    svg/SVGUnitTypes.idl
    svg/SVGUseElement.idl
    svg/SVGViewElement.idl
    svg/SVGViewSpec.idl
)

list(APPEND WebCore_PRIVATE_INCLUDE_DIRECTORIES
)

list(APPEND WebCore_IDL_INCLUDES
)

list(APPEND WebCore_NON_SVG_IDL_FILES
)

if (ENABLE_GAMEPAD)
    list(APPEND WebCore_SOURCES

    )
endif ()

list(APPEND WebCore_NON_SVG_IDL_FILES
)

list(APPEND WebCore_NON_SVG_IDL_FILES

)

set(WebCore_SUPPLEMENTAL_IDL_FILES































    accessibility/AccessibilityRole.idl
    accessibility/AriaAttributes.idl

    animation/Animatable.idl
    animation/AnimationFrameProvider.idl
    animation/Document+WebAnimations.idl
    animation/DocumentOrShadowRoot+WebAnimations.idl
    animation/GlobalEventHandlers+CSSAnimations.idl
    animation/GlobalEventHandlers+CSSTransitions.idl

    css/CSSStyleRule+Typedom.idl
    css/DOMCSSNamespace+CSSNumericFactory.idl
    css/DOMCSSNamespace+CSSPainting.idl
    css/DOMCSSNamespace+CSSPropertiesandValues.idl
    css/ElementCSSInlineStyle+Typedom.idl
    css/ElementCSSInlineStyle.idl
    css/FontFaceSource.idl
    css/LinkStyle.idl

    dom/ChildNode.idl
    dom/Document+CSSOMView.idl
    dom/Document+CaretPositionFromPoint.idl
    dom/Document+Fullscreen.idl
    dom/Document+HTML.idl
    dom/Document+HTMLObsolete.idl
    dom/Document+Immersive.idl
    dom/Document+PageVisibility.idl
    dom/Document+PointerLock.idl
    dom/Document+Selection.idl
    dom/Document+StorageAccess.idl
    dom/Document+Touch.idl
    dom/Document+UndoMananger.idl
    dom/Document+ViewTransition.idl
    dom/DocumentAndElementEventHandlers.idl
    dom/DocumentOrShadowRoot+CSSOM.idl
    dom/DocumentOrShadowRoot+Fullscreen.idl
    dom/DocumentOrShadowRoot+PointerLock.idl
    dom/DocumentOrShadowRoot.idl
    dom/Element+CSSOMView.idl
    dom/Element+DOMParsing.idl
    dom/Element+Fullscreen.idl
    dom/Element+PointerEvents.idl
    dom/Element+PointerLock.idl
    dom/Element+Typedom.idl
    dom/ElementContentEditable.idl
    dom/GlobalEventHandlers+PointerEvents.idl
    dom/GlobalEventHandlers+Selection.idl
    dom/GlobalEventHandlers.idl
    dom/InnerHTML.idl
    dom/NavigatorMaxTouchPoints.idl
    dom/NonDocumentTypeChildNode.idl
    dom/NonElementParentNode.idl
    dom/ParentNode.idl
    dom/Range+CSSOMView.idl
    dom/Range+DOMParsing.idl
    dom/Slotable.idl
    dom/ViewTransition+Types.idl
    dom/WindowOrWorkerGlobalScope+TrustedTypes.idl

    html/HTMLBodyElement+Compat.idl
    html/HTMLElement+CSSOMView.idl
    html/HTMLHyperlinkElementUtils.idl
    html/HTMLImageElement+CSSOMView.idl
    html/HTMLMediaElement+AudioOutput.idl
    html/HTMLOrSVGOrMathMLElement.idl
    html/HTMLVideoElement+CaptionDisplaySettings.idl
    html/HTMLVideoElement+RequestVideoFrameCallback.idl
    html/HyperlinkElementUtils.idl
    html/PopoverInvokerElement.idl


    page/DOMWindow+CSSOM.idl
    page/DOMWindow+CSSOMView.idl
    page/DOMWindow+Compat.idl
    page/DOMWindow+DeviceMotion.idl
    page/DOMWindow+DeviceOrientation.idl
    page/DOMWindow+RequestIdleCallback.idl
    page/DOMWindow+Selection.idl
    page/DOMWindow+VisualViewport.idl
    page/Navigator+UserActivation.idl
    page/NavigatorCookies.idl
    page/NavigatorGlobalPrivacyControl.idl
    page/NavigatorID.idl
    page/NavigatorLanguage.idl
    page/NavigatorOnLine.idl
    page/NavigatorPlugins.idl
    page/NavigatorServiceWorker.idl
    page/NavigatorShare.idl
    page/NavigatorStorage.idl
    page/NavigatorUA.idl
    page/PaintTimingMixin.idl
    page/Performance+EventCounts.idl
    page/Performance+NavigationTiming.idl
    page/Performance+PerformanceTimeline.idl
    page/Performance+ResourceTiming.idl
    page/Performance+UserTiming.idl
    page/WindowEventHandlers.idl
    page/WindowLocalStorage.idl
    page/WindowOrWorkerGlobalScope+Crypto.idl
    page/WindowOrWorkerGlobalScope+Performance.idl
    page/WindowOrWorkerGlobalScope.idl
    page/WindowSessionStorage.idl

    svg/Document+SVG.idl
    svg/SVGFilterPrimitiveStandardAttributes.idl
    svg/SVGFitToViewBox.idl
    svg/SVGTests.idl
    svg/SVGURIReference.idl
    svg/SVGZoomAndPan.idl



)

# Apple Internal build uses separate touch events IDLs.
if (USE_APPLE_INTERNAL_SDK)
    list(REMOVE_ITEM WebCore_NON_SVG_IDL_FILES
        dom/Touch.idl
        dom/TouchEvent.idl
        dom/TouchList.idl
    )
    list(REMOVE_ITEM WebCore_SUPPLEMENTAL_IDL_FILES
        dom/Document+Touch.idl
    )
    list(APPEND WebCore_NON_SVG_IDL_FILES
        ${WebKitAdditions_HEADERS_DIR}/GestureEvent.idl
        ${WebKitAdditions_HEADERS_DIR}/Touch.idl
        ${WebKitAdditions_HEADERS_DIR}/TouchEvent.idl
        ${WebKitAdditions_HEADERS_DIR}/TouchList.idl
    )
    list(APPEND WebCore_SUPPLEMENTAL_IDL_FILES
        ${WebKitAdditions_FRAMEWORK_HEADERS_DIR}/WebKitAdditions/DocumentTouch.idl
    )
    set(WebCore_UNIFIED_SOURCE_EXCLUDES
        dom/DocumentTouch.cpp
        dom/Touch.cpp
        dom/TouchEvent.cpp
        dom/TouchList.cpp
    )
endif ()

set(WebCore_IDL_FILES
    ${WebCore_NON_SVG_IDL_FILES}
    ${WebCore_SVG_IDL_FILES}
)

set(WebCore_CSS_PROPERTY_NAMES
    ${WEBCORE_DIR}/css/CSSProperties.json
)

set(WebCore_CSS_VALUE_KEYWORDS
    ${WEBCORE_DIR}/css/CSSValueKeywords.in
)

set(WebCore_CSS_PSEUDO_SELECTORS
    ${WEBCORE_DIR}/css/CSSPseudoSelectors.json
)

set(WebCore_USER_AGENT_STYLE_SHEETS
    ${WEBCORE_DIR}/css/counterStyles.css
    ${WEBCORE_DIR}/css/fullscreen.css
    ${WEBCORE_DIR}/css/horizontalFormControls.css
    ${WEBCORE_DIR}/css/html.css
    ${WEBCORE_DIR}/css/htmlSwitchControl.css
    ${WEBCORE_DIR}/css/mathml.css
    ${WEBCORE_DIR}/css/mathmlCoreExtras.css
    ${WEBCORE_DIR}/css/mathmlCoreMathvariant.css
    ${WEBCORE_DIR}/css/mathmlFontSizeMath.css
    ${WEBCORE_DIR}/css/mathmlLegacyFontSizeMath.css
    ${WEBCORE_DIR}/css/popover.css
    ${WEBCORE_DIR}/css/quirks.css
    ${WEBCORE_DIR}/css/svg.css
    ${WEBCORE_DIR}/css/viewTransitions.css
    ${WEBCORE_DIR}/html/shadow/attachmentElementShadow.css
    ${WEBCORE_DIR}/html/shadow/detailsElementShadow.css
    ${WEBCORE_DIR}/html/shadow/imageOverlay.css
    ${WEBCORE_DIR}/html/shadow/meterElementShadow.css
)

set(WebCore_LIBRARIES
    ICU::uc
    LibXml2::LibXml2
    SQLite3::SQLite3
    ZLIB::ZLIB
)
set(WebCore_FRAMEWORKS
    JavaScriptCore
    PAL
    WTF
    bmalloc
)
if (USE_APPLE_INTERNAL_SDK)
    list(APPEND WebCore_FRAMEWORKS WebKitAdditions)
    list(APPEND WebCore_PRIVATE_INCLUDE_DIRECTORIES ${WebKitAdditions_HEADERS_DIR})
endif ()

if (ENABLE_XSLT)
    list(APPEND WebCore_LIBRARIES LibXslt::LibXslt)
endif ()

if (UNIX AND NOT APPLE)
    check_function_exists(shm_open SHM_OPEN_EXISTS)
    if (NOT SHM_OPEN_EXISTS)
        set(CMAKE_REQUIRED_LIBRARIES rt)
        check_function_exists(shm_open SHM_OPEN_REQUIRES_LIBRT)
        if (SHM_OPEN_REQUIRES_LIBRT)
            list(APPEND WebCore_PRIVATE_LIBRARIES rt)
        endif ()
        unset(CMAKE_REQUIRED_LIBRARIES)
    endif ()
endif ()

# For platforms that want to use system-provided OpenGL (ES) / EGL headers,
# these include directories, libraries or definitions need to be
# added before the ANGLE directories.
if (USE_ANGLE_EGL)
    list(APPEND WebCore_LIBRARIES
        ANGLE::EGL
        ANGLE::GLES
    )
elseif (USE_LIBEPOXY)
    list(APPEND WebCore_LIBRARIES Epoxy::Epoxy)
else ()
    list(APPEND WebCore_LIBRARIES OpenGL::GLES)

    list(APPEND WebCore_SYSTEM_INCLUDE_DIRECTORIES
        ${EGL_INCLUDE_DIRS}
    )
    list(APPEND WebCore_LIBRARIES
        ${EGL_LIBRARIES}
    )
    add_definitions(${EGL_DEFINITIONS})
endif ()

set(WebCoreTestSupport_FRAMEWORKS ${WebCore_FRAMEWORKS})
set(WebCoreTestSupport_DEPENDENCIES WebCoreTestSupportBindings)
set(WebCoreTestSupport_PRIVATE_HEADERS

)

if (ENABLE_LEGACY_ENCRYPTED_MEDIA)
    list(APPEND WebCore_SOURCES

    )
    list(APPEND WebCoreTestSupport_SOURCES
    )
endif ()

list(APPEND WebCore_IDL_FILES

    html/WebKitMediaKeyError.idl
)

if (ENABLE_ENCRYPTED_MEDIA)
    list(APPEND WebCore_SOURCES

        html/MediaEncryptedEvent.cpp
    )

    list(APPEND WebCore_PRIVATE_INCLUDE_DIRECTORIES
    )
endif ()

list(APPEND WebCore_CSS_VALUE_KEYWORDS
    ${WEBCORE_DIR}/css/SVGCSSValueKeywords.in
)

if (ENABLE_WEBGL)
    list(APPEND WebCore_SOURCES
    )
endif ()

list(APPEND WebCore_IDL_FILES
)

if (ENABLE_WEBGL)
    list(APPEND WebCore_SOURCES
        platform/graphics/FormatConverter.cpp
    )

    list(APPEND WebCore_PRIVATE_INCLUDE_DIRECTORIES
        ${WEBCORE_DIR}/platform/graphics/angle
    )
    list(APPEND WebCore_SOURCES
    )

    list(APPEND WebCore_PRIVATE_LIBRARIES ANGLE::GLES)
elseif (USE_ANGLE_EGL)
    list(APPEND WebCore_PRIVATE_INCLUDE_DIRECTORIES
        ${WEBCORE_DIR}/platform/graphics/angle
        ${WEBCORE_DIR}/platform/graphics/opengl
    )
endif ()

list(APPEND WebCore_IDL_FILES
    page/UserMessageHandler.idl
    page/UserMessageHandlersNamespace.idl
    page/WebKitNamespace.idl
)

if (ENABLE_USER_MESSAGE_HANDLERS)
    list(APPEND WebCore_SOURCES
        page/UserMessageHandler.cpp
        page/UserMessageHandlerDescriptor.cpp
        page/UserMessageHandlersNamespace.cpp
        page/WebKitNamespace.cpp
    )
endif ()

if (USE_LCMS)
    list(APPEND WebCore_PRIVATE_INCLUDE_DIRECTORIES
        "${WEBCORE_DIR}/platform/graphics/lcms"
    )

    list(APPEND WebCore_PRIVATE_FRAMEWORK_HEADERS
        platform/graphics/lcms/LCMSUniquePtr.h
    )

    list(APPEND WebCore_LIBRARIES LCMS2::LCMS2)
endif ()

if (USE_WOFF2)
    list(APPEND WebCore_LIBRARIES WOFF2::dec)
endif ()

if (USE_XDGMIME)
    list(APPEND WebCore_PRIVATE_INCLUDE_DIRECTORIES "${THIRDPARTY_DIR}/xdgmime/src")
    list(APPEND WebCore_LIBRARIES xdgmime)
endif ()

if (USE_LIBWEBRTC)
    add_definitions(-DWEBRTC_ALLOW_DEPRECATED_NAMESPACES)
    list(APPEND WebCore_SYSTEM_INCLUDE_DIRECTORIES
        "${THIRDPARTY_DIR}/libwebrtc/Source"
        "${THIRDPARTY_DIR}/libwebrtc/Source/webrtc"
        "${THIRDPARTY_DIR}/libwebrtc/Source/third_party/libvpx/source/libvpx"
        "${THIRDPARTY_DIR}/libwebrtc/Source/third_party/abseil-cpp"
    )
    list(APPEND WebCore_PRIVATE_INCLUDE_DIRECTORIES
        "${WEBCORE_DIR}/platform/libwebrtc"
    )
    list(APPEND WebCore_LIBRARIES webrtc)
    list(APPEND WebCore_UNIFIED_SOURCE_LIST_FILES
        "platform/SourcesLibWebRTC.txt"
    )
endif ()

set(WebCoreTestSupport_PRIVATE_INCLUDE_DIRECTORIES
    "${WEBCORE_DIR}/platform/mock"
    "${WEBCORE_DIR}/testing"
    "${WebCore_DERIVED_SOURCES_DIR}"
)

set(WebCoreTestSupport_IDL_INCLUDES
    testing
)

set(WebCoreTestSupport_IDL_FILES
)

list(APPEND WebCoreTestSupport_SOURCES
)

if (ENABLE_WEBXR)
    list(APPEND WebCoreTestSupport_IDL_FILES
    )
    list(APPEND WebCoreTestSupport_SOURCES
    )
endif ()

# Generate process sync data files
add_custom_command(
    OUTPUT ${WebCore_DERIVED_SOURCES_DIR}/DocumentSyncData.cpp ${WebCore_DERIVED_SOURCES_DIR}/DocumentSyncData.h ${WebCore_DERIVED_SOURCES_DIR}/DocumentSyncClient.cpp ${WebCore_DERIVED_SOURCES_DIR}/DocumentSyncClient.h ${WebCore_DERIVED_SOURCES_DIR}/DocumentSyncData.serialization.in
    MAIN_DEPENDENCY ${WEBCORE_DIR}/page/DocumentSyncData.in
    DEPENDS ${WEBCORE_DIR}/Scripts/generate-process-sync-data.py
    COMMAND ${PYTHON_EXECUTABLE} ${WEBCORE_DIR}/Scripts/generate-process-sync-data.py "Document" ${WEBCORE_DIR}/page/DocumentSyncData.in ${WebCore_DERIVED_SOURCES_DIR}
    VERBATIM)
list(APPEND WebCore_SOURCES ${WebCore_DERIVED_SOURCES_DIR}/DocumentSyncData.cpp)
list(APPEND WebCore_SOURCES ${WebCore_DERIVED_SOURCES_DIR}/DocumentSyncData.h)
list(APPEND WebCore_SOURCES ${WebCore_DERIVED_SOURCES_DIR}/DocumentSyncClient.cpp)
list(APPEND WebCore_SOURCES ${WebCore_DERIVED_SOURCES_DIR}/DocumentSyncClient.h)

add_custom_command(
    OUTPUT ${WebCore_DERIVED_SOURCES_DIR}/FrameTreeSyncData.cpp ${WebCore_DERIVED_SOURCES_DIR}/FrameTreeSyncData.h ${WebCore_DERIVED_SOURCES_DIR}/FrameTreeSyncClient.cpp ${WebCore_DERIVED_SOURCES_DIR}/FrameTreeSyncClient.h ${WebCore_DERIVED_SOURCES_DIR}/FrameTreeSyncData.serialization.in
    MAIN_DEPENDENCY ${WEBCORE_DIR}/page/FrameTreeSyncData.in
    DEPENDS ${WEBCORE_DIR}/Scripts/generate-process-sync-data.py
    COMMAND ${PYTHON_EXECUTABLE} ${WEBCORE_DIR}/Scripts/generate-process-sync-data.py "FrameTree" ${WEBCORE_DIR}/page/FrameTreeSyncData.in ${WebCore_DERIVED_SOURCES_DIR}
    VERBATIM)
list(APPEND WebCore_SOURCES ${WebCore_DERIVED_SOURCES_DIR}/FrameTreeSyncData.cpp)
list(APPEND WebCore_SOURCES ${WebCore_DERIVED_SOURCES_DIR}/FrameTreeSyncData.h)
list(APPEND WebCore_SOURCES ${WebCore_DERIVED_SOURCES_DIR}/FrameTreeSyncClient.cpp)
list(APPEND WebCore_SOURCES ${WebCore_DERIVED_SOURCES_DIR}/FrameTreeSyncClient.h)


# Modules that the bindings generator scripts may use
set(SCRIPTS_RESOLVE_SUPPLEMENTAL
    ${WEBCORE_DIR}/bindings/scripts/IDLParser.pm
)
set(SCRIPTS_BINDINGS
    ${WEBCORE_DIR}/bindings/scripts/CodeGenerator.pm
    ${WEBCORE_DIR}/bindings/scripts/CodeGeneratorJS.pm
    ${WEBCORE_DIR}/bindings/scripts/Hasher.pm
    ${WEBCORE_DIR}/bindings/scripts/IDLParser.pm
    ${WEBCORE_DIR}/bindings/scripts/InFilesParser.pm
    ${WEBCORE_DIR}/bindings/scripts/StaticString.pm
    ${WEBCORE_DIR}/bindings/scripts/preprocessor.pm
)

set(SUPPLEMENTAL_DEPENDENCY_FILE ${WebCore_DERIVED_SOURCES_DIR}/supplemental_dependency.tmp)
set(ISO_SUBSPACES_HEADER_FILE ${WebCore_DERIVED_SOURCES_DIR}/DOMIsoSubspaces.h)
set(CLIENT_ISO_SUBSPACES_HEADER_FILE ${WebCore_DERIVED_SOURCES_DIR}/DOMClientIsoSubspaces.h)
set(CONSTRUCTORS_HEADER_FILE ${WebCore_DERIVED_SOURCES_DIR}/DOMConstructors.h)
set(WINDOW_CONSTRUCTORS_FILE ${WebCore_DERIVED_SOURCES_DIR}/DOMWindowConstructors.idl)
set(WORKERGLOBALSCOPE_CONSTRUCTORS_FILE ${WebCore_DERIVED_SOURCES_DIR}/WorkerGlobalScopeConstructors.idl)
set(SHADOWREALMGLOBALSCOPE_CONSTRUCTORS_FILE ${WebCore_DERIVED_SOURCES_DIR}/ShadowRealmGlobalScopeConstructors.idl)
set(DEDICATEDWORKERGLOBALSCOPE_CONSTRUCTORS_FILE ${WebCore_DERIVED_SOURCES_DIR}/DedicatedWorkerGlobalScopeConstructors.idl)
set(SERVICEWORKERGLOBALSCOPE_CONSTRUCTORS_FILE ${WebCore_DERIVED_SOURCES_DIR}/ServiceWorkerGlobalScopeConstructors.idl)
set(SHAREDWORKERGLOBALSCOPE_CONSTRUCTORS_FILE ${WebCore_DERIVED_SOURCES_DIR}/SharedWorkerGlobalScopeConstructors.idl)
set(WORKLETGLOBALSCOPE_CONSTRUCTORS_FILE ${WebCore_DERIVED_SOURCES_DIR}/WorkletGlobalScopeConstructors.idl)
set(PAINTWORKLETGLOBALSCOPE_CONSTRUCTORS_FILE ${WebCore_DERIVED_SOURCES_DIR}/PaintWorkletGlobalScopeConstructors.idl)
set(AUDIOWORKLETGLOBALSCOPE_CONSTRUCTORS_FILE ${WebCore_DERIVED_SOURCES_DIR}/AudioWorkletGlobalScopeConstructors.idl)

set(WebCore_INTERFACE_LIBRARIES WebCore)
if (NOT USE_FRAMEWORK_BUNDLES)
    set(WebCore_INTERFACE_INCLUDE_DIRECTORIES ${WebCore_PRIVATE_FRAMEWORK_HEADERS_DIR})
endif ()

set(WebCoreTestSupport_INTERFACE_LIBRARIES WebCoreTestSupport)
set(WebCoreTestSupport_INTERFACE_INCLUDE_DIRECTORIES
    ${WebCore_PRIVATE_FRAMEWORK_HEADERS_DIR}/WebCoreTestSupport
)

if (ENABLE_LAYOUT_TESTS OR ENABLE_API_TESTS)
    set(ENABLE_WEBCORE_TEST_SUPPORT ON)
else ()
    set(ENABLE_WEBCORE_TEST_SUPPORT OFF)
endif ()

WEBKIT_FRAMEWORK_DECLARE(WebCore)
if (ENABLE_WEBCORE_TEST_SUPPORT)
    WEBKIT_LIBRARY_DECLARE(WebCoreTestSupport)
endif ()
WEBKIT_INCLUDE_CONFIG_FILES_IF_EXISTS()
WEBKIT_ADD_TARGET_UNSAFE_BUFFER_WARNINGS(WebCore)

if (ENABLE_MALLOC_HEAP_BREAKDOWN)
    list(APPEND WebCore_LIBRARIES ${MALLOC_HEAP_BREAKDOWN_LIBRARIES})
endif ()

list(APPEND WebCoreTestSupport_LIBRARIES ${WebCore_LIBRARIES})
list(APPEND WebCoreTestSupport_PRIVATE_LIBRARIES ${WebCore_PRIVATE_LIBRARIES})
list(APPEND WebCoreTestSupport_DEPENDENCIES WebCore)

MAKE_HASH_TOOLS(${WEBCORE_DIR}/platform/ColorData)
list(APPEND WebCore_SOURCES ${WebCore_DERIVED_SOURCES_DIR}/ColorData.cpp)

# Generate DOMJITAbstractHeapRepository.h
add_custom_command(
    OUTPUT ${WebCore_DERIVED_SOURCES_DIR}/DOMJITAbstractHeapRepository.h
    MAIN_DEPENDENCY ${WEBCORE_DIR}/domjit/DOMJITAbstractHeapRepository.yaml
    DEPENDS ${WEBCORE_DIR}/domjit/generate-abstract-heap.rb
    COMMAND ${Ruby_EXECUTABLE} ${WEBCORE_DIR}/domjit/generate-abstract-heap.rb ${WEBCORE_DIR}/domjit/DOMJITAbstractHeapRepository.yaml ${WebCore_DERIVED_SOURCES_DIR}/DOMJITAbstractHeapRepository.h
    VERBATIM)
list(APPEND WebCore_SOURCES ${WebCore_DERIVED_SOURCES_DIR}/DOMJITAbstractHeapRepository.h)

# Generate XMLViewerCSS.h
add_custom_command(
    OUTPUT ${WebCore_DERIVED_SOURCES_DIR}/XMLViewerCSS.h ${WebCore_DERIVED_SOURCES_DIR}/XMLViewer.min.css
    MAIN_DEPENDENCY ${WEBCORE_DIR}/xml/XMLViewer.css
    DEPENDS ${JavaScriptCore_SCRIPTS_DIR}/xxd.pl ${JavaScriptCore_SCRIPTS_DIR}/cssmin.py
    COMMAND ${PYTHON_EXECUTABLE} ${JavaScriptCore_SCRIPTS_DIR}/cssmin.py < ${WEBCORE_DIR}/xml/XMLViewer.css > ${WebCore_DERIVED_SOURCES_DIR}/XMLViewer.min.css
    COMMAND ${PERL_EXECUTABLE} ${JavaScriptCore_SCRIPTS_DIR}/xxd.pl XMLViewer_css ${WebCore_DERIVED_SOURCES_DIR}/XMLViewer.min.css ${WebCore_DERIVED_SOURCES_DIR}/XMLViewerCSS.h
    VERBATIM)
list(APPEND WebCore_SOURCES ${WebCore_DERIVED_SOURCES_DIR}/XMLViewerCSS.h)

# Generate XMLViewerJS.h
add_custom_command(
    OUTPUT ${WebCore_DERIVED_SOURCES_DIR}/XMLViewerJS.h ${WebCore_DERIVED_SOURCES_DIR}/XMLViewer.min.js
    MAIN_DEPENDENCY ${WEBCORE_DIR}/xml/XMLViewer.js
    DEPENDS ${JavaScriptCore_SCRIPTS_DIR}/xxd.pl ${JavaScriptCore_SCRIPTS_DIR}/jsmin.py
    COMMAND ${PYTHON_EXECUTABLE} ${JavaScriptCore_SCRIPTS_DIR}/jsmin.py < ${WEBCORE_DIR}/xml/XMLViewer.js > ${WebCore_DERIVED_SOURCES_DIR}/XMLViewer.min.js
    COMMAND ${PERL_EXECUTABLE} ${JavaScriptCore_SCRIPTS_DIR}/xxd.pl XMLViewer_js ${WebCore_DERIVED_SOURCES_DIR}/XMLViewer.min.js ${WebCore_DERIVED_SOURCES_DIR}/XMLViewerJS.h
    VERBATIM)
list(APPEND WebCore_SOURCES ${WebCore_DERIVED_SOURCES_DIR}/XMLViewerJS.h)

# Generate HTML entity table
add_custom_command(
    OUTPUT ${WebCore_DERIVED_SOURCES_DIR}/HTMLEntityTable.cpp
    MAIN_DEPENDENCY ${WEBCORE_DIR}/html/parser/HTMLEntityNames.in
    DEPENDS ${WEBCORE_DIR}/html/parser/create-html-entity-table
    COMMAND ${PYTHON_EXECUTABLE} ${WEBCORE_DIR}/html/parser/create-html-entity-table -o ${WebCore_DERIVED_SOURCES_DIR}/HTMLEntityTable.cpp ${WEBCORE_DIR}/html/parser/HTMLEntityNames.in
    VERBATIM)
list(APPEND WebCore_SOURCES ${WebCore_DERIVED_SOURCES_DIR}/HTMLEntityTable.cpp)

# Generate HTTP header names
add_custom_command(
    OUTPUT ${WebCore_DERIVED_SOURCES_DIR}/HTTPHeaderNames.cpp ${WebCore_DERIVED_SOURCES_DIR}/HTTPHeaderNames.gperf ${WebCore_DERIVED_SOURCES_DIR}/HTTPHeaderNames.h ${WebCore_DERIVED_SOURCES_DIR}/HTTPHeaderNames.serialization.in
    MAIN_DEPENDENCY ${WEBCORE_DIR}/platform/network/HTTPHeaderNames.in
    DEPENDS ${WEBCORE_DIR}/platform/network/create-http-header-name-table
    WORKING_DIRECTORY ${WebCore_DERIVED_SOURCES_DIR}
    COMMAND ${PYTHON_EXECUTABLE} ${WEBCORE_DIR}/platform/network/create-http-header-name-table ${WEBCORE_DIR}/platform/network/HTTPHeaderNames.in "${GPERF_EXECUTABLE}"
    VERBATIM)
list(APPEND WebCore_SOURCES ${WebCore_DERIVED_SOURCES_DIR}/HTTPHeaderNames.cpp)

# Log messages
add_custom_command(
    OUTPUT ${WebCore_DERIVED_SOURCES_DIR}/WebCoreLogDefinitions.h ${WebCore_DERIVED_SOURCES_DIR}/WebCoreVirtualLogFunctions.h
    MAIN_DEPENDENCY ${WEBCORE_DIR}/platform/LogMessages.in
    DEPENDS ${WEBCORE_DIR}/Scripts/generate-log-declarations.py
    WORKING_DIRECTORY ${WebCore_DERIVED_SOURCES_DIR}
    COMMAND ${PYTHON_EXECUTABLE} ${WEBCORE_DIR}/Scripts/generate-log-declarations.py ${WEBCORE_DIR}/platform/LogMessages.in ${WebCore_DERIVED_SOURCES_DIR}/WebCoreLogDefinitions.h ${WebCore_DERIVED_SOURCES_DIR}/WebCoreVirtualLogFunctions.h
    VERBATIM)
list(APPEND WebCore_SOURCES ${WebCore_DERIVED_SOURCES_DIR}/WebCoreLogDefinitions.h)

# Generate CSS property names
add_custom_command(
    OUTPUT ${WebCore_DERIVED_SOURCES_DIR}/CSSProperties.json ${WebCore_DERIVED_SOURCES_DIR}/CSSPropertyInitialValuesGeneratedInlines.h ${WebCore_DERIVED_SOURCES_DIR}/CSSPropertyNames.h ${WebCore_DERIVED_SOURCES_DIR}/CSSPropertyNames.cpp ${WebCore_DERIVED_SOURCES_DIR}/CSSPropertyNames.gperf ${WebCore_DERIVED_SOURCES_DIR}/CSSPropertyParsing.h ${WebCore_DERIVED_SOURCES_DIR}/CSSPropertyParsing.cpp ${WebCore_DERIVED_SOURCES_DIR}/StyleBuilderGenerated.cpp ${WebCore_DERIVED_SOURCES_DIR}/StyleChangedAnimatablePropertiesGenerated.cpp ${WebCore_DERIVED_SOURCES_DIR}/StyleComputedStyleProperties.h ${WebCore_DERIVED_SOURCES_DIR}/StyleComputedStyleProperties.cpp ${WebCore_DERIVED_SOURCES_DIR}/StyleComputedStyleProperties+ConstructionInlines.h ${WebCore_DERIVED_SOURCES_DIR}/StyleComputedStyleProperties+GettersInlines.h ${WebCore_DERIVED_SOURCES_DIR}/StyleComputedStyleProperties+InitialInlines.h ${WebCore_DERIVED_SOURCES_DIR}/StyleComputedStyleProperties+SettersInlines.h ${WebCore_DERIVED_SOURCES_DIR}/StyleExtractorGenerated.cpp ${WebCore_DERIVED_SOURCES_DIR}/StyleInterpolationWrapperMap.h ${WebCore_DERIVED_SOURCES_DIR}/StyleInterpolationWrapperMap.cpp ${WebCore_DERIVED_SOURCES_DIR}/StylePropertyShorthandFunctions.h ${WebCore_DERIVED_SOURCES_DIR}/StylePropertyShorthandFunctions.cpp ${WebCore_DERIVED_SOURCES_DIR}/CSSStyleProperties+PropertyNames.idl
    MAIN_DEPENDENCY ${WEBCORE_DIR}/css/scripts/process-css-properties.py
    DEPENDS ${WebCore_CSS_PROPERTY_NAMES}
    WORKING_DIRECTORY ${WebCore_DERIVED_SOURCES_DIR}
    COMMAND ${PERL_EXECUTABLE} -ne "print" ${WebCore_CSS_PROPERTY_NAMES} > ${WebCore_DERIVED_SOURCES_DIR}/CSSProperties.json
    COMMAND ${PYTHON_EXECUTABLE} ${WEBCORE_DIR}/css/scripts/process-css-properties.py --defines "${FEATURE_DEFINES_WITH_SPACE_SEPARATOR} ${CSS_VALUE_PLATFORM_DEFINES}" --gperf-executable "${GPERF_EXECUTABLE}"
    VERBATIM)
list(APPEND WebCore_SOURCES ${WebCore_DERIVED_SOURCES_DIR}/CSSPropertyNames.cpp)
list(APPEND WebCore_SOURCES ${WebCore_DERIVED_SOURCES_DIR}/CSSPropertyParsing.cpp)
list(APPEND WebCore_SOURCES ${WebCore_DERIVED_SOURCES_DIR}/StyleBuilderGenerated.cpp)
list(APPEND WebCore_SOURCES ${WebCore_DERIVED_SOURCES_DIR}/StyleChangedAnimatablePropertiesGenerated.cpp)
list(APPEND WebCore_SOURCES ${WebCore_DERIVED_SOURCES_DIR}/StyleComputedStyleProperties.cpp)
list(APPEND WebCore_SOURCES ${WebCore_DERIVED_SOURCES_DIR}/StyleExtractorGenerated.cpp)
list(APPEND WebCore_SOURCES ${WebCore_DERIVED_SOURCES_DIR}/StyleInterpolationWrapperMap.cpp)
list(APPEND WebCore_SOURCES ${WebCore_DERIVED_SOURCES_DIR}/StylePropertyShorthandFunctions.cpp)
list(APPEND WebCore_SUPPLEMENTAL_IDL_FILES ${WebCore_DERIVED_SOURCES_DIR}/CSSStyleProperties+PropertyNames.idl)

# Generate CSS value keywords
add_custom_command(
    OUTPUT ${WebCore_DERIVED_SOURCES_DIR}/CSSValueKeywords.in ${WebCore_DERIVED_SOURCES_DIR}/CSSValueKeywords.h ${WebCore_DERIVED_SOURCES_DIR}/CSSValueKeywords.cpp ${WebCore_DERIVED_SOURCES_DIR}/CSSValueKeywords.gperf
    MAIN_DEPENDENCY ${WEBCORE_DIR}/css/scripts/process-css-values.py
    DEPENDS ${WebCore_CSS_VALUE_KEYWORDS}
    WORKING_DIRECTORY ${WebCore_DERIVED_SOURCES_DIR}
    COMMAND ${PERL_EXECUTABLE} -ne "print" ${WebCore_CSS_VALUE_KEYWORDS} > ${WebCore_DERIVED_SOURCES_DIR}/CSSValueKeywords.in
    COMMAND ${PYTHON_EXECUTABLE} ${WEBCORE_DIR}/css/scripts/process-css-values.py --defines "${FEATURE_DEFINES_WITH_SPACE_SEPARATOR} ${CSS_VALUE_PLATFORM_DEFINES}" --gperf-executable "${GPERF_EXECUTABLE}"
    VERBATIM)
list(APPEND WebCore_SOURCES ${WebCore_DERIVED_SOURCES_DIR}/CSSValueKeywords.cpp)

# Generate code and maps for CSS pseudo class & element selectors.
add_custom_command(
    OUTPUT ${WebCore_DERIVED_SOURCES_DIR}/CSSSelectorEnums.h ${WebCore_DERIVED_SOURCES_DIR}/CSSSelectorInlines.h ${WebCore_DERIVED_SOURCES_DIR}/SelectorPseudoClassAndCompatibilityElementMap.gperf ${WebCore_DERIVED_SOURCES_DIR}/SelectorPseudoClassAndCompatibilityElementMap.cpp ${WebCore_DERIVED_SOURCES_DIR}/SelectorPseudoElementMap.gperf ${WebCore_DERIVED_SOURCES_DIR}/SelectorPseudoElementMap.cpp ${WebCore_DERIVED_SOURCES_DIR}/UserAgentParts.cpp ${WebCore_DERIVED_SOURCES_DIR}/UserAgentParts.h
    MAIN_DEPENDENCY ${WEBCORE_DIR}/css/scripts/process-css-pseudo-selectors.py
    DEPENDS ${WebCore_CSS_PSEUDO_SELECTORS}
    WORKING_DIRECTORY ${WebCore_DERIVED_SOURCES_DIR}
    COMMAND ${PERL_EXECUTABLE} -ne "print" ${WebCore_CSS_PSEUDO_SELECTORS} > ${WebCore_DERIVED_SOURCES_DIR}/CSSPseudoSelectors.json
    COMMAND ${PYTHON_EXECUTABLE} ${WEBCORE_DIR}/css/scripts/process-css-pseudo-selectors.py --defines "${FEATURE_DEFINES_WITH_SPACE_SEPARATOR}" --gperf-executable "${GPERF_EXECUTABLE}"
    VERBATIM)
list(APPEND WebCore_SOURCES ${WebCore_DERIVED_SOURCES_DIR}/SelectorPseudoClassAndCompatibilityElementMap.cpp)
list(APPEND WebCore_SOURCES ${WebCore_DERIVED_SOURCES_DIR}/SelectorPseudoElementMap.cpp)
list(APPEND WebCore_SOURCES ${WebCore_DERIVED_SOURCES_DIR}/UserAgentParts.cpp)
list(APPEND WebCore_SOURCES ${WebCore_DERIVED_SOURCES_DIR}/UserAgentParts.h)

# Generate user agent styles
add_custom_command(
    OUTPUT ${WebCore_DERIVED_SOURCES_DIR}/UserAgentStyleSheetsData.cpp ${WebCore_DERIVED_SOURCES_DIR}/UserAgentStyleSheets.h
    MAIN_DEPENDENCY ${WEBCORE_DIR}/css/make-css-file-arrays.pl
    DEPENDS ${WebCore_USER_AGENT_STYLE_SHEETS} ${WEBCORE_DIR}/bindings/scripts/preprocessor.pm
    COMMAND ${PERL_EXECUTABLE} ${WEBCORE_DIR}/css/make-css-file-arrays.pl --defines "${FEATURE_DEFINES_WITH_SPACE_SEPARATOR}" ${WebCore_DERIVED_SOURCES_DIR}/UserAgentStyleSheets.h ${WebCore_DERIVED_SOURCES_DIR}/UserAgentStyleSheetsData.cpp ${WebCore_USER_AGENT_STYLE_SHEETS}
    VERBATIM)
list(APPEND WebCore_SOURCES ${WebCore_DERIVED_SOURCES_DIR}/UserAgentStyleSheetsData.cpp)

if (WebCore_USER_AGENT_SCRIPTS)
    # Necessary variables:
    # WebCore_USER_AGENT_SCRIPTS containing the JavaScript sources list
    # WebCore_USER_AGENT_SCRIPTS_DEPENDENCIES containing the source file that will load the scripts to add the proper
    #   dependency and having them built at the right moment

    MAKE_JS_FILE_ARRAYS(
        ${WebCore_DERIVED_SOURCES_DIR}/UserAgentScriptsData.cpp
        ${WebCore_DERIVED_SOURCES_DIR}/UserAgentScripts.h
        WebCore
        WebCore_USER_AGENT_SCRIPTS
        WebCore_USER_AGENT_SCRIPTS_DEPENDENCIES
    )
    list(APPEND WebCore_SOURCES ${WebCore_DERIVED_SOURCES_DIR}/UserAgentScriptsData.cpp)
endif ()

set(FEATURE_DEFINES_JAVASCRIPT "LANGUAGE_JAVASCRIPT ${FEATURE_DEFINES_WITH_SPACE_SEPARATOR}")

set(SETTINGS_TEMPLATES
    ${WEBCORE_DIR}/Scripts/SettingsTemplates/InternalSettingsGenerated.cpp.erb
    ${WEBCORE_DIR}/Scripts/SettingsTemplates/InternalSettingsGenerated.idl.erb
    ${WEBCORE_DIR}/Scripts/SettingsTemplates/InternalSettingsGenerated.h.erb
    ${WEBCORE_DIR}/Scripts/SettingsTemplates/Settings.cpp.erb
    ${WEBCORE_DIR}/Scripts/SettingsTemplates/Settings.h.erb)
set(WTF_WEB_PREFERENCES ${WTF_SCRIPTS_DIR}/Preferences/UnifiedWebPreferences.yaml)
set_source_files_properties(${WTF_WEB_PREFERENCES} PROPERTIES GENERATED TRUE)
add_custom_command(
    OUTPUT ${WebCore_DERIVED_SOURCES_DIR}/Settings.h
       ${WebCore_DERIVED_SOURCES_DIR}/Settings.cpp
       ${WebCore_DERIVED_SOURCES_DIR}/InternalSettingsGenerated.h
       ${WebCore_DERIVED_SOURCES_DIR}/InternalSettingsGenerated.cpp
       ${WebCore_DERIVED_SOURCES_DIR}/InternalSettingsGenerated.idl
    MAIN_DEPENDENCY ${WEBCORE_DIR}/page/Settings.yaml
    DEPENDS ${WEBCORE_DIR}/Scripts/GenerateSettings.rb ${SETTINGS_TEMPLATES} WTF_CopyPreferences ${WTF_WEB_PREFERENCES}
    COMMAND ${Ruby_EXECUTABLE} ${WEBCORE_DIR}/Scripts/GenerateSettings.rb --outputDir ${WebCore_DERIVED_SOURCES_DIR} --template "$<JOIN:${SETTINGS_TEMPLATES},;--template;>" ${WTF_WEB_PREFERENCES} ${WEBCORE_DIR}/page/Settings.yaml
    COMMAND_EXPAND_LISTS
    VERBATIM)
list(APPEND WebCore_SOURCES ${WebCore_DERIVED_SOURCES_DIR}/Settings.h)
list(APPEND WebCore_SOURCES ${WebCore_DERIVED_SOURCES_DIR}/Settings.cpp)
list(APPEND WebCoreTestSupport_SOURCES ${WebCore_DERIVED_SOURCES_DIR}/InternalSettingsGenerated.cpp)
list(APPEND WebCoreTestSupport_IDL_FILES ${WebCore_DERIVED_SOURCES_DIR}/InternalSettingsGenerated.idl)

# Margen: no JS bindings are generated (M7). The IDL files stay in the tree for Phase 2.
list(APPEND WebCore_DEPENDENCIES WebCore_CopyPrivateHeaders)

if (ENABLE_WEBINSPECTORUI)
    list(APPEND WebCore_DEPENDENCIES WebInspectorUI)
endif ()

# Margen: no JS builtins (M7).

GENERATE_DOM_NAMES(HTML ${WEBCORE_DIR}/html/HTMLAttributeNames.in ${WEBCORE_DIR}/html/HTMLTagNames.in)
list(APPEND WebCore_SOURCES ${WebCore_DERIVED_SOURCES_DIR}/HTMLNames.cpp ${WebCore_DERIVED_SOURCES_DIR}/HTMLElementFactory.cpp)


GENERATE_EVENT_FACTORY(${WEBCORE_DIR}/dom/EventInterfaces.in Event)
list(APPEND WebCore_SOURCES ${WebCore_DERIVED_SOURCES_DIR}/EventInterfaces.h)
list(APPEND WebCore_SOURCES ${WebCore_DERIVED_SOURCES_DIR}/EventFactory.cpp)


GENERATE_EVENT_FACTORY(${WEBCORE_DIR}/dom/EventTargetFactory.in EventTarget)
list(APPEND WebCore_SOURCES ${WebCore_DERIVED_SOURCES_DIR}/EventTargetInterfaces.h)
list(APPEND WebCore_SOURCES ${WebCore_DERIVED_SOURCES_DIR}/EventTargetFactory.cpp)


GENERATE_EVENT_NAMES(${WEBCORE_DIR}/dom/EventNames.json)
list(APPEND WebCore_SOURCES ${WebCore_DERIVED_SOURCES_DIR}/EventNames.h)
list(APPEND WebCore_SOURCES ${WebCore_DERIVED_SOURCES_DIR}/EventNames.cpp)


GENERATE_FONT_NAMES(${WEBCORE_DIR}/css/WebKitFontFamilyNames.in)
list(APPEND WebCore_SOURCES ${WebCore_DERIVED_SOURCES_DIR}/WebKitFontFamilyNames.cpp)


GENERATE_DOM_NAMES(MathML ${WEBCORE_DIR}/mathml/mathattrs.in ${WEBCORE_DIR}/mathml/mathtags.in)
list(APPEND WebCore_SOURCES ${WebCore_DERIVED_SOURCES_DIR}/MathMLNames.cpp)
if (ENABLE_MATHML)
    list(APPEND WebCore_SOURCES ${WebCore_DERIVED_SOURCES_DIR}/MathMLElementFactory.cpp)
endif ()

GENERATE_DOM_NAMES(SVG ${WEBCORE_DIR}/svg/svgattrs.in ${WEBCORE_DIR}/svg/svgtags.in)
list(APPEND WebCore_SOURCES ${WebCore_DERIVED_SOURCES_DIR}/SVGNames.cpp)

list(APPEND WebCore_SOURCES ${WebCore_DERIVED_SOURCES_DIR}/SVGElementFactory.cpp)

GENERATE_DOM_NAMES(XLink ${WEBCORE_DIR}/svg/xlinkattrs.in)
list(APPEND WebCore_SOURCES ${WebCore_DERIVED_SOURCES_DIR}/XLinkNames.cpp)


GENERATE_DOM_NAMES(XMLNS ${WEBCORE_DIR}/xml/xmlnsattrs.in)
list(APPEND WebCore_SOURCES ${WebCore_DERIVED_SOURCES_DIR}/XMLNSNames.cpp)

GENERATE_DOM_NAMES(XML ${WEBCORE_DIR}/xml/xmlattrs.in)
list(APPEND WebCore_SOURCES ${WebCore_DERIVED_SOURCES_DIR}/XMLNames.cpp)

GENERATE_DOM_NAME_ENUM(TagName)
list(APPEND WebCore_SOURCES ${WebCore_DERIVED_SOURCES_DIR}/TagName.cpp)

GENERATE_DOM_NAME_ENUM(NodeName)
list(APPEND WebCore_SOURCES ${WebCore_DERIVED_SOURCES_DIR}/NodeName.cpp)

GENERATE_DOM_NAME_ENUM(Namespace)
list(APPEND WebCore_SOURCES ${WebCore_DERIVED_SOURCES_DIR}/Namespace.cpp)

WEBKIT_COMPUTE_SOURCES(WebCore)

# WebCoreStyle takes precedence but only has a C++ prefix header. So, when a
# folder appears in both WebCoreStyle and WebCoreDOMAndRendering, WebCoreStyle
# claims its .cpp files and WebCoreDOMAndRendering claims its .mm files.
WEBKIT_DEFINE_SUBTARGET_WITH_PREFIX(WebCore WebCoreStyle
    PREFIX WebCoreStylePrefix.h
    PREFIX_LANGUAGES CXX
    DIRS css cssjit layout rendering style
    CHAIN_PARENT WebCoreDOMAndRendering)
WEBKIT_DEFINE_SUBTARGET_WITH_PREFIX(WebCore WebCoreDOMAndRendering
    PREFIX WebCoreDOMAndRenderingPrefix.h
    PREFIX_LANGUAGES CXX OBJCXX
    DIRS accessibility animation css cssjit dom domjit editing history html
         layout loader page plugins rendering storage style svg workers
         worklets xml)
WEBKIT_DEFINE_SUBTARGET_WITH_PREFIX(WebCore WebCoreAVFoundation
    PREFIX WebCoreAVFoundationPrefix.h
    PREFIX_LANGUAGES OBJCXX
    DIRS avfoundation)

WEBKIT_ADD_PREFIX_HEADER(WebCore WebCorePrefix.h PREFIX_LANGUAGES CXX OBJCXX)

list(APPEND WebCore_PRIVATE_FRAMEWORK_HEADERS
    ${WebCore_DERIVED_SOURCES_DIR}/DocumentSyncData.serialization.in
    ${WebCore_DERIVED_SOURCES_DIR}/FrameTreeSyncData.serialization.in


    page/ActivityState.serialization.in
    page/DragActions.serialization.in
    page/LayoutMilestones.serialization.in
    page/MediaProducer.serialization.in

    platform/LLVMProfiling.h
    platform/PlatformEvent.serialization.in
    platform/PlatformScreen.serialization.in
    platform/PlatformWheelEvent.serialization.in
    platform/ScrollTypes.serialization.in
    platform/SharedTimebase.serialization.in


    platform/graphics/InbandTextTrackPrivate.serialization.in

    platform/network/ProtectionSpaceBase.serialization.in
)

WEBKIT_SYMLINK_FILES(WebCore_CopyPrivateHeaders
    PRUNE_STALE
    DESTINATION ${WebCore_PRIVATE_HEADERS_DIR}
    FILES ${WebCore_PRIVATE_FRAMEWORK_HEADERS}
    FLATTENED
)
if (NOT USE_HEADER_MAPS)
    list(APPEND WebCore_INTERFACE_DEPENDENCIES WebCore_CopyPrivateHeaders)
    if (ENABLE_WEBCORE_TEST_SUPPORT)
        list(APPEND WebCoreTestSupport_INTERFACE_DEPENDENCIES WebCore_CopyPrivateHeaders)
    endif ()
endif ()

WEBKIT_FRAMEWORK(WebCore)

if (USE_APPLE_INTERNAL_SDK)
    WEBKIT_TARGET_USE_PGO(WebCore PROFILE WebCore)
endif ()

# Specify dependencies explicitly so we can generate derived sources before our
# upstream targets finish linking.
set(_WebCore_generated_sources ${WebCore_SOURCES})
string(REPLACE "." "\\." _WebCore_derived_re "${WebCore_DERIVED_SOURCES_DIR}")
list(FILTER _WebCore_generated_sources INCLUDE REGEX "^${_WebCore_derived_re}/")
add_custom_target(WebCoreGeneratedSources DEPENDS
    ${_WebCore_generated_sources}
)
unset(_WebCore_generated_sources)
unset(_WebCore_derived_re)
add_dependencies(WebCoreGeneratedSources JavaScriptCoreSharedScripts WTF_CopyPreferences)
add_dependencies(WebCore WebCoreGeneratedSources)

if (DEFINED WebCore_EXTRA_LINK_OPTIONS)
    target_link_options(WebCore PRIVATE ${WebCore_EXTRA_LINK_OPTIONS})
endif ()

# WebCore has no Swift sources. When SWIFT_REQUIRED is ON, CMake may select the
# Swift linker for targets that transitively depend on Swift libraries (PAL).
# Force CXX linker -- swiftc mishandles -I include paths during linking.
set_target_properties(WebCore PROPERTIES LINKER_LANGUAGE CXX)

if (APPLE)
    # Use target_link_options with LINKER: so CMake translates these for
    # whichever linker driver is used (clang or swiftc).
    target_link_options(WebCore PRIVATE
        "LINKER:-sub_library,libobjc"
        "LINKER:-umbrella,WebKit"
        "LINKER:-weak-lxslt"
        "LINKER:-allowable_client,WebCoreTestSupport"
        "LINKER:-allowable_client,WebKit2"
        "LINKER:-allowable_client,WebKitLegacy"
        "LINKER:-allowable_client,WebKitTestRunner"
        "LINKER:-allowable_client,WebKitTestRunnerInjectedBundle"
        "LINKER:-allowable_client,DumpRenderTree"
        "LINKER:-allowable_client,InjectedBundleTestWebKitAPI"
        "LINKER:-allowable_client,TestWebCore"
        "LINKER:-allowable_client,TestWebKitAPI"
        "LINKER:-allowable_client,TestWebKitLegacy"
    )
endif ()

# The -ftree-sra optimization (implicit with -O2) causes crashes when
# allocating large chunks of memory using bmalloc on Intel 32bit.
# See https://bugs.webkit.org/show_bug.cgi?id=146440
string(TOLOWER ${CMAKE_HOST_SYSTEM_PROCESSOR} LOWERCASE_CMAKE_HOST_SYSTEM_PROCESSOR)
if (CMAKE_COMPILER_IS_GNUCXX AND "${LOWERCASE_CMAKE_HOST_SYSTEM_PROCESSOR}" MATCHES "(i[3-6]86|x86)$")
    WEBKIT_ADD_TARGET_CXX_FLAGS(WebCore -fno-tree-sra)
endif ()
# These files are very large and exhaust virtual memory on 32-bit ARM.
if (WTF_CPU_ARM AND NOT CMAKE_CROSSCOMPILING)
    set(DerivedSources_COMPILE_OPTIONS -O0 -DRELEASE_WITHOUT_OPTIMIZATIONS=ON)
    set_source_files_properties(${WebCore_DERIVED_SOURCES_DIR}/JSDOMWindow.cpp ${WebCore_DERIVED_SOURCES_DIR}/JSDOMWindowConstructorAttributes.cpp PROPERTIES
        COMPILE_OPTIONS "${DerivedSources_COMPILE_OPTIONS}"
        SKIP_PRECOMPILE_HEADERS ON)
endif ()

if (ENABLE_WEBCORE_TEST_SUPPORT)
    WEBKIT_ADD_PREFIX_HEADER(WebCoreTestSupport WebCorePrefix.h PREFIX_NO_CODEGEN PREFIX_LANGUAGES CXX OBJCXX)

    WEBKIT_COPY_FILES(Copy_WebCoreTestSupportPrivateHeaders
        PRUNE_STALE
        DESTINATION ${WebCore_PRIVATE_FRAMEWORK_HEADERS_DIR}/WebCoreTestSupport
        FILES ${WebCoreTestSupport_PRIVATE_HEADERS}
        FLATTENED
    )
    if (NOT USE_HEADER_MAPS)
        list(APPEND WebCoreTestSupport_INTERFACE_DEPENDENCIES Copy_WebCoreTestSupportPrivateHeaders)
    endif ()

    list(APPEND WebCoreTestSupport_INCLUDE_DIRECTORIES ${WebCore_INCLUDE_DIRECTORIES})
    list(APPEND WebCoreTestSupport_PRIVATE_INCLUDE_DIRECTORIES ${WebCore_PRIVATE_INCLUDE_DIRECTORIES})
    list(APPEND WebCoreTestSupport_SYSTEM_INCLUDE_DIRECTORIES ${WebCore_SYSTEM_INCLUDE_DIRECTORIES})

    WEBKIT_LIBRARY(WebCoreTestSupport)
    set_target_properties(WebCoreTestSupport PROPERTIES LINKER_LANGUAGE CXX)
endif ()

if (${WebCore_LIBRARY_TYPE} MATCHES "SHARED")
    # Unquoted empty PROJECT_VERSION_MAJOR makes CMake parse SOVERSION as VERSION's value
    # -> Versions/SOVERSION/ instead of Versions/A/. Mac builds set FRAMEWORK_VERSION directly.
    if (APPLE)
        set_target_properties(WebCore PROPERTIES FRAMEWORK_VERSION A)
    elseif (PROJECT_VERSION)
        set_target_properties(WebCore PROPERTIES VERSION ${PROJECT_VERSION} SOVERSION ${PROJECT_VERSION_MAJOR})
    endif ()
    install(TARGETS WebCore DESTINATION "${LIB_INSTALL_DIR}")
endif ()
