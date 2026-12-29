#!/usr/bin/env python3
# SPDX-License-Identifier: MIT OR Apache-2.0
# Copyright (c) 2026 Margen contributors
"""Installs each release artifact the way a user does, in a clean machine, and runs the shared conformance suite through it.

    smoke.py python  --wheel FILE
    smoke.py bun     --main FILE --native FILE
    smoke.py c       --sdk FILE
    smoke.py rust    --release DIR --crates DIR --tag TAG [--scenario download|checksum|fallback] [--source DIR]

The suites are the repository's own (bindings/conformance/cases.json and each language's runner), run against the *installed*
package, not against the repository's sources. The machine is meant to be clean: no compiler tools for Python and Bun, no
Margen sources, none of the libraries the engine needs unless the artifact is meant to carry them. `docker/release.Dockerfile`
builds one such image per language. Each command exits 0 only if every step passed and every conformance case ran.
"""
import argparse
import functools
import http.server
import os
import shutil
import subprocess
import sys
import tempfile
import threading
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
BINDINGS = ROOT / "bindings"


def run(*args, **kwargs):
    print("+", " ".join(str(a) for a in args), flush=True)
    kwargs.setdefault("check", True)
    return subprocess.run([str(a) for a in args], **kwargs)


def check_report(language, report):
    """The suite's own checker: every case of the suite is in the report, as passed or as not applicable with a reason."""
    run(sys.executable, BINDINGS / "conformance/check.py", language, report)


def python(args):
    with tempfile.TemporaryDirectory() as temporary:
        work = Path(temporary)
        run(sys.executable, "-m", "venv", work / "venv")
        interpreter = work / "venv/bin/python"
        run(interpreter, "-m", "pip", "install", "--no-index", "--no-deps", args.wheel)
        # The first thing a user does, from a folder that has no Margen in it.
        run(interpreter, "-c", """
import margen
window = margen.Window(html="<article class=card><h1>Hello</h1></article>", width=800, engines=[margen.Style()])
document = window.document
assert document.first_child.node_name == "HTML", document.first_child.node_name
card = document.create_element("div")
card.class_list.add("card", "wide")
assert card.get_attribute("class") == "card wide", card.get_attribute("class")
assert window.inner_width == 800
page = margen.Window(html="<span>iii</span><span>WWW</span>", engines=[margen.Style(), margen.Layout()])
narrow, wide = (span.get_bounding_client_rect().width for span in page.document.query_selector_all("span"))
assert 0 < narrow < wide, (narrow, wide)
print("python: a window, a parsed page, an element, a class list and the width of a text work")
""", cwd=work, env={**os.environ, "MARGEN_NATIVE": "1"})   # 1: fail if the wheel's compiled module does not load
        # The suite, with its cases laid out as the test expects them (tests/ next to conformance/), importing the installed package.
        (work / "python/tests").mkdir(parents=True)
        for test in ("test_conformance.py", "test_dom.py"):
            shutil.copy2(BINDINGS / "python/tests" / test, work / "python/tests")
        (work / "conformance").mkdir()
        shutil.copy2(BINDINGS / "conformance/cases.json", work / "conformance")
        report = work / "python.txt"
        env = {k: v for k, v in os.environ.items() if k != "MARGEN_LIBRARY"}
        located = run(interpreter, "-c", "import margen; margen.Window(); import margen._runtime as r; print(r._library._name)",
                      capture_output=True, text=True, cwd=work, env=env).stdout.strip()
        print(f"python: the library the package loaded is {located}")
        if "site-packages/margen/" not in located:
            sys.exit(f"python: expected the library inside the installed package, got {located}")
        # The suite's support code names the library it tests (the test double, if none is named); it is the one just found.
        env.update(MARGEN_LIBRARY=located, MARGEN_CONFORMANCE_REPORT=str(report))
        env["PYTHONFAULTHANDLER"] = "1"
        run(interpreter, "-u", "-m", "unittest", "discover", "-s", "tests", "-p", "test_conformance.py", cwd=work / "python", env=env)
        check_report("python", report)


