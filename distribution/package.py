#!/usr/bin/env python3
# SPDX-License-Identifier: MIT OR Apache-2.0
# Copyright (c) 2026 Margen contributors
"""Turns the engine's shared library into everything a release publishes.

One library, libmargen (`cargo build --release -p margen`), is what every supported language loads. This tool packs it, and
the files each language needs beside it, per target:

    plan        read a release tag, check it against the workspace version, print what the release workflow needs to know
    sdk         the C and C++ SDK: lib/, include/, pkg-config and CMake files, licences  (margen-<version>-<target>.tar.gz)
    wheel       the Python wheel: the bindings, libmargen and the system libraries it needs, repaired by auditwheel
    npm-native  the npm package that holds libmargen for one operating system and CPU (Bun loads it)
    npm         the npm package with the JavaScript bindings
    rust        the two crates.io packages (margen-abi, margen): Rust sources and the build script that fetches the SDK
    sums        SHA256SUMS of every file in a folder
    contents    check that every library in the packages, or needed by them, is listed with its licence and has its notice
    verify      check that a folder holds every file a release publishes, and that each matches SHA256SUMS

The design, and why each piece is as it is: docs/DISTRIBUTION.md. How to use the results: docs/INSTALL.md.

Everything here is deterministic for the same inputs (sorted entries, fixed timestamps), so a rebuilt archive has the same
SHA-256, which is what the crates embed.
"""
import argparse
import base64
import functools
import gzip
import hashlib
import io
import json
import os
import re
import shutil
import stat
import subprocess
import sys
import tarfile
import tempfile
import tomllib
import zipfile
from pathlib import Path

import libraries

ROOT = libraries.ROOT
HERE = Path(__file__).resolve().parent
CONFIG = json.loads((HERE / "release.json").read_text())
REPOSITORY = CONFIG["repository"]

# The files every package carries, beside its own: the project's licences and the notices of what is bundled.
LICENCE_FILES = ["LICENSE.md", "LICENSE-MIT", "LICENSE-APACHE", "COPYING.LGPL-2.1", "NOTICE.md", "THIRD_PARTY_NOTICES.md"]
# The folders that hold the C headers the SDK ships (the generated web API of each crate, and the crate's own includes).
HEADER_ROOTS = [
    "crates/margen/include",
    "crates/margen/webapi",
    "crates/loader/include",
    "crates/internal/margen-abi/include",
    "crates/domtree/webapi",
    "crates/markdom/webapi",
    "crates/svgdom/webapi",
    "crates/cssstyle/webapi",
    "crates/boxlayout/webapi",
    "crates/animtimeline/webapi",
]
# What a program includes; the SDK ships these and every header they include, found by following the includes.
ENTRY_HEADERS = ["margen/margen.h", "margen/margen.hpp"]


def die(message):
    print(f"package.py: {message}", file=sys.stderr)
    sys.exit(1)


def run(*args, **kwargs):
    kwargs.setdefault("check", True)
    return subprocess.run([str(a) for a in args], **kwargs)


def sha256_file(path):
    digest = hashlib.sha256()
    with open(path, "rb") as stream:
        for chunk in iter(lambda: stream.read(1 << 20), b""):
            digest.update(chunk)
    return digest.hexdigest()


def workspace_version():
    return tomllib.loads((ROOT / "Cargo.toml").read_text())["workspace"]["package"]["version"]


def crate_licence(crate_dir):
    manifest = tomllib.loads((ROOT / crate_dir / "Cargo.toml").read_text())
    return manifest["package"]["license"]


def target_config(target):
    try:
        return CONFIG["targets"][target]
    except KeyError:
        die(f"{target} is not a supported target (distribution/release.json lists {', '.join(CONFIG['targets'])})")


# ---- tags -------------------------------------------------------------------------------------------------------------

TAG = re.compile(r"^(test-)?v((?:0|[1-9][0-9]*)\.(?:0|[1-9][0-9]*)\.(?:0|[1-9][0-9]*))$")


def parse_tag(tag):
    """(version, is_test) for `v1.2.3` (a release) or `test-v1.2.3` (a rehearsal: everything but publishing)."""
    match = TAG.match(tag)
    if not match:
        die(f"{tag!r} is not a release tag: use vMAJOR.MINOR.PATCH, or test-vMAJOR.MINOR.PATCH for a rehearsal")
    version = match.group(2)
    if version != workspace_version():
        die(f"the tag {tag} names version {version}, but the workspace (Cargo.toml) is at {workspace_version()}: change one of them")
    return version, bool(match.group(1))


def plan(args):
    version, test = parse_tag(args.tag)
    # The release's page names the tag it was made for; a rehearsal never reaches a registry or a release page.
    lines = {"version": version, "tag": args.tag, "publish": "false" if test else "true"}
    for key, value in lines.items():
        print(f"{key}={value}")


# ---- archives and files -----------------------------------------------------------------------------------------------


def normalised_mode(path):
    return 0o755 if (path.stat().st_mode & stat.S_IXUSR) or path.is_dir() else 0o644


def write_tar(source, destination, top, gzipped=True):
    """A deterministic tar (sorted, no owners, time 0) of `source`, whose entries all start with `top/`."""
    source, destination = Path(source), Path(destination)
    buffer = io.BytesIO()
    with tarfile.open(fileobj=buffer, mode="w", format=tarfile.GNU_FORMAT) as archive:
        entries = [source] + sorted(source.rglob("*"), key=lambda p: p.relative_to(source).as_posix())
        for path in entries:
            relative = path.relative_to(source).as_posix()
            name = top if relative == "." else f"{top}/{relative}"
            info = tarfile.TarInfo(name)
            info.mtime = 0
            info.uid = info.gid = 0
            info.uname = info.gname = ""
            if path.is_symlink():
                info.type = tarfile.SYMTYPE
                info.linkname = os.readlink(path)
                info.mode = 0o777
                archive.addfile(info)
            elif path.is_dir():
                info.type = tarfile.DIRTYPE
                info.mode = 0o755
                archive.addfile(info)
            else:
                info.size = path.stat().st_size
                info.mode = normalised_mode(path)
                with open(path, "rb") as stream:
                    archive.addfile(info, stream)
    data = buffer.getvalue()
    destination.parent.mkdir(parents=True, exist_ok=True)
    if gzipped:
        with open(destination, "wb") as raw, gzip.GzipFile(fileobj=raw, mode="wb", mtime=0, compresslevel=9, filename="") as zipped:
            zipped.write(data)
    else:
        destination.write_bytes(data)


