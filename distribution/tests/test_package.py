# SPDX-License-Identifier: MIT OR Apache-2.0
# Copyright (c) 2026 Margen contributors
"""Checks of the release tooling that need no engine: tags, archives, wheels, headers, the build script's SHA-256.

    python3 -m unittest discover -s distribution/tests
"""
import base64
import hashlib
import json
import shutil
import subprocess
import sys
import tempfile
import unittest
import zipfile
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
import package  # noqa: E402


class Tags(unittest.TestCase):
    def test_a_release_tag_must_name_the_workspace_version(self):
        version = package.workspace_version()
        self.assertEqual(package.parse_tag(f"v{version}"), (version, False))
        self.assertEqual(package.parse_tag(f"test-v{version}"), (version, True))
        for bad in ("v9.9.9", "0.0.1", f"v{version}-rc1", f"vv{version}", "test-v1.2", ""):
            with self.assertRaises(SystemExit, msg=bad):
                package.parse_tag(bad)


class Licences(unittest.TestCase):
    def test_and_terms_are_split_at_the_top_level_only(self):
        self.assertEqual(package.split_and("A AND (B OR C) AND D"), ["A", "(B OR C)", "D"])
        self.assertEqual(package.split_and("A OR B"), ["A OR B"])
        self.assertEqual(package.split_and("(A AND B) OR C"), ["(A AND B) OR C"])

    def test_every_bundled_library_names_a_licence_text_or_a_notice(self):
        for name, entry in package.CONFIG["bundled_libraries"].items():
            self.assertTrue(entry["licence"] and entry["match"], name)

    def test_the_licence_files_every_package_carries_exist(self):
        for name in package.LICENCE_FILES:
            self.assertTrue((package.ROOT / name).is_file(), name)


class Archives(unittest.TestCase):
    def test_a_tar_is_the_same_bytes_every_time(self):
        with tempfile.TemporaryDirectory() as temporary:
            source = Path(temporary) / "source"
            (source / "lib").mkdir(parents=True)
            (source / "lib/a.so").write_bytes(b"binary" * 1000)
            (source / "lib/a.so").chmod(0o755)
            (source / "README.md").write_text("hello")
            package.write_tar(source, Path(temporary) / "one.tar.gz", "pkg")
            (source / "README.md").touch()          # a new modification time changes nothing
            package.write_tar(source, Path(temporary) / "two.tar.gz", "pkg")
            self.assertEqual(package.sha256_file(Path(temporary) / "one.tar.gz"), package.sha256_file(Path(temporary) / "two.tar.gz"))
            import tarfile
            with tarfile.open(Path(temporary) / "one.tar.gz") as archive:
                modes = {m.name: m.mode for m in archive.getmembers()}
            self.assertEqual(modes["pkg/lib/a.so"], 0o755)
            self.assertEqual(modes["pkg/README.md"], 0o644)
            self.assertTrue(all(name == "pkg" or name.startswith("pkg/") for name in modes))

    def test_a_wheel_lists_every_file_in_its_record(self):
        with tempfile.TemporaryDirectory() as temporary:
            tree = Path(temporary) / "tree"
            (tree / "m").mkdir(parents=True)
            (tree / "m/__init__.py").write_text("x = 1\n")
            (tree / "m-1.0.dist-info").mkdir()
            (tree / "m-1.0.dist-info/METADATA").write_text("Name: m\n")
            wheel = Path(temporary) / "m-1.0-py3-none-any.whl"
            package.write_wheel(wheel, tree, "m-1.0.dist-info")
            with zipfile.ZipFile(wheel) as archive:
                record = archive.read("m-1.0.dist-info/RECORD").decode().splitlines()
                for line in record:
                    name, digest, size = line.split(",")
                    if name.endswith("RECORD"):
                        self.assertEqual((digest, size), ("", ""))
                        continue
                    data = archive.read(name)
                    expected = "sha256=" + base64.urlsafe_b64encode(hashlib.sha256(data).digest()).rstrip(b"=").decode()
                    self.assertEqual((digest, int(size)), (expected, len(data)), name)
                self.assertEqual(len(record), len(archive.namelist()))


