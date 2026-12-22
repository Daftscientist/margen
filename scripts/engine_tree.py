# SPDX-License-Identifier: MIT OR Apache-2.0
# Copyright (c) 2026 Margen contributors
"""Where the engine's source files live in a checkout.

Each engine file lives once: in the native/Source/ directory of the crate that owns it, or, if no crate owns it, in
webkit/Source/ (docs/ARCHITECTURE.md). Upstream paths such as Source/WebCore/platform/Timer.cpp or
Source/ThirdParty/skia/include/core/SkCanvas.h therefore name a file in one of several directories.
scripts/margen-vendor reassembles the single webkit/ tree for the whole-engine build; the scripts that only read source
files use the helpers here instead, so they need no reassembled tree.
"""
from pathlib import Path


def source_dirs(repo):
    """The directories that hold engine files under their upstream Source/ paths: every crate's native/Source (sorted by
    crate name), then webkit/Source."""
    repo = Path(repo)
    return sorted(repo.glob('crates/*/native/Source')) + [repo / 'webkit/Source']


def upstream_dirs(repo, upstream):
    """Every existing directory that holds files of the upstream directory `upstream` (e.g. 'Source/WebCore',
    'Source/ThirdParty/skia') in this checkout."""
    relative = Path(upstream).relative_to('Source')
    return [d / relative for d in source_dirs(repo) if (d / relative).is_dir()]


def upstream_path(repo, path):
    """The upstream path (relative to Source/, e.g. 'WebCore/dom/Node.h') of an absolute `path` inside one of the
    directories of source_dirs, or None if it is in none of them."""
    path = Path(path)
    for d in source_dirs(repo):
        if path.is_relative_to(d):
            return path.relative_to(d).as_posix()
    return None


def locate(repo, upstream):
    """The file for an upstream path relative to Source/ (e.g. 'WebCore/dom/Node.h'), or None if no directory holds it."""
    for d in source_dirs(repo):
        if (d / upstream).is_file():
            return d / upstream
    return None