def copy_tree(source, destination, ignore=None):
    shutil.copytree(source, destination, ignore=ignore or shutil.ignore_patterns("__pycache__", "*.pyc"), dirs_exist_ok=True)


def copy_licence_texts(destination):
    """Every licence text in LICENSES/, and the notices of the bundled fonts under fonts/."""
    copy_tree(ROOT / "LICENSES", destination)
    copy_tree(ROOT / "crates/support/margen-fonts/notices", destination / "fonts")


def copy_licences(destination, texts=True):
    """The project's licence files, and (with `texts`) the licence texts and font notices under licenses/."""
    destination = Path(destination)
    destination.mkdir(parents=True, exist_ok=True)
    for name in LICENCE_FILES:
        source = ROOT / name
        if not source.is_file():
            die(f"{name} is missing: every package carries it")
        shutil.copy2(source, destination / name)
    if texts:
        copy_licence_texts(destination / "licenses")


# ---- the SDK ----------------------------------------------------------------------------------------------------------

INCLUDE = re.compile(r'^\s*#\s*include\s*[<"](margen/[^>"]+)[>"]', re.MULTILINE)


def header_closure(entries):
    """Every header that `entries` include, directly or not, with the folder each comes from."""
    found = {}
    pending = list(entries)
    while pending:
        name = pending.pop()
        if name in found:
            continue
        for root in HEADER_ROOTS:
            path = ROOT / root / name
            if path.is_file():
                found[name] = path
                pending.extend(INCLUDE.findall(path.read_text()))
                break
        else:
            die(f"a header includes <{name}>, which is in none of {HEADER_ROOTS}: add its folder to HEADER_ROOTS in package.py")
    return found


def copy_library_notices(found, destination):
    """The notices of the system libraries `found` (libraries.system_libraries) into `destination`: the licence files of each,
    the licence texts those point to, and libraries.json, which says for each library its version, its licence, the names of
    its notices and where the source of that version is."""
    destination.mkdir(parents=True, exist_ok=True)
    listing, common = [], set()
    for entry in found:
        notices = libraries.notice_files(entry)
        for name, file in notices.items():
            if not file.is_file():
                die(f"{entry['soname']} has no notice {file}: every library comes with its licence")
            shutil.copyfile(file, destination / name)
            common.update(libraries.COMMON_LICENCE.findall(file.read_text(errors="replace")))
        key = libraries.listed_as(Path(entry["path"]).name)
        listing.append({
            "soname": entry["soname"], "library": key, "licence": CONFIG["bundled_libraries"][key]["licence"], "notices": sorted(notices),
            "package": entry["package"], "version": entry["version"],
            "source": f"https://launchpad.net/ubuntu/+source/{entry['source_package']}/{entry['source_version']}"})
    (destination / "common-licenses").mkdir(exist_ok=True)
    for name in sorted(common):
        shutil.copyfile(libraries.COMMON_LICENCES / name, destination / "common-licenses" / name)
    (destination / "libraries.json").write_text(json.dumps(listing, indent=2) + "\n")


def sdk(args):
    target = args.target
    config = target_config(target)
    version = args.version or workspace_version()
    library = Path(args.library).resolve()
    if not library.is_file() or library.stat().st_size < 1_000_000:
        die(f"{library} is not the engine's library (missing, or smaller than 1 MB)")
    data = library.read_bytes()
    for symbol in (b"margen_window_new", b"margen_abi_version", b"margen_init"):
        if symbol not in data:
            die(f"{library} does not export {symbol.decode()}: it is not libmargen of the engine (the test double cannot be packaged)")
    if b"margen_testdouble" in data:
        die(f"{library} is the bindings' test double, not the engine")
    del data
    # Before anything is packed: a library whose licence is not known stops the release here.
    try:
        found = libraries.check(library)
    except libraries.LibraryError as error:
        die(error)

    name = f"margen-{version}-{target}"
    output = Path(args.output).resolve()
    stage = output / name
    shutil.rmtree(stage, ignore_errors=True)
    (stage / "lib").mkdir(parents=True)
    shutil.copy2(library, stage / "lib" / config["library"])
    (stage / "lib" / config["library"]).chmod(0o755)

    for header, path in sorted(header_closure(ENTRY_HEADERS).items()):
        (stage / "include" / header).parent.mkdir(parents=True, exist_ok=True)
        shutil.copy2(path, stage / "include" / header)

    major, minor, _ = version.split(".")
    substitutions = {"@VERSION@": version, "@MAJOR@": major, "@MINOR@": minor, "@REPOSITORY@": REPOSITORY, "@LIBRARY@": config["library"],
                     "@PACKAGES@": " ".join(libraries.packages_to_install())}

    def render(template, destination):
        text = (HERE / "sdk" / template).read_text()
        for key, value in substitutions.items():
            text = text.replace(key, value)
        destination.parent.mkdir(parents=True, exist_ok=True)
        destination.write_text(text)

    render("margen.pc.in", stage / "lib/pkgconfig/margen.pc")
    render("margen-config.cmake.in", stage / "lib/cmake/margen/margen-config.cmake")
    render("margen-config-version.cmake.in", stage / "lib/cmake/margen/margen-config-version.cmake")
    render("README.md.in", stage / "README.md")

    docs = stage / "share/doc/margen"
    copy_licences(docs)
    copy_library_notices(found, docs / "system")

    archive = output / f"{name}.tar.gz"
    write_tar(stage, archive, name)
    (output / f"{name}.tar.gz.sha256").write_text(f"{sha256_file(archive)}  {archive.name}\n")
    print(f"sdk: {archive} {archive.stat().st_size} bytes, {len(list((stage / 'include').rglob('*.h*')))} headers, "
          f"needs {', '.join(e['soname'] for e in found)}")


