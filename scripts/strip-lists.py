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
FILES = ['Sources.txt', 'SourcesGTK.txt', 'platform/SourcesGLib.txt', 'Headers.cmake', 'CMakeLists.txt']

# A path is dropped when it starts with one of these (relative to Source/WebCore).
DROP = [
    'Modules/',
    'bindings/js/',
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
    # Selector JIT (ENABLE_CSS_SELECTOR_JIT is off with the JIT).
    'cssjit/',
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
]
# Exceptions inside dropped prefixes (kept on purpose; see docs/DECISIONS.md).
KEEP = [
    'Modules/highlight/',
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