class Headers(unittest.TestCase):
    def test_the_sdk_ships_every_header_the_entry_headers_include(self):
        found = package.header_closure(package.ENTRY_HEADERS)
        for name in ("margen/margen.h", "margen/margen.hpp", "margen/abi.h", "margen/common.h", "margen/dom.h", "margen/html.h", "margen/svg.h",
                     "margen/cssom.h", "margen/cssom_view.h", "margen/web_animations.h", "margen/window.h", "margen/web.hpp", "margen/web_runtime.hpp"):
            self.assertIn(name, found)
        # Nothing the SDK ships includes a header it does not ship.
        for name, path in found.items():
            for included in package.INCLUDE.findall(path.read_text()):
                self.assertIn(included, found, f"{name} includes {included}")

    def test_the_templates_leave_no_placeholder_behind(self):
        for template in sorted((package.HERE / "sdk").glob("*.in")):
            text = template.read_text()
            for key in ("@VERSION@", "@MAJOR@", "@MINOR@", "@REPOSITORY@", "@LIBRARY@"):
                text = text.replace(key, "x")
            self.assertNotIn("@", text.replace("@margen", ""), template.name)


class RustCrates(unittest.TestCase):
    def test_the_published_crates_can_still_be_staged_from_the_sources(self):
        """stage_abi and stage_margen rewrite parts of the workspace's sources; a change that moves one of those parts
        would otherwise be found only on the day of a release."""
        with tempfile.TemporaryDirectory() as folder:
            folder = Path(folder)
            ffi = folder / "ffi.rs"
            ffi.write_text("#[allow(unused_imports)]\nuse cssstyle::sys::*;\n")  # the one line staging looks for
            package.stage_abi(folder / "margen-abi", "0.0.0", ffi, "")
            package.stage_margen(folder / "margen", "0.0.0", ffi)
            # Neither crate depends on the engine's own crates, so their code must not name them.
            for source in sorted(folder.glob("*/src/**/*.rs")):
                code = [line for line in source.read_text().splitlines() if not line.lstrip().startswith("//")]
                for name in ("margen_wtf", "margen_platform"):
                    self.assertNotIn(name, "\n".join(code), f"{source.relative_to(folder)} names {name}")


class BuildScript(unittest.TestCase):
    @unittest.skipUnless(shutil.which("rustc"), "needs rustc")
    def test_the_crates_build_script_checks_sha256_correctly(self):
        # The build script of the published crate carries its own SHA-256, so that the check needs no tool: its own unit tests.
        with tempfile.TemporaryDirectory() as temporary:
            work = Path(temporary)
            text = (package.HERE / "rust/build.rs").read_text().replace("@REPOSITORY@", "r").replace("@DOWNLOAD_BASE@", "d")
            (work / "build.rs").write_text(text)
            (work / "release.txt").write_text("tag v0.0.1\ncommit " + "0" * 40 + "\nx86_64-unknown-linux-gnu " + "0" * 64 + "\n")
            subprocess.run(["rustc", "--edition", "2021", "--test", "build.rs", "-o", "build-tests"], cwd=work, check=True)
            subprocess.run(["./build-tests"], cwd=work, check=True)


class Verify(unittest.TestCase):
    def test_a_release_with_a_missing_or_changed_file_is_refused(self):
        version = package.workspace_version()
        with tempfile.TemporaryDirectory() as temporary:
            folder = Path(temporary)

            def command(name):
                return subprocess.run([sys.executable, package.HERE / "package.py", name, "--folder", folder], capture_output=True, text=True)

            names = package.release_files(version)
            self.assertIn(f"margen-{version}.tgz", names)
            for name in names:
                (folder / name).write_text(name)
            self.assertNotEqual(command("verify").returncode, 0, "no SHA256SUMS yet")
            (folder / "margen-unpacked").mkdir()
            (folder / "margen-unpacked" / "margen.h").write_text("not published by itself")
            command("sums")
            self.assertNotIn("margen.h", (folder / "SHA256SUMS").read_text())
            self.assertEqual(command("verify").returncode, 0)
            (folder / names[0]).write_text("something else")
            self.assertIn(names[0], command("verify").stderr)
            (folder / names[0]).unlink()
            command("sums")
            self.assertIn(f"lacks {names[0]}", command("verify").stderr)


class Configuration(unittest.TestCase):
    def test_the_targets_are_complete(self):
        for target, config in package.CONFIG["targets"].items():
            for key in ("library", "runner", "npm_os", "npm_cpu", "wheel_platform"):
                self.assertIn(key, config, target)

    def test_the_python_project_and_its_module_are_named_as_released(self):
        # PyPI's `margen` is another project's: ours is installed as `margen-engine` and imported as `margen`.
        names = package.CONFIG["packages"]["margen"]
        self.assertEqual(package.pyproject()["name"], names["python"])
        self.assertEqual(names["python"], "margen-engine")
        self.assertTrue((package.ROOT / "bindings/python/src" / names["python_module"] / "__init__.py").is_file())

    def test_the_bundled_libraries_are_json_the_tool_can_match(self):
        json.dumps(package.CONFIG)


if __name__ == "__main__":
    unittest.main()
