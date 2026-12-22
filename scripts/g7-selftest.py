#!/usr/bin/env python3
# SPDX-License-Identifier: MIT OR Apache-2.0
# Copyright (c) 2026 Margen contributors
"""Regression cases for the six PR #24 gate review findings. No engine build required."""
import importlib.util
import os
from pathlib import Path
import subprocess
import sys
import tempfile
import unittest
from unittest.mock import patch

SCRIPTS = Path(__file__).resolve().parent
sys.path.insert(0, str(SCRIPTS))


def load(name):
    spec = importlib.util.spec_from_file_location(name, SCRIPTS / f'{name}.py')
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    return module


closure, includes, partition = [load(name) for name in ('g7-closure', 'g7-includes', 'g7-partition')]
import g7_build


class GateRegressions(unittest.TestCase):
    def test_1_duplicate_archive_symbols_and_discovery(self):
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory)
            archives = []
            for i in range(2):
                source = root / f'duplicate{i}.c'
                source.write_text('int review_known_duplicate(void) { return 24; }\n')
                obj, archive = root / f'duplicate{i}.o', root / f'libduplicate{i}.a'
                subprocess.run([os.environ.get('CC', 'cc'), '-c', str(source), '-o', str(obj)], check=True)
                subprocess.run(['ar', 'rcs', str(archive), str(obj)], check=True)
                archives.append(archive)
            cargo = root / 'cargo/debug/build/example-abcd/out'
            cargo.mkdir(parents=True)
            (cargo / 'libnative.a').write_bytes(archives[1].read_bytes())
            unrelated = root / 'cargo/debug/build/example-extra-abcd/out'
            unrelated.mkdir(parents=True)
            (unrelated / 'libunrelated.a').write_bytes(archives[1].read_bytes())
            with patch.object(partition, 'ROOT', root), patch.object(partition, 'ninja_query', return_value={'bin/margen_snapshot': [str(archives[0])]}), \
                    patch.object(partition.subprocess, 'run', return_value=subprocess.CompletedProcess([], 0)), \
                    patch.dict(os.environ, {}, clear=True):
                evidence, missing = partition.discover_archives(root, {'example': []}, [root / 'cargo'])
            self.assertFalse(missing)
            self.assertEqual({e['owner'] for e in evidence.values()}, {'integrated:libduplicate0.a', 'example'})
            self.assertIn('review_known_duplicate', partition.duplicate_symbols(evidence))
            self.assertIn('g7-partition.py --report-only --discover-archives', (SCRIPTS / 'g7-gate.sh').read_text())
            with patch.object(partition, 'ROOT', root), patch.object(partition, 'ninja_query', return_value={'bin/margen_snapshot': [str(archives[0])]}), \
                    patch.object(partition.subprocess, 'run', return_value=subprocess.CompletedProcess([], 0)), \
                    patch.dict(os.environ, {}, clear=True):
                _, missing = partition.discover_archives(root, {'unbuilt': []}, [root / 'empty'])
            self.assertEqual(missing, ['unbuilt'])

    def test_1_driver_rejects_duplicate_and_unavailable_archive_evidence(self):
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory)
            scripts = root / 'scripts'
            scripts.mkdir()
            (scripts / 'g7-gate.sh').write_text((SCRIPTS / 'g7-gate.sh').read_text())
            build = root / 'configured'
            build.mkdir()
            (build / 'CMakeCache.txt').write_text('MARGEN_PROFILE_CORE:BOOL=OFF\n')
            setup = "import json, os, sys; from pathlib import Path; out=Path('build/closure/g7'); "
            stats = dict(roots=1, plain_mb=0, seams=0, capped=False, after_cuts_mb=0)
            components = {name: {mode: stats for mode in ('own', 'transitive')}
                          for name in ('pagerun', 'axtree', 'docshot', 'paintcompose')}
            components['facade'] = {mode: stats for mode in ('inventory', 'gpu')}
            link = dict(head='fixture', build=str(build), components=components)
            (scripts / 'g7-closure.py').write_text(setup + f"(out/'g7-link.json').write_text(json.dumps({link!r}))")
            (scripts / 'g7-includes.py').write_text(setup + "(out/'g7-includes.json').write_text(json.dumps(dict(components={}, violations=0, violating_files=0))); print('G7 includes: clean')")
            (scripts / 'g7-partition.py').write_text(setup +
                "assert '--discover-archives' in sys.argv; duplicate=os.environ['FIXTURE_MODE']=='duplicate'; "
                "(out/'g7-partition.json').write_text(json.dumps(dict(a=dict(duplicates={}), "
                "b=dict(complete=duplicate, missing_native_owners=[] if duplicate else ['unbuilt'], duplicate_symbols=int(duplicate)), "
                "c=dict(linked_tus=1, unmapped=0, multiple_owners={}))))")
            for mode in ('duplicate', 'unavailable'):
                env = dict(os.environ, BUILD_DIR=str(build), FIXTURE_MODE=mode)
                result = subprocess.run(['bash', str(scripts / 'g7-gate.sh')], env=env, capture_output=True, text=True)
                self.assertEqual(result.returncode, 1, result.stdout + result.stderr)
                self.assertIn('duplicate symbols' if mode == 'duplicate' else 'archive evidence unavailable', result.stdout)

    def test_2_textshape_backend_edges_only(self):
        allowed = closure.permitted_backend_edge
        self.assertTrue(allowed('WebCore::FontPlatformData::~FontPlatformData()', 'WebCore::SkiaHarfBuzzFont::~SkiaHarfBuzzFont()'))
        self.assertTrue(allowed('WebCore::FontCache::font()', 'WebCore::SkiaSystemFallbackFontCache::lookup()'))
        self.assertTrue(allowed('WebCore::SkiaHarfBuzzFont::font()', 'SkTypeface::ref()'))
        self.assertTrue(allowed('WebCore::FontCacheThreadGlobalSlot::FontCacheThreadGlobalSlot()', 'WebCore::SkiaSystemFallbackFontCache::SkiaSystemFallbackFontCache()'))
        self.assertTrue(allowed('WebCore::harfBuzzFontFunctions()::$_3::__invoke()', 'WebCore::SkiaHarfBuzzFont::glyphWidths()'))
        self.assertFalse(allowed('WebCore::FontCascade::drawText()', 'SkCanvas::drawGlyphs()'))
        self.assertTrue(allowed('SkTypeface::glyph()', 'SkCanvas::drawGlyphs()'))
        for source in ('WebCore::Page::paint()', 'WebCore::FontCascade::drawText()'):
            self.assertFalse(allowed(source, 'WebCore::GraphicsContextSkia::draw()'))
            self.assertFalse(allowed(source, 'WebCore::SkiaPaintingEngine::paint()'))
        self.assertFalse(allowed('WebCore::Page::paint()', 'WebCore::SkiaHarfBuzzFont::font()'))
        self.assertFalse(allowed('WebCore::Page::paint()', 'SkCanvas::drawGlyphs()'))
        self.assertFalse(allowed('SkTypeface::glyph()', 'GrDirectContext::flush()'))

    def test_3_core_selects_configured_snapshot_and_no_interaction_roots(self):
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory)
            (root / 'CMakeCache.txt').write_text('MARGEN_PROFILE_CORE:BOOL=ON\n')
            for target in ('margen_snapshot', 'margen_drive'):
                obj = root / f'Source/Margen/CMakeFiles/{target}.dir/Engine.cpp.o'
                obj.parent.mkdir(parents=True)
                obj.touch()
            with patch.object(g7_build.subprocess, 'run', return_value=subprocess.CompletedProcess([], 0, 'bin/margen_snapshot:\n  input: LINK\n    Source/Margen/CMakeFiles/margen_snapshot.dir/Engine.cpp.o\n', '')) as run:
                self.assertEqual(g7_build.tool_target(root), 'margen_snapshot')
                self.assertIn('bin/margen_snapshot', run.call_args.args[0])
                self.assertEqual(g7_build.tool_objects(root), [str(root / 'Source/Margen/CMakeFiles/margen_snapshot.dir/Engine.cpp.o')])
                self.assertIn('margen_snapshot.dir', includes.margen_tu(root))
                (root / 'Source/Margen/CMakeFiles/margen_snapshot.dir/Engine.cpp.o').unlink()
                with self.assertRaisesRegex(SystemExit, 'missing configured tool objects'):
                    g7_build.tool_objects(root)
            roots = closure.required_roots('pagerun', closure.PAGERUN_ROOTS, True)
            self.assertFalse(any('EventHandler::' in r or 'Editor::' in r for r in roots))
            self.assertTrue(any('FrameLoader::load' in r for r in roots))

    def test_3_configured_members_exclude_other_ports(self):
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory)
            core = root / 'WebCore'
            core.mkdir()
            (core / 'compiled.cpp').touch()
            (core / 'OtherPort.cpp').write_text('#include <MissingPlatformSDK.h>\n')
            unified = root / 'build/WebCore/DerivedSources/unified-sources/unified.cpp'
            unified.parent.mkdir(parents=True)
            unified.write_text('#include "compiled.cpp"\n')
            target = 'Source/WebCore/CMakeFiles/WebCore.dir/unified.cpp.o'
            tool_source = core / 'ToolOwned.cpp'
            tool_source.touch()
            tool_target = 'Source/Margen/CMakeFiles/margen_snapshot.dir/ToolOwned.cpp.o'
            output = f'{target}:\n  input: CXX\n    {unified}\n{tool_target}:\n  input: CXX\n    {tool_source}\n'
            with patch.object(g7_build.subprocess, 'run', return_value=subprocess.CompletedProcess([], 0, output, '')):
                self.assertEqual(g7_build.configured_webcore_sources(root / 'build', core, [target + ': CXX', tool_target + ': CXX']), {'compiled.cpp', 'ToolOwned.cpp'})

    def test_4_overlay_specific_pattern_and_conflicts(self):
        classifier = includes.Classifier()
        hit = classifier.manifest('paint/compose/PageOverlayCompositing.cpp')
        self.assertEqual(hit, ('paintcompose', False, True))
        self.assertFalse(includes.violation(hit[0], hit[2], 'gpu', False, 'GraphicsLayer.h'))
        classifier.patterns.reverse()
        self.assertEqual(classifier.manifest('paint/compose/PageOverlayCompositing.cpp'), hit)
        classifier.patterns.append(('paint/compose/PageOverlayCompositing.*', 'paintcompose', True, False))
        with self.assertRaisesRegex(ValueError, 'conflicting manifest tags'):
            classifier.manifest('paint/compose/PageOverlayCompositing.cpp')
        classifier.patterns.append(('paint/compose/*', 'pagerun', False, False))
        with self.assertRaisesRegex(ValueError, 'conflicting manifest owners'):
            classifier.manifest('paint/compose/Other.cpp')

    def test_5_each_required_and_forbidden_root(self):
        graph = {'node_size': [1], 'node_name': ['clean'], 'defs': {0: 0}, 'edges': {}}
        with patch.dict(closure.G, graph=graph, allnames={0: 'clean'}, dgroup={0: 'own'}, def_names=[(0, 'clean')], clear=True):
            result = closure.measure(('test', 'own', ['clean', 'MissingRequiredRoot'], 'forbidden', None, [], 10))[2]
            self.assertIn('MissingRequiredRoot', result['error'])
            result = closure.measure(('test', 'own', ['clean'], 'clean', None, [], 10))[2]
            self.assertIn('forbidden roots: clean', result['error'])
            result = closure.measure(('test', 'own', ['clean'], 'forbidden', None, [], 10))[2]
            self.assertEqual(result['seams'], 0)

    def test_6_missing_dependency_named_and_compiler_fails(self):
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory)
            missing = 'WebCore/DefinitelyMissingReviewHeader.h'
            with self.assertRaisesRegex(ValueError, missing):
                includes.dependency_path(root, missing)
            generated = root / 'generated.h'
            generated.touch()
            self.assertEqual(includes.dependency_path(root, 'generated.h'), generated)
            broken_link = root / 'broken.h'
            broken_link.symlink_to(root / 'absent.h')
            with self.assertRaisesRegex(ValueError, 'broken.h'):
                includes.dependency_path(root, 'broken.h')
            tu = root / 'test.cpp'
            tu.write_text(f'#include "{missing}"\n')
            result = subprocess.run([os.environ.get('CXX', 'clang++-20'), '-MM', str(tu)], capture_output=True, text=True)
            self.assertNotEqual(result.returncode, 0)
            self.assertIn(missing, result.stderr)


if __name__ == '__main__':
    unittest.main(verbosity=2)