# ---- the wheel --------------------------------------------------------------------------------------------------------


def record_line(relative, data):
    digest = base64.urlsafe_b64encode(hashlib.sha256(data).digest()).rstrip(b"=").decode()
    return f"{relative},sha256={digest},{len(data)}"


def split_and(expression):
    """The terms of an SPDX expression joined by AND at its top level: "A AND (B OR C)" gives ["A", "(B OR C)"]."""
    terms, depth, current = [], 0, ""
    for word in expression.split(" "):
        depth += word.count("(") - word.count(")")
        if word == "AND" and depth == 0:
            terms.append(current.strip())
            current = ""
        else:
            current += " " + word
    terms.append(current.strip())
    return terms


def engine_crates(target="x86_64-unknown-linux-gnu"):
    """Every crate that is compiled into libmargen, from Cargo's own resolution: [{id, name, version, licence, workspace}]. Build
    scripts and their tools are not part of the library, so only normal dependencies count."""
    metadata = json.loads(run("cargo", "metadata", "--format-version", "1", "--locked", "--filter-platform", target, cwd=ROOT,
                              capture_output=True, text=True).stdout)
    packages = {p["id"]: p for p in metadata["packages"]}
    nodes = {n["id"]: n for n in metadata["resolve"]["nodes"]}
    start = next(p["id"] for p in metadata["packages"] if p["name"] == "margen")
    seen, pending = set(), [start]
    while pending:
        current = pending.pop()
        if current in seen:
            continue
        seen.add(current)
        pending.extend(dep["pkg"] for dep in nodes[current]["deps"] if any(kind["kind"] is None for kind in dep["dep_kinds"]))
    return sorted(({"id": i, "name": packages[i]["name"], "version": packages[i]["version"], "licence": packages[i]["license"],
                    "workspace": packages[i]["source"] is None} for i in seen), key=lambda c: c["name"])


def licence_expression():
    """The licence of everything in a binary package: every crate in the library and every library the package bundles. Each
    term once."""
    terms = []
    for expression in (*(crate["licence"] for crate in engine_crates()), *(entry["licence"] for entry in CONFIG["bundled_libraries"].values())):
        for term in split_and(expression):
            # A choice keeps its brackets among the other terms: "A AND B OR C" would mean "(A AND B) OR C".
            if " OR " in term and not term.startswith("("):
                term = f"({term})"
            if term not in terms:
                terms.append(term)
    return " AND ".join(terms)


def pyproject():
    return tomllib.loads((ROOT / "bindings/python/pyproject.toml").read_text())["project"]


def bundled_check(names, what):
    """Every library a package bundles must be one whose licence this release knows."""
    for name in names:
        if not libraries.listed_as(name):
            die(f"{what} bundles {name}, whose licence release.json does not list under bundled_libraries: add it, and its notice")


def bundle_system_libraries(library, destination):
    """Copies the system libraries `library` needs (all but the ones every Linux system has) into `destination`, gives each a
    name of its own (a hash of its contents is added, so that another package's copy of the same library, loaded into the same
    process, is not mistaken for it), and points `library` and the copies at each other. Returns the names of the copies.

    This is what `auditwheel repair` does, except that auditwheel leaves out libraries its policy lists as always present, and
    glib is one of them; a machine without it would not load the wheel."""
    destination.mkdir(parents=True, exist_ok=True)
    needed = {entry["soname"]: entry["path"] for entry in libraries.system_libraries(library)}
    new_names = {}
    for soname, path in sorted(needed.items()):
        stem, dot_so, rest = Path(path).name.partition(".so")
        new_names[soname] = f"{stem}-{sha256_file(path)[:8]}{dot_so}{rest}"
        shutil.copy2(path, destination / new_names[soname])
        os.chmod(destination / new_names[soname], 0o755)

    def relink(file, rpath, soname=None):
        if soname:
            run("patchelf", "--set-soname", soname, file)
        run("patchelf", "--set-rpath", rpath, file)
        present = run("patchelf", "--print-needed", file, capture_output=True, text=True).stdout.split()
        for old, new in new_names.items():
            if old in present:
                run("patchelf", "--replace-needed", old, new, file)

    relink(library, f"$ORIGIN/../{destination.name}")
    for old, new in new_names.items():
        relink(destination / new, "$ORIGIN", soname=new)
    return sorted(new_names.values())