def bun(args):
    with tempfile.TemporaryDirectory() as temporary:
        work = Path(temporary)
        project = work / "app"
        project.mkdir()
        main, native = Path(args.main).resolve(), Path(args.native).resolve()
        (project / "package.json").write_text(
            '{"name":"smoke","private":true,"dependencies":{"margen":"file:%s"},"overrides":{"@margen/margen-linux-x64":"file:%s"},'
            '"resolutions":{"@margen/margen-linux-x64":"file:%s"}}\n' % (main, native, native))
        run("bun", "install", cwd=project)
        # The package finds its library through the platform package, with nothing set.
        env = {k: v for k, v in os.environ.items() if k != "MARGEN_LIBRARY"}
        run("bun", "-e", """
import { Window, Style, Layout } from 'margen';
const window = new Window({ html: '<article class=card><h1>Hello</h1></article>', width: 800, engines: [new Style()] });
const document = window.document;
if (document.firstChild.nodeName !== 'HTML') throw new Error(document.firstChild.nodeName);
const card = document.createElement('div');
card.classList.add('card', 'wide');
if (card.getAttribute('class') !== 'card wide') throw new Error(card.getAttribute('class'));
if (window.innerWidth !== 800) throw new Error('width');
const page = new Window({ html: '<span>iii</span><span>WWW</span>', engines: [new Style(), new Layout()] });
const [narrow, wide] = [...page.document.querySelectorAll('span')].map((span) => span.getBoundingClientRect().width);
if (!(0 < narrow && narrow < wide)) throw new Error(`${narrow} ${wide}`);
console.log('bun: a window, a parsed page, an element, a class list and the width of a text work');
""", cwd=project, env=env)
        library = next((project / "node_modules/@margen/margen-linux-x64/margen").glob("libmargen.so"))
        print(f"bun: the platform package holds {library}")
        # The suite against the installed package: its runner expects lib/ beside test/ and the cases two folders up.
        (work / "js/test").mkdir(parents=True)
        shutil.copy2(BINDINGS / "js/test/conformance.mjs", work / "js/test")
        os.symlink(project / "node_modules/margen/lib", work / "js/lib")
        (work / "conformance").mkdir()
        shutil.copy2(BINDINGS / "conformance/cases.json", work / "conformance")
        report = work / "bun.txt"
        env.update(MARGEN_LIBRARY=str(library), MARGEN_CONFORMANCE_REPORT=str(report))
        run("bun", work / "js/test/conformance.mjs", cwd=work / "js", env=env)
        check_report("bun", report)


def c(args):
    with tempfile.TemporaryDirectory() as temporary:
        work = Path(temporary)
        run("tar", "-xzf", args.sdk, "-C", work)
        sdk, = [p for p in work.iterdir() if p.is_dir()]
        cases = BINDINGS / "conformance/cases.json"
        env = dict(os.environ, LD_LIBRARY_PATH=str(sdk / "lib"))
        # pkg-config, C
        flags = run("pkg-config", "--cflags", "--libs", "margen", capture_output=True, text=True, env=dict(env, PKG_CONFIG_PATH=str(sdk / "lib/pkgconfig"))).stdout.split()
        report = work / "c-pkgconfig.txt"
        run("cc", "-std=c11", "-O1", "-Wall", "-Wextra", "-Werror", "-pedantic", "-o", work / "conformance-c", BINDINGS / "c/test/conformance.c", *flags, "-lpthread")
        run(work / "conformance-c", cases, env=dict(env, MARGEN_CONFORMANCE_REPORT=str(report)))
        check_report("c", report)
        # CMake, C and C++ (the library is found from the SDK folder alone)
        project = work / "cmake"
        project.mkdir()
        (project / "CMakeLists.txt").write_text(f"""cmake_minimum_required(VERSION 3.20)
project(smoke C CXX)
find_package(margen {args.version} CONFIG REQUIRED)
add_executable(conformance_c {BINDINGS}/c/test/conformance.c)
set_target_properties(conformance_c PROPERTIES C_STANDARD 11)
target_link_libraries(conformance_c PRIVATE margen::margen pthread)
add_executable(conformance_cpp {BINDINGS}/cpp/test/conformance.cpp)
target_link_libraries(conformance_cpp PRIVATE margen::margen_cxx pthread)
""")
        run("cmake", "-S", project, "-B", project / "build", f"-DCMAKE_PREFIX_PATH={sdk}", "-DCMAKE_BUILD_TYPE=Release")
        run("cmake", "--build", project / "build", "--parallel")
        for language, binary in (("c", "conformance_c"), ("cpp", "conformance_cpp")):
            report = work / f"cmake-{language}.txt"
            # No LD_LIBRARY_PATH: CMake puts the SDK's folder in the program's run path.
            clean = {k: v for k, v in os.environ.items() if k != "LD_LIBRARY_PATH"}
            run(project / "build" / binary, cases, env=dict(clean, MARGEN_CONFORMANCE_REPORT=str(report)))
            check_report(language, report)
        # A version this SDK cannot be is refused, as the config's version file says.
        (project / "CMakeLists.txt").write_text("cmake_minimum_required(VERSION 3.20)\nproject(smoke C)\nfind_package(margen 9.0 CONFIG REQUIRED)\n")
        refused = subprocess.run(["cmake", "-S", project, "-B", project / "build3", f"-DCMAKE_PREFIX_PATH={sdk}"], capture_output=True, text=True)
        if refused.returncode == 0:
            sys.exit("c: find_package(margen 9.0) was met by an SDK of another major version")
        print("c: find_package refuses an incompatible version, as it should")


