#!/usr/bin/env python3
# SPDX-License-Identifier: LGPL-2.1-or-later
# Copyright (c) 2026 Margen contributors
"""M7 step 1: remove dropped directories from WebCore's CMake source, header, IDL and include lists.

Files stay on disk (the build graph is cut first; `git rm` follows once the build is green; see
docs/M7-PLAN.md). The tool is idempotent. It edits, in webkit/Source/WebCore: Sources.txt, SourcesGTK.txt,
platform/SourcesGLib.txt, Headers.cmake and CMakeLists.txt, removing every line that names a path under a
dropped prefix. Usage: scripts/strip-lists.py [--dry-run]
"""
import re
import sys

ROOT = 'webkit/Source/WebCore/'
FILES = ['Sources.txt', 'SourcesGTK.txt', 'platform/SourcesGLib.txt', 'platform/SourcesGCrypt.txt', 'Headers.cmake', 'CMakeLists.txt']

# A path is dropped when it starts with one of these (relative to Source/WebCore).
DROP = [
    'Modules/',
    'bindings/js/',
    'bindings/IDLTypes',
    'inspector/',
    'workers/',
    'worklets/',
    'bridge/',
    'crypto/',
    'domjit/',
    'storage/',
    'testing/',
    'mathml/',
    'automation/',
    'contentextensions/',
    'plugins/',
    'fileapi/FileReader',
    'fileapi/NetworkSendQueue',
    'xml/XMLHttpRequest',
    'xml/XPath',
    'xml/CustomXPathNSResolver',
    'xml/NativeXPathNSResolver',
    'xml/XSL',
    'xml/XMLTreeViewer',
    'xml/DOMParser',
    'xml/XMLSerializer',
    'html/canvas/',
    'html/HTMLCanvasElement',
    'html/OffscreenCanvas',
    # Subsystems whose features are compiled out already; their files compile to nothing.
    'platform/mediastream/',
    'platform/audio/',
    'platform/gamepad/',
    'platform/xr/',
    'platform/mock/',
    'platform/rice/',
    'platform/encryptedmedia/',
    'platform/mediacapabilities/',
    'platform/webrtc/',
    'platform/libwebrtc/',
    'platform/mediarecorder/',
    'platform/mediasession/',
    'platform/speech/',
    'platform/graphics/gstreamer/',
    'platform/graphics/angle/',
    'platform/graphics/avfoundation/',
    'rendering/mathml/',
    'rendering/updating/RenderTreeBuilderMathML',
    'html/track/',
    # html/: elements that are no longer created (HTMLTagNames.in maps them to HTMLUnknownElement; PROJECT.md 4.1),
    # media, canvas and plugin helpers, and JS-only APIs.
    'html/HTMLMediaElement',
    'html/HTMLAudioElement',
    'html/HTMLVideoElement',
    'html/HTMLTrackElement',
    'html/MediaController',
    'html/MediaDocument',
    'html/MediaElementSession',
    'html/MediaEncryptedEvent',
    'html/MediaFragmentURIParser',
    'html/LazyLoadVideoObserver',
    'html/TimeRanges',
    'html/shadow/MediaControl',
    'html/shadow/YouTubeEmbedShadowElement',
    'html/HTMLAttachmentElement',
    'html/AttachmentAssociatedElement',
    'html/ModelDocument',
    'html/PDFJSDocument',
    'html/PluginDocument',
    'html/HTMLPlugInElement',
    'html/HTMLObjectElement',
    'html/HTMLEmbedElement',
    'html/HTMLParamElement',
    'html/HTMLFrameElement',
    'html/HTMLFrameElementBase',
    'html/HTMLFrameSetElement',
    'html/HTMLIFrameElement',
    'html/LazyLoadFrameObserver',
    'html/HTMLMarqueeElement',
    'html/HTMLDialogElement',
    'html/CanvasBase',
    'html/CanvasNoiseInjection',
    'html/CanvasObserver',
    'html/CustomPaintCanvas',
    'html/CustomPaintImage',
    'html/ImageBitmap',
    'html/ImageData',
    'html/Origin.',
    # html/parser: scripts are inert, so the parser never blocks and never runs the preload scanner.
    'html/parser/HTMLScriptRunner',
    'html/parser/HTMLPreloadScanner',
    'html/parser/HTMLResourcePreloader',
    'html/parser/CSSPreloadScanner',
    # Selector JIT (ENABLE_CSS_SELECTOR_JIT is off with the JIT).
    'cssjit/',
    # CSS Painting API: paint worklets went with JavaScript (PROJECT.md 4.2).
    'css/DOMCSSPaintWorklet',
    'css/CSSPaintCallback',
    # Web Animations custom effects run a JS callback.
    'animation/CustomEffect',
    # Web SQL / storage backing store, media, codecs and speech leftovers in platform/ and loader/.
    'platform/sql/',
    'platform/gstreamer/',
    'platform/spiel/',
    'platform/video-codecs/',
    'platform/graphics/iso/',
    'platform/graphics/holepunch/',
    'platform/graphics/AV1Utilities',
    'platform/graphics/HEVCUtilities',
    'platform/graphics/VP9Utilities',
    'platform/graphics/CodecUtilities',
    'platform/graphics/ContentTypeUtilities',
    'platform/graphics/MIMETypeCache',
    'platform/graphics/InbandGenericCue',
    'platform/graphics/MediaPlaybackTarget',
    'platform/graphics/MediaPlayer.',
    'platform/graphics/MediaPlayerPrivate',
    'platform/graphics/MediaResourceSniffer',
    'platform/graphics/MediaSampleConverter',
    'platform/graphics/MediaSourcePrivate',
    'platform/graphics/MediaSourceTypeSupportedCache',
    'platform/graphics/Model.',
    'platform/graphics/ModelContext',
    'platform/graphics/PlatformVideoColorSpace',
    'platform/graphics/SourceBufferPrivate',
    'platform/graphics/TextTrackRepresentation',
    'platform/graphics/TrackBuffer',
    'platform/graphics/TrackPrivateBase',
    'platform/graphics/WebMResourceClient',
    'platform/AudioDecoder',
    'platform/AudioEncoder',
    'platform/MediaSamplesBlock',
    'platform/NowPlayingManager',
    'platform/PlatformMediaError',
    'platform/MediaPromiseTypes',
    'platform/graphics/AudioVideoRenderer',
    'WebCoreJSBindingsPrefix',
    'platform/PlatformSpeechSynthes',
    'platform/RemoteCommandListener',
    'platform/glib/RemoteCommandListener',
    'platform/SerializedPlatformDataCue',
    'platform/SharedTimebase',
    'platform/TrackInfo',
    'platform/VideoDecoder',
    'platform/VideoEncoder',
    'platform/VideoFrame.',
    'platform/VideoPixelFormat',
    'loader/MediaResourceLoader',
    'loader/TextTrackLoader',
    'loader/WorkerThreadableLoader',
    # dom/ E-M: JS-only classes (no-JS context, JS-value events, message ports, Observable API, script loading).
    'dom/EmptyScriptExecutionContext',
    'dom/ErrorEvent',
    'dom/MessageEvent',
    'dom/MessagePort.',
    'dom/MessageChannel',
    'dom/InternalObserver',
    'dom/MapperCallback',
    'dom/Observable',
    'dom/Subscriber',
    'dom/LoadableScript',
    'dom/LoadableClassicScript',
    'dom/LoadableModuleScript',
    'dom/LoadableSpeculationRules',
    'dom/ModuleFetchParameters',
    'dom/InlineClassicScript',
    'dom/GCReachableRef.cpp',
    # dom/ A-D: JS-only classes (BroadcastChannel messaging, the JS abort-algorithm callback, media-controls JS setup,
    # the custom element reaction queue: the registry is parse-only, M7-SPEC decision 8).
    'dom/BroadcastChannel.',
    'dom/AbortAlgorithm',
    'dom/DocumentMediaElement',
    'dom/CustomElementReactionQueue',
    # dom/ N-Z and dom/ subdirectories: JS-only APIs (Observable callbacks, encoding API, promise rejection tracking,
    # Trusted Types global, message port channels).
    'dom/SubscriptionObserver',
    'dom/VisitorCallback',
    'dom/PredicateCallback',
    'dom/ReducerCallback',
    'dom/TextDecoder',
    'dom/TextEncoder',
    'dom/PromiseRejectionEvent',
    'dom/RejectedPromiseTracker',
    'dom/WindowOrWorkerGlobalScopeTrustedTypes',
    'dom/messageports/',
    # dom/ N-Z: script loading and execution (script elements are inert).
    'dom/ScriptRunner',
    'dom/PendingScript',
    'dom/ScriptElementCachedScriptFetcher',
    # dom/ N-Z: requestAnimationFrame callbacks (CSS animations run on the document timeline) and history.state events.
    'dom/ScriptedAnimationController',
    'dom/RequestAnimationFrameCallback',
    'dom/PopStateEvent',
    # dom/ N-Z: document.startViewTransition() and its script update callback (cross-document view transitions stay).
    'dom/StartViewTransitionOptions',
    'dom/ViewTransitionUpdateCallback',
    # dom/ N-Z: Trusted Types (a JS API: only script passes strings to injection sinks).
    'dom/TrustedHTML',
    'dom/TrustedScript',
    'dom/TrustedType',
    # page/ M-Z: JS-only APIs (Navigation API, performance timeline, user scripts and message handlers, window.webkit,
    # undo manager, screen orientation, share, worker globals) and providers of dropped features.
    'page/Navigation.',
    'page/NavigateEvent',
    'page/NavigationActivation',
    'page/NavigationCurrentEntryChangeEvent',
    'page/NavigationDestination',
    'page/NavigationHistoryEntry',
    'page/NavigationInterceptHandler',
    'page/NavigationTransition',
    'page/NavigatorGlobalPrivacyControl',
    'page/NavigatorLoginStatus',
    'page/NavigatorUA',
    'page/UADataValues',
    'page/UALowEntropyJSON',
    'page/OpportunisticTaskScheduler',
    'page/PerformanceEntry',
    'page/PerformanceEvent',
    'page/PerformanceMark',
    'page/PerformanceMeasure',
    'page/PerformanceNavigation',
    'page/PerformanceObserver',
    'page/PerformancePaintTiming',
    'page/PerformanceResourceTiming',
    'page/PerformanceServerTiming',
    'page/PerformanceTiming',
    'page/PerformanceUserTiming',
    'page/ResourceUsage',
    'page/linux/ResourceUsage',
    'page/playstation/',
    'page/ScreenOrientation.',
    'page/ShadowRealmGlobalScope',
    'page/ShareData',
    'page/SocketProvider',
    'page/SpeechRecognitionProvider',
    'page/SpeechSynthesisClient',
    'page/StructuredSerializeOptions',
    'editing/CustomUndoStep',
    'page/UndoItem',
    'page/UndoManager',
    'page/UserContentController',
    'page/UserContentProvider',
    'page/UserMessageHandler',
    'page/UserScript.',
    'page/WebKitBuffer',
    'page/WebKitJSHandle',
    'page/WebKitNamespace',
    'page/WebKitNodeSnapshot',
    'page/WebKitPoint',
    'page/WindowOrWorkerGlobalScope',
    'page/WindowPostMessageOptions',
    'page/WorkerClient',
    'page/WorkerNavigator',
    'page/csp/CSPViolationReportBody',
    # page/ A-L: JS-only APIs (window.history/location/crypto/bars, DOM timers, EventSource, the JS console
    # client, per-world window extensions, IndexedDB provider, performance-timeline LCP and event counts).
    'page/BarProp',
    'page/Crypto.',
    'page/DOMTimer',
    'page/DOMWindowExtension',
    'page/DatabaseProvider',
    'page/EventCounts',
    'page/EventSource',
    'page/FrameConsoleClient',
    'page/History.',
    'page/LargestContentfulPaint',
    'page/Location.',
    # Reporting API bodies (the Reporting API went with its JS surface).
    'platform/MediaStrategy',
    'platform/ScreenOrientationManager',
    # Resource Timing and the threadable (XHR/fetch/EventSource) loaders: only the dropped performance timeline and fetch APIs used them.
    # Frames, plugins and objects are not created (M7-SPEC decision 11): their subframe loader is dead.
    'loader/SubframeLoader',
    # Iframe resource monitoring (content-extension based, SQLite-persisted throttling; no iframes are created).
    'loader/ResourceMonitor',
    'loader/ResourceTiming',
    'loader/ServerTiming',
    'loader/DocumentThreadableLoader',
    'loader/ThreadableLoader',
    'loader/CrossOriginPreflightChecker',
    # Typed-array pixel buffers (JSC-backed); ByteArrayPixelBuffer is the only PixelBuffer (M7-SPEC decision 5).
    'platform/graphics/ArrayPixelBuffer',
    'platform/graphics/TypedArrayPixelBuffer',
    'loader/COEPInheritenceViolationReportBody',
    'loader/CORPViolationReportBody',
    # M7 (dom/html/page/style/rendering slice): file API loaders and callbacks (JS only), Trusted Types CSP directive,
    # render objects of elements that are no longer created, canvas image kind (-webkit-canvas()), AX helpers for them.
    'fileapi/BlobLoader',
    'fileapi/BlobCallback',
    'fileapi/BlobPropertyBag',
    'page/csp/ContentSecurityPolicyTrustedTypesDirective',
    'rendering/RenderAttachment',
    'rendering/AttachmentLayout',
    'rendering/RenderEmbeddedObject',
    'rendering/RenderFrame',
    'rendering/RenderIFrame',
    'rendering/RenderMedia',
    'rendering/RenderVideo',
    'rendering/RenderModel',
    'rendering/RenderHTMLCanvas',
    'rendering/RenderMarquee',
    'accessibility/AccessibilityMediaHelpers',
    'accessibility/AXAttachmentHelpers',
    'style/values/images/kinds/StyleCanvasImage',
    'dom/CollectionIndexCache.cpp',
    'css/CSSCanvasValue',
    # Element targeting (Safari's hide-distracting-items) and the text extraction API it used: Cocoa client features, JS-handle based.
    'page/ElementTargetingController',
    'dom/DocumentStorageAccess',
    'dom/IdleCallbackController',
    'dom/IdleDeadline',
    'dom/IdleRequest',
    'html/NavigatorUserActivation',
    'html/UserActivation',
    'page/CacheStorageProvider',
    'dom/ElementInternals',
    'html/FormAssociatedCustomElement',
    'html/HTMLMaybeFormAssociatedCustomElement',
    'svg/properties/SVGAnimatedString.cpp',
    'dom/SpeculationRulesMatcher',
    'loader/SpeculationRules',
    'page/text-extraction/',
]
# Exceptions inside dropped prefixes (kept on purpose; see docs/DECISIONS.md).
KEEP = [
    'Modules/highlight/',
    'mathml/mathattrs.in',   # name tables: the HTML parser creates MathML-namespace names for foreign content
    'mathml/mathtags.in',
]

PATH_LINE = re.compile(r'^\s*"?(?:\$\{WEBCORE_DIR\}/)?([A-Za-z0-9_./+-]+?)"?(?:\s|$)')


def dropped(path):
    if any(path.startswith(k) for k in KEEP):
        return False
    return any(path.startswith(d) for d in DROP)


def process(name, dry):
    path = ROOT + name
    kept, removed = [], []
    for line in open(path).read().split('\n'):
        stripped = line.strip()
        # Only touch plain list entries: not commands, comments or conditionals.
        if stripped and not stripped.startswith(('#', '//', 'if', 'endif', 'else', 'list(', 'set(', ')', 'add_', 'WEBKIT_', 'GENERATE', 'foreach', 'endforeach', 'include')):
            m = PATH_LINE.match(line)
            if m and dropped(m.group(1)):
                removed.append(stripped)
                continue
        kept.append(line)
    if removed and not dry:
        open(path, 'w').write('\n'.join(kept))
    return len(removed)


def main():
    dry = '--dry-run' in sys.argv
    total = 0
    for name in FILES:
        count = process(name, dry)
        total += count
        print('%-28s %5d lines %s' % (name, count, 'would be removed' if dry else 'removed'))
    print('total', total)


if __name__ == '__main__':
    main()