def wheel(args):
    target = args.target
    config = target_config(target)
    version = args.version or workspace_version()
    sdk_dir = Path(args.sdk_dir).resolve()
    output = Path(args.output).resolve()
    output.mkdir(parents=True, exist_ok=True)
    project = pyproject()
    name = project["name"]
    # The project is installed as `margen-engine` and imported as `margen`; wheel file names write the project with underscores.
    module = CONFIG["packages"]["margen"]["python_module"]
    stem = name.replace("-", "_")
    expression = licence_expression()
    # PyPI refuses an expression that is not SPDX. auditwheel, which the wheel needs anyway, brings PyPI's own parser.
    from packaging.licenses import canonicalize_license_expression
    canonicalize_license_expression(expression)

    with tempfile.TemporaryDirectory() as temporary:
        work = Path(temporary)
        tree = work / "tree"
        package = tree / module
        copy_tree(ROOT / "bindings/python/src" / module, package)
        # The compiled members. One build serves CPython 3.10 and later; elsewhere the package goes through ctypes, so the wheel stays py3-none.
        run("sh", ROOT / "bindings/python/native/build.sh", package)
        shutil.copy2(sdk_dir / "lib" / config["library"], package / config["library"])
        os.chmod(package / config["library"], 0o755)
        bundled = bundle_system_libraries(package / config["library"], tree / f"{module}.libs")
        bundled_check(bundled, "the wheel")

        linux_tag = "linux_" + target.split("-")[0]
        dist_info = tree / f"{stem}-{version}.dist-info"
        licences = dist_info / "licenses"
        copy_licences(licences)
        copy_tree(sdk_dir / "share/doc/margen/system", licences / "system")
        readme = (ROOT / "bindings/python/README.md").read_text()
        metadata = [
            "Metadata-Version: 2.4",
            f"Name: {name}",
            f"Version: {version}",
            f"Summary: {project['description']}",
            f"License-Expression: {expression}",
            *(f"License-File: {p.relative_to(licences).as_posix()}" for p in sorted(licences.rglob("*")) if p.is_file()),
            f"Project-URL: Repository, {REPOSITORY}",
            f"Project-URL: Documentation, {REPOSITORY}/blob/v{version}/docs/INSTALL.md",
            f"Requires-Python: {project['requires-python']}",
            "Classifier: Programming Language :: Python :: 3",
            "Classifier: Operating System :: POSIX :: Linux",
            "Description-Content-Type: text/markdown",
            "",
            readme,
        ]
        (dist_info / "METADATA").write_text("\n".join(metadata))
        # `linux_x86_64` here; auditwheel checks what the files need of the system and gives the wheel its manylinux tag.
        (dist_info / "WHEEL").write_text(
            f"Wheel-Version: 1.0\nGenerator: margen distribution/package.py\nRoot-Is-Purelib: false\nTag: py3-none-{linux_tag}\n")

        raw = work / f"{stem}-{version}-py3-none-{linux_tag}.whl"
        write_wheel(raw, tree, dist_info.name)
        repaired = work / "repaired"
        run("auditwheel", "repair", "--plat", config["wheel_platform"], "-w", repaired, raw)
        result, = repaired.glob("*.whl")
        expected = f"{stem}-{version}-py3-none-{config['wheel_platform']}.whl"
        if result.name != expected:
            die(f"auditwheel made {result.name}, expected {expected}")
        with zipfile.ZipFile(result) as archive:
            names = archive.namelist()
        if f"{module}/{config['library']}" not in names:
            die(f"{result.name} has no {module}/{config['library']}")
        if f"{module}/_native.abi3.so" not in names:
            die(f"{result.name} has no {module}/_native.abi3.so")
        # Nothing may have been added or bundled a second time by the repair: the libraries are the ones put there above.
        extra = [n for n in names if n.startswith(f"{module}.libs/") and Path(n).name not in bundled and not n.endswith("/")]
        if extra:
            die(f"auditwheel added {extra} to {result.name}")
        shutil.copy2(result, output / result.name)
        print(f"wheel: {output / result.name} {result.stat().st_size} bytes, carrying {', '.join(bundled)}")


def write_wheel(path, tree, dist_info_name):
    """A wheel from the files of `tree` (RECORD is written last, and lists everything else)."""
    files = sorted(p for p in tree.rglob("*") if p.is_file())
    record = []
    with zipfile.ZipFile(path, "w", zipfile.ZIP_DEFLATED, compresslevel=9) as archive:
        for file in files:
            relative = file.relative_to(tree).as_posix()
            data = file.read_bytes()
            info = zipfile.ZipInfo(relative, date_time=(1980, 1, 1, 0, 0, 0))
            info.compress_type = zipfile.ZIP_DEFLATED
            info.external_attr = (0o755 if file.stat().st_mode & stat.S_IXUSR else 0o644) << 16
            archive.writestr(info, data)
            record.append(record_line(relative, data))
        record_path = f"{dist_info_name}/RECORD"
        record.append(f"{record_path},,")
        info = zipfile.ZipInfo(record_path, date_time=(1980, 1, 1, 0, 0, 0))
        info.external_attr = 0o644 << 16
        archive.writestr(info, "\n".join(record) + "\n")


# ---- npm --------------------------------------------------------------------------------------------------------------


def native_package_name(target):
    config = target_config(target)
    package = CONFIG["packages"]["margen"]
    return f"{package['npm_native_scope']}/{package['npm_native_name']}-{config['npm_os']}-{config['npm_cpu']}"


def npm_file_name(name, version):
    return f"{name.replace('@', '').replace('/', '-')}-{version}.tgz"


def pack_npm(stage, output, name, version):
    """npm's tarball format: `package/` and the files, as `npm pack` writes it, but deterministic."""
    file = output / npm_file_name(name, version)
    write_tar(stage, file, "package")
    return file