class Quiet(http.server.SimpleHTTPRequestHandler):
    def log_message(self, *args):
        pass


def serve(directory):
    server = http.server.ThreadingHTTPServer(("127.0.0.1", 0), functools.partial(Quiet, directory=str(directory)))
    threading.Thread(target=server.serve_forever, daemon=True).start()
    return server, f"http://127.0.0.1:{server.server_address[1]}"


def rust(args):
    release, crates = Path(args.release).resolve(), Path(args.crates).resolve()
    with tempfile.TemporaryDirectory() as temporary:
        work = Path(temporary)
        # The release page: <base>/<tag>/<asset>.
        site = work / "site"
        (site / args.tag).mkdir(parents=True)
        for archive in release.glob("margen-*.tar.gz"):
            shutil.copy2(archive, site / args.tag)
        workspace = work / "crates"
        shutil.copytree(crates, workspace, ignore=shutil.ignore_patterns("target"))
        env = {k: v for k, v in os.environ.items() if not k.startswith("MARGEN_")}
        env["CARGO_TARGET_DIR"] = str(work / "target")
        report = work / "rust.txt"

        if args.scenario == "download":
            server, base = serve(site)
            env.update(MARGEN_RELEASE_BASE_URL=base, MARGEN_CONFORMANCE_REPORT=str(report))
            # The crate's own tests (the shared suite among them), on the library the build downloaded.
            run("cargo", "test", "--release", "-p", "margen", cwd=workspace, env=env)
            check_report("rust", report)
            server.shutdown()
        elif args.scenario == "checksum":
            # An archive that is not the one the crate was published with is never used, and the build says so.
            server, base = serve(site)
            tampered = site / args.tag / next(p.name for p in (site / args.tag).glob("*.tar.gz"))
            data = bytearray(tampered.read_bytes())
            data[len(data) // 2] ^= 0xFF
            tampered.write_bytes(bytes(data))
            env.update(MARGEN_RELEASE_BASE_URL=base)
            result = subprocess.run(["cargo", "build", "--release", "-p", "margen"], cwd=workspace, env=env, capture_output=True, text=True)
            server.shutdown()
            sys.stdout.write(result.stderr[-1500:])
            if result.returncode == 0 or "SHA-256" not in result.stderr:
                sys.exit("rust: a tampered SDK archive was not refused with a checksum error")
            print("rust: the tampered archive was refused")
        elif args.scenario == "fallback":
            # No archive on the release page: the engine is built from source (from --source, the checkout, whose build is cached).
            (work / "empty").mkdir()
            server, base = serve(work / "empty")
            env.update(MARGEN_RELEASE_BASE_URL=base, MARGEN_SOURCE_DIR=args.source, MARGEN_SOURCE_TARGET_DIR=str(Path(args.source) / "target"),
                       MARGEN_CONFORMANCE_REPORT=str(report))
            result = run("cargo", "test", "--release", "-p", "margen", "--test", "window", cwd=workspace, env=env, capture_output=True, text=True, check=False)
            server.shutdown()
            sys.stdout.write(result.stdout[-1500:] + result.stderr[-3000:])
            if result.returncode != 0:
                sys.exit("rust: the crate built from source did not pass its test")
            if "building Margen's engine from source" not in result.stderr + result.stdout:
                sys.exit("rust: the source build did not run")
            print("rust: with no archive to download, the crate built the engine from source and passed its test")


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    commands = parser.add_subparsers(dest="command", required=True)
    p = commands.add_parser("python")
    p.add_argument("--wheel", required=True)
    p = commands.add_parser("bun")
    p.add_argument("--main", required=True)
    p.add_argument("--native", required=True)
    p = commands.add_parser("c")
    p.add_argument("--sdk", required=True)
    p.add_argument("--version", required=True)
    p = commands.add_parser("rust")
    p.add_argument("--release", required=True)
    p.add_argument("--crates", required=True)
    p.add_argument("--tag", required=True)
    p.add_argument("--scenario", choices=["download", "checksum", "fallback"], default="download")
    p.add_argument("--source")
    args = parser.parse_args()
    {"python": python, "bun": bun, "c": c, "rust": rust}[args.command](args)


if __name__ == "__main__":
    main()
