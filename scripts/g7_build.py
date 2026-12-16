#!/usr/bin/env python3
# SPDX-License-Identifier: LGPL-2.1-or-later
# Copyright (c) 2026 Margen contributors
"""Configured G7 tool selection, shared by link and include measurements."""
from pathlib import Path
import subprocess


def core_profile(build):
    cache = Path(build) / 'CMakeCache.txt'
    if not cache.is_file():
        raise SystemExit(f'g7: ERROR: missing configured profile: {cache}')
    return any(line.startswith('MARGEN_PROFILE_CORE:') and line.rsplit('=', 1)[-1].upper() in ('ON', 'TRUE', '1')
               for line in cache.read_text().splitlines())


def tool_target(build):
    target = 'margen_snapshot' if core_profile(build) else 'margen_drive'
    result = subprocess.run(['ninja', '-C', str(build), '-t', 'query', f'bin/{target}'], capture_output=True)
    if result.returncode:
        raise SystemExit(f'g7: ERROR: configured tool missing: {target} in {build}')
    return target


def tool_objects(build):
    # Use link inputs, not leftover .o files from earlier configurations.
    target = tool_target(build)
    result = subprocess.run(['ninja', '-C', str(build), '-t', 'query', f'bin/{target}'], capture_output=True, text=True)
    if result.returncode:
        raise SystemExit(f'g7: ERROR: cannot read configured objects of {target}')
    prefix = f'Source/Margen/CMakeFiles/{target}.dir/'
    paths = sorted({str(Path(build) / line.strip()) for line in result.stdout.splitlines()
                    if line.strip().startswith(prefix) and line.strip().endswith('.o')})
    if not paths:
        raise SystemExit(f'g7: ERROR: no configured Margen objects for {target}')
    missing = [p for p in paths if not Path(p).is_file()]
    if missing:
        raise SystemExit('g7: ERROR: missing configured tool objects: ' + ', '.join(missing))
    return paths


def configured_webcore_sources(build, core, target_lines):
    """Expand the selected Ninja WebCore objects to their actual per-TU source members.

    Draft directory patterns include other ports (for example SmartReplaceCF.cpp).
    Those are not inputs of a Linux build and must not be scanned with Linux flags.
    """
    import re
    targets = [line.split(': ', 1)[0] for line in target_lines
               if line.startswith(('Source/WebCore/CMakeFiles/WebCore.dir/', 'Source/Margen/CMakeFiles/'))
               and line.split(': ', 1)[0].endswith('.o')]
    if not targets:
        raise SystemExit(f'g7: ERROR: no configured WebCore objects in {build}')
    sources = set()
    for i in range(0, len(targets), 400):
        result = subprocess.run(['ninja', '-C', str(build), '-t', 'query'] + targets[i:i + 400], capture_output=True, text=True)
        if result.returncode:
            raise SystemExit(f'g7: ERROR: cannot enumerate WebCore sources: {result.stderr}')
        for line in result.stdout.splitlines():
            if not line.startswith('    '):
                continue
            item = line.strip()
            if not item.endswith('.cpp'):
                continue
            path = (Path(build) / item).resolve()
            if not path.is_file():
                raise SystemExit(f'g7: ERROR: missing configured source {path}')
            if path.is_relative_to(core):
                sources.add(path.relative_to(core).as_posix())
            elif '/unified-sources/' in str(path):
                for member in re.findall(r'^#include "([^"]+)"', path.read_text(), re.M):
                    if (core / member).is_file():
                        sources.add(member)
                    elif not (Path(build) / 'WebCore/DerivedSources' / member).is_file():
                        raise SystemExit(f'g7: ERROR: missing unified member {member} in {path}')
    return sources