def npm_native(args):
    target = args.target
    config = target_config(target)
    version = args.version or workspace_version()
    output = Path(args.output).resolve()
    output.mkdir(parents=True, exist_ok=True)
    name = native_package_name(target)
    with tempfile.TemporaryDirectory() as temporary:
        stage = Path(temporary) / "package"
        stage.mkdir()
        project = CONFIG["packages"]["margen"]["python_module"]
        # The wheel's layout is kept: auditwheel pointed the library at margen.libs/ relative to itself.
        with zipfile.ZipFile(args.wheel) as archive:
            for member in archive.namelist():
                if member.endswith("/"):
                    continue
                if member.startswith((f"{project}/{config['library']}", f"{project}.libs/")):
                    destination = stage / member
                    destination.parent.mkdir(parents=True, exist_ok=True)
                    destination.write_bytes(archive.read(member))
                    os.chmod(destination, 0o755)
        if not (stage / project / config["library"]).is_file():
            die(f"{args.wheel} has no {project}/{config['library']}")
        bundled_check([p.name for p in (stage / f"{project}.libs").glob("*")], "the npm package")
        licences = stage / "licenses"
        with zipfile.ZipFile(args.wheel) as archive:
            for member in archive.namelist():
                if "/licenses/" in member and not member.endswith("/"):
                    destination = licences / member.split("/licenses/", 1)[1]
                    destination.parent.mkdir(parents=True, exist_ok=True)
                    destination.write_bytes(archive.read(member))
        for notice in LICENCE_FILES:
            shutil.copy2(licences / notice, stage / notice)
        metadata = {
            "name": name,
            "version": version,
            "description": f"The Margen engine's shared library for {config['npm_os']} on {config['npm_cpu']}: what the margen package loads. Install margen, not this.",
            "license": licence_expression(),
            "repository": {"type": "git", "url": f"git+{REPOSITORY}.git"},
            "os": [config["npm_os"]],
            "cpu": [config["npm_cpu"]],
        }
        if "npm_libc" in config:
            metadata["libc"] = [config["npm_libc"]]
        (stage / "package.json").write_text(json.dumps(metadata, indent=2) + "\n")
        (stage / "README.md").write_text(f"# {name}\n\nThe Margen engine's shared library for {config['npm_os']} on {config['npm_cpu']}. It is installed by the "
                                         f"[`margen`](https://www.npmjs.com/package/margen) package, which loads it: install that, not this.\n")
        file = pack_npm(stage, output, name, version)
        print(f"npm-native: {file} {file.stat().st_size} bytes")


def npm(args):
    version = args.version or workspace_version()
    output = Path(args.output).resolve()
    output.mkdir(parents=True, exist_ok=True)
    source = json.loads((ROOT / "bindings/js/package.json").read_text())
    with tempfile.TemporaryDirectory() as temporary:
        stage = Path(temporary) / "package"
        copy_tree(ROOT / "bindings/js/lib", stage / "lib")
        # The Node-API backend is kept in the sources and tested, but Node is not a supported language: the package says Bun.
        shutil.copy2(ROOT / "bindings/js/README.md", stage / "README.md")
        copy_licences(stage)
        metadata = {
            "name": source["name"],
            "version": version,
            "description": source["description"],
            "main": source["main"],
            "exports": source["exports"],
            "license": licence_expression(),
            "repository": {"type": "git", "url": f"git+{REPOSITORY}.git"},
            "engines": {"bun": ">=1.1"},
            "optionalDependencies": {native_package_name(t): version for t in CONFIG["targets"]},
        }
        (stage / "package.json").write_text(json.dumps(metadata, indent=2) + "\n")
        file = pack_npm(stage, output, source["name"], version)
        print(f"npm: {file} {file.stat().st_size} bytes")


# ---- the Rust crates --------------------------------------------------------------------------------------------------


def replace_once(text, old, new, what):
    """`text` with `old` replaced by `new`, which must be there exactly once: a change to the workspace file that moves it
    must break the release build here, not publish a crate that no longer matches."""
    if text.count(old) != 1:
        die(f"cannot stage {what}: {old[:70]!r} occurs {text.count(old)} times (expected once): update package.py to the new source")
    return text.replace(old, new)


# What margen-abi's Rust takes from margen_platform::thread, written with std.
STD_PANICS = """use std::panic::resume_unwind as resume_panic;

type PanicPayload = alloc::boxed::Box<dyn core::any::Any + Send>;

fn catch_panic<T>(body: impl FnOnce() -> T) -> Result<T, PanicPayload> {
    std::panic::catch_unwind(core::panic::AssertUnwindSafe(body))
}
"""


def stage_abi(destination, version, ffi, release_txt):
    source = ROOT / "crates/internal/margen-abi"
    copy_tree(source / "src", destination / "src")
    lib = destination / "src/lib.rs"
    text = lib.read_text()
    text = replace_once(text, "// The runtime is C++ on top of WTF; make sure WTF's static library is part of every link.\nextern crate margen_wtf;\n",
                        "// The published crate calls the engine through libmargen, which build.rs finds. std is used for catching panics.\nextern crate std;\n", "margen-abi lib.rs")
    # The engine thread is inside libmargen: the published crate has no link to it, and uses std where the workspace's
    # crate asks its platform host to catch a panic.
    text = replace_once(text, "mod engine_link;\n", "", "margen-abi lib.rs engine link")
    text = replace_once(text, "use margen_platform::thread::{catch_panic, resume_panic, PanicPayload};\n", STD_PANICS, "margen-abi lib.rs panics")
    text = replace_once(text, "starts the engine thread (`margen_wtf::engine`),", "starts the engine thread,", "margen-abi lib.rs docs")
    lib.write_text(text)
    (destination / "src/engine_link.rs").unlink()
    callback = destination / "src/callback.rs"
    text = callback.read_text()
    text = replace_once(text, "match margen_platform::thread::catch_panic(f) {", "match std::panic::catch_unwind(core::panic::AssertUnwindSafe(f)) {", "margen-abi callback.rs")
    text = replace_once(text, "The panic is caught through the platform host ([`margen_platform::thread::catch_panic`]). On a host that does\n/// not catch panics it goes on to the `extern \"C\"` trampoline that called this, and Rust aborts there.",
                        "The panic is caught with `std::panic::catch_unwind`.", "margen-abi callback.rs docs")
    callback.write_text(text)
    sys = destination / "src/sys.rs"
    text = replace_once(sys.read_text(), 'include!(concat!(env!("OUT_DIR"), "/ffi.rs"));', 'include!("ffi.rs");', "margen-abi sys.rs")
    sys.write_text(text)
    shutil.copy2(ffi, destination / "src/ffi.rs")
    shutil.copy2(HERE / "rust/build.rs", destination / "build.rs")
    build = destination / "build.rs"
    build.write_text(build.read_text().replace("@REPOSITORY@", REPOSITORY).replace("@DOWNLOAD_BASE@", CONFIG["download_base"]))
    (destination / "release.txt").write_text(release_txt)
    (destination / "Cargo.toml").write_text(f"""[package]
name = "margen-abi"
version = "{version}"
edition = "2021"
description = "The C ABI conventions of Margen's web API in Rust (strings, handles, errors, callbacks, the document thread), and the build script that fetches libmargen"
license = "{crate_licence('crates/internal/margen-abi')}"
repository = "{REPOSITORY}"
readme = "README.md"
links = "margen"
build = "build.rs"
include = ["build.rs", "release.txt", "src/**", "README.md", "licenses/**", "LICENSE*", "COPYING*", "NOTICE.md", "THIRD_PARTY_NOTICES.md"]
categories = ["api-bindings"]
keywords = ["margen", "dom", "css", "html", "webkit"]
""")
    shutil.copy2(HERE / "rust/README.abi.md", destination / "README.md")
    copy_licences(destination, texts=False)
    copy_licence_texts(destination / "licenses")


# The parts of the loader crate a program uses: its hooks, controls and recordings. The engine's side is in libmargen.
LOADER_MODULES = ["address", "cache", "controls", "hook", "loader", "log", "record", "request", "rules", "url"]
# The crate's name in the examples of its documentation.
LOADER_EXAMPLE = re.compile(r"^(\s*//[/!] )use loader::", re.MULTILINE)


def stage_loader(source):
    """The loader crate's Rust as the module `loader` of the published crate, with std for the platform layer."""
    folder = ROOT / "crates/loader/src"
    (source / "loader").mkdir()
    for name in LOADER_MODULES:
        text = (folder / f"{name}.rs").read_text().replace("crate::", "crate::loader::").replace("margen_platform::", "crate::platform::")
        (source / "loader" / f"{name}.rs").write_text(LOADER_EXAMPLE.sub(r"\1use margen::loader::", text))
    text = (folder / "lib.rs").read_text()
    text = replace_once(text, "#![no_std]\n#![deny(unsafe_op_in_unsafe_fn)]\n\nextern crate alloc;\n", "", "loader lib.rs")
    start = text.index("// The engine side's C++ (shim/)")
    text = text[:start] + text[text.index("pub mod address;", start):]
    for line in ("#[doc(hidden)]\npub mod ffi;\n", "mod session;\n", "pub use session::{Asked, Reentered, Session};\n"):
        text = replace_once(text, line, "", "loader lib.rs")
    (source / "loader/mod.rs").write_text(LOADER_EXAMPLE.sub(r"\1use margen::loader::", text))
    for name in ("loading", "platform"):
        shutil.copy2(HERE / f"rust/{name}.rs", source / f"{name}.rs")


# An import that margen-build writes at the top of a crate's generated declarations, for each crate below it.
ENGINE_IMPORT = re.compile(r"^#\[allow\(unused_imports\)\]\nuse (?!margen_abi::)\w+::sys::\*;\n", re.MULTILINE)


OPAQUE_NODE = """
/// A node of the document. Only libmargen looks inside.
#[repr(C)]
pub struct margen_dom_node {
    _private: [u8; 0],
}
"""


def stage_margen(destination, version, ffi):
    source = ROOT / "crates/margen"
    (destination / "src/web").mkdir(parents=True)
    # The generated web API: the same files the engine's crates compile (the C side of them is in libmargen).
    for group, name in [("domtree", "runtime"), ("domtree", "dom"), ("markdom", "html"), ("svgdom", "svg"), ("cssstyle", "cssom"), ("boxlayout", "cssom_view"), ("animtimeline", "web_animations")]:
        shutil.copy2(ROOT / f"crates/{group}/webapi/rust/{name}.rs", destination / "src/web" / f"{name}.rs")
    text = (source / "src/lib.rs").read_text()
    text = replace_once(text, "This crate is also `libmargen`, the shared library that C, C++, Python and Bun\n//! load: the same functions, as plain C (`include/margen/margen.h`).",
                        "It links `libmargen`, the shared library that C, C++, Python and\n//! Bun load too; the build script of `margen-abi` downloads it.", "margen lib.rs docs")
    text = replace_once(text, "mod layout;\nmod loading;\n\npub use animtimeline::web::web_animations;\npub use boxlayout::web::cssom_view;\npub use cssstyle::web::{cssom, dom, html, runtime, svg};",
                        'extern crate std;\n\nmod loading;\nmod platform;\n\n#[path = "web"]\nmod web {\n    pub mod cssom;\n    pub mod cssom_view;\n    pub mod dom;\n    pub mod html;\n    pub mod runtime;\n    pub mod svg;\n    pub mod web_animations;\n}\npub use web::{cssom, cssom_view, dom, html, runtime, svg, web_animations};', "margen lib.rs web")
    # The loader's Rust is a module here, and asks libmargen through its C interface.
    text = replace_once(text, "pub use loader;\n", "pub mod loader;\n", "margen lib.rs loader")
    text = replace_once(text, "OwnedHook(loader::ffi::hook_handle(load.hook().clone()))", "loading::OwnedHook::new(load.hook().clone())", "margen lib.rs hook")
    text = replace_once(text, "hook.0.cast()", "hook.0", "margen lib.rs hook pointer")
    start = text.index("/// A hook handle for one call of `margen_window_new`.")
    text = text[:start] + text[text.index("// SAFETY: every function of margen/window.h", start):]
    text = replace_once(text, 'include!(concat!(env!("OUT_DIR"), "/ffi.rs"));', 'include!("window_sys.rs");', "margen lib.rs sys")
    start = text.index("/// Starts the engine thread, if it is not running yet")
    end = text.index("/// An engine a [`Window`] runs")
    text = text[:start] + '''/// Starts the engine thread, if it is not running yet, and sets the engine up on it: the name tables, the DOM, the HTML
/// and XML parsers, the style engine, fonts and the layout engine. Any thread may call it, and any number of times. Returns
/// false only if the engine cannot run, because a thread of the program's own took the document thread. [`Window::new`]
/// calls it for you.
pub fn init() -> bool {
    // SAFETY: a plain call into libmargen, safe from any thread.
    unsafe { native::margen_init() }
}

mod native {
    extern "C" {
        /// `margen_init` of margen/margen.h.
        pub fn margen_init() -> bool;
    }
}

''' + text[end:]
    text = replace_once(text, "\n// The Window's C++ calls the SVG classes through the style engine, and the image decoders; naming the crates keeps their\n// libraries in the link.\nextern crate imgcodec;\nextern crate svgdom;\n", "\n", "margen lib.rs engine crates")
    (destination / "src/lib.rs").write_text(text)
    stage_loader(destination / "src")
    # The generated declarations import those of the engine crates below this one, which are not published. All they use of them
    # is the document's node, behind a pointer, so the published crate declares that type itself. If they come to use more, the
    # crate no longer compiles, and scripts/gha-build/distribution.sh says so.
    sys_text, imports = ENGINE_IMPORT.subn("", ffi.read_text())
    if not imports:
        die("cannot stage margen window_sys.rs: no import of an engine crate's declarations in it: update package.py to the new source")
    (destination / "src/window_sys.rs").write_text(sys_text + OPAQUE_NODE)
    (destination / "Cargo.toml").write_text(f"""[package]
name = "margen"
version = "{version}"
edition = "2021"
description = "The Window and the web API (DOM, HTML elements, CSS object model) of Margen's engine for Rust, on a prebuilt library: nothing to compile"
license = "{crate_licence('crates/margen')}"
repository = "{REPOSITORY}"
readme = "README.md"
include = ["src/**", "tests/**", "README.md", "licenses/**", "LICENSE*", "COPYING*", "NOTICE.md", "THIRD_PARTY_NOTICES.md"]
categories = ["api-bindings", "web-programming"]
keywords = ["margen", "dom", "css", "html", "webkit"]

[dependencies]
margen-abi = {{ version = "={version}", path = "../margen-abi" }}

[dev-dependencies]
serde_json = "1"
""")
    shutil.copy2(HERE / "rust/README.margen.md", destination / "README.md")
    copy_licences(destination, texts=False)
    copy_licence_texts(destination / "licenses")
    # The tests of the crate in the workspace run on the published one too: they use only its public API and the shared suite.
    (destination / "tests/data").mkdir(parents=True)
    shutil.copy2(ROOT / "bindings/conformance/cases.json", destination / "tests/data/cases.json")
    conformance = (source / "tests/conformance.rs").read_text()
    conformance = replace_once(conformance, 'manifest.join("../../bindings/conformance/cases.json")', 'manifest.join("tests/data/cases.json")', "margen tests/conformance.rs")
    (destination / "tests/conformance.rs").write_text(conformance)
    shutil.copy2(source / "tests/window.rs", destination / "tests/window.rs")
    shutil.copy2(ROOT / "bindings/conformance/geometry.json", destination / "tests/data/geometry.json")
    geometry = replace_once((source / "tests/geometry.rs").read_text(), "/../../bindings/conformance/geometry.json", "/tests/data/geometry.json", "margen tests/geometry.rs")
    (destination / "tests/geometry.rs").write_text(geometry)
    shutil.copy2(source / "tests/animations.rs", destination / "tests/animations.rs")
    shutil.copy2(ROOT / "bindings/conformance/animations.json", destination / "tests/data/animations.json")
    animations = replace_once((source / "tests/web_animations.rs").read_text(), "/../../bindings/conformance/animations.json", "/tests/data/animations.json", "margen tests/web_animations.rs")
    (destination / "tests/web_animations.rs").write_text(animations)
    copy_tree(ROOT / "bindings/conformance/loading", destination / "tests/data/loading")
    loading = replace_once((source / "tests/loading.rs").read_text(), '"../../bindings/conformance/loading"', '"tests/data/loading"', "margen tests/loading.rs")
    (destination / "tests/loading.rs").write_text(loading)


def rust(args):
    version = args.version or workspace_version()
    archives = Path(args.archives).resolve()
    output = Path(args.output).resolve()
    shutil.rmtree(output, ignore_errors=True)
    output.mkdir(parents=True)
    rows = [f"# written by distribution/package.py rust: the release this crate was published with, and the SHA-256 of each SDK archive",
            f"tag {args.tag}", f"commit {args.commit}"]
    for target in CONFIG["targets"]:
        archive = archives / f"margen-{version}-{target}.tar.gz"
        if not archive.is_file():
            die(f"{archive} is missing: the crate embeds the digest of every target's SDK")
        rows.append(f"{target} {sha256_file(archive)}")
    release_txt = "\n".join(rows) + "\n"
    if not re.fullmatch(r"[0-9a-f]{40}", args.commit):
        die("--commit must be the 40-digit commit the tag points at")
    (output / "Cargo.toml").write_text('[workspace]\nresolver = "2"\nmembers = ["margen-abi", "margen"]\n')
    stage_abi(output / "margen-abi", version, Path(args.ffi_abi), release_txt)
    stage_margen(output / "margen", version, Path(args.ffi_window))
    # Packaging checks that the manifests are valid, and the size. The crates are checked by building them against a real
    # download in the smoke test (docs/DISTRIBUTION.md), which `cargo package` would have to repeat without the release.
    run("cargo", "package", "--workspace", "--no-verify", "--allow-dirty", cwd=output)
    for crate in sorted((output / "target/package").glob("*.crate")):
        size = crate.stat().st_size
        if size >= CONFIG["crates_io_size_limit"]:
            die(f"{crate.name} is {size} bytes: crates.io accepts less than {CONFIG['crates_io_size_limit']}")
        print(f"rust: {crate} {size} bytes")


def sums(args):
    # Only the files of the folder itself are published. The unpacked SDK beside them is what the archive was made from.
    folder = Path(args.folder).resolve()
    lines = [f"{sha256_file(p)}  {p.relative_to(folder).as_posix()}" for p in sorted(folder.iterdir()) if p.is_file() and p.name != "SHA256SUMS"]
    (folder / "SHA256SUMS").write_text("\n".join(lines) + "\n")
    print(f"sums: {len(lines)} files")


def release_files(version):
    """The names of the files a release publishes: the SDK, wheel and npm package of each target, and what all targets share."""
    package = CONFIG["packages"]["margen"]
    wheel_name = package["python"].replace("-", "_")
    files = [npm_file_name(package["npm"], version), f"margen-abi-{version}.crate", f"{package['crate']}-{version}.crate"]
    for target, config in CONFIG["targets"].items():
        files += [f"margen-{version}-{target}.tar.gz", f"margen-{version}-{target}.tar.gz.sha256",
                  f"{wheel_name}-{version}-py3-none-{config['wheel_platform']}.whl", npm_file_name(native_package_name(target), version)]
    return sorted(files)


def contents(args):
    """Checks what is in the packages that carry or need the libraries: every one is listed in release.json and in the
    package's own list, with the notices that the list names. Prints the list of each package."""
    version = args.version or workspace_version()
    folder = Path(args.folder).resolve()
    for name in release_files(version):
        if not name.endswith((".whl", ".tar.gz")) and "-margen-" not in name:
            continue    # no library in it: the JavaScript, the crates and the checksum
        files = archive_files(folder / name)
        lists = [path for path in files if path.endswith("/system/libraries.json")]
        if len(lists) != 1:
            die(f"{name} has {len(lists)} lists of its libraries (system/libraries.json), expected one")
        system = lists[0].removesuffix("libraries.json")
        listing = json.loads(files[lists[0]]())
        carried = sorted(Path(path).name for path in files if "/margen.libs/" in f"/{path}")
        bundled_check(carried, name)
        # The SDK leaves the libraries to the system. The other two carry every one that is on the list, and no other.
        stems = {libraries.file_stem(file) for file in carried}
        listed = {libraries.file_stem(entry["soname"]) for entry in listing}
        if not name.endswith(".tar.gz") and stems != listed:
            die(f"{name} carries {', '.join(sorted(stems))}, and lists {', '.join(sorted(listed))}")
        for entry in listing:
            if entry["licence"] != CONFIG["bundled_libraries"][entry["library"]]["licence"]:
                die(f"{name} gives {entry['library']} the licence {entry['licence']}, and release.json another")
            for notice in entry["notices"]:
                text = files[system + notice]().decode(errors="replace") if system + notice in files else ""
                if not text.strip():
                    die(f"{name} has no notice {notice} for {entry['soname']}")
                for common in libraries.COMMON_LICENCE.findall(text):
                    if f"{system}common-licenses/{common}" not in files:
                        die(f"{name} lacks the licence text {common}, which {notice} points to")
        print(f"{name}: {len(carried)} libraries inside, {len(listing)} needed, each listed with its licence and notice")
        for entry in listing:
            print(f"    {entry['soname']:<24}{entry['version']:<34}{entry['licence']}")


def archive_files(path):
    """The files in an archive as {name: function that reads it}."""
    if path.suffix == ".whl":
        archive = zipfile.ZipFile(path)
        return {name: functools.partial(archive.read, name) for name in archive.namelist() if not name.endswith("/")}
    archive = tarfile.open(path)
    return {member.name: (lambda member=member: archive.extractfile(member).read()) for member in archive.getmembers() if member.isfile()}


def verify(args):
    folder = Path(args.folder).resolve()
    if not (folder / "SHA256SUMS").is_file():
        die(f"{folder} has no SHA256SUMS")
    sums = {name: digest for digest, name in (line.split("  ", 1) for line in (folder / "SHA256SUMS").read_text().splitlines())}
    files = release_files(args.version or workspace_version())
    missing = [name for name in files if name not in sums or not (folder / name).is_file()]
    if missing:
        die(f"{folder} lacks {', '.join(missing)}")
    unpublished = [name for name in sums if name not in files]
    if unpublished:
        die(f"SHA256SUMS lists files that no release publishes: {', '.join(unpublished)}")
    wrong = [name for name in sums if not (folder / name).is_file() or sha256_file(folder / name) != sums[name]]
    if wrong:
        die(f"not the files SHA256SUMS lists: {', '.join(wrong)}")
    print(f"verify: the {len(files)} files of a release are there, and {len(sums)} files match SHA256SUMS")


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    commands = parser.add_subparsers(dest="command", required=True)

    def command(name, function, **arguments):
        sub = commands.add_parser(name)
        sub.set_defaults(function=function)
        for flag, options in arguments.items():
            sub.add_argument("--" + flag.replace("_", "-"), **options)

    required = {"required": True}
    command("plan", plan, tag=required)
    command("sdk", sdk, target=required, library=required, output=required, version={})
    command("wheel", wheel, target=required, sdk_dir=required, output=required, version={})
    command("npm-native", npm_native, target=required, wheel=required, output=required, version={})
    command("npm", npm, output=required, version={})
    command("rust", rust, tag=required, commit=required, archives=required, ffi_abi=required, ffi_window=required, output=required, version={})
    command("sums", sums, folder=required)
    command("contents", contents, folder=required, version={})
    command("verify", verify, folder=required, version={})
    args = parser.parse_args()
    args.function(args)


if __name__ == "__main__":
    main()
