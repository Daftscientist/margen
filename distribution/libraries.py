#!/usr/bin/env python3
# SPDX-License-Identifier: MIT OR Apache-2.0
# Copyright (c) 2026 Margen contributors
"""The libraries of the operating system that libmargen needs, and the check that release.json names every one of them.

    libraries.py check --library FILE   the libraries FILE needs, directly or through each other, are exactly the ones that
                                        release.json lists under `bundled_libraries`, each with its notice. FILE is the built
                                        libmargen, so this is the exact answer
    libraries.py declared               the same question without building the engine, in minutes: the build scripts of the
                                        crates name the libraries to link, and they are run here with a stand-in for the C++
                                        compiler that compiles nothing

A release packs copies of these libraries (the wheel and the npm package) or asks the user to install them (the SDK and the
Rust crates), so each needs its licence and its notice. `check` runs wherever libmargen is built; `declared` runs in the
Distribution workflow, on every push. The second can only see what the build scripts ask for: a library that a crate asks for and
no code uses is left out by the linker, and release.json lists it under `unused_libraries`.
"""
import argparse
import json
import os
import re
import shutil
import subprocess
import sys
import tempfile
from pathlib import Path

# MARGEN_ROOT: the checkout, for a copy of these tools that lies elsewhere (scripts/gha-build/distribution.sh makes one).
ROOT = Path(os.environ.get("MARGEN_ROOT", Path(__file__).resolve().parent.parent))
CONFIG = json.loads((Path(__file__).resolve().parent / "release.json").read_text())
LIBRARIES = CONFIG["bundled_libraries"]

# Libraries every Linux system has, that a wheel's tag (manylinux) allows it to rely on: no copyright notice is shipped for them.
BASE_LIBRARIES = re.compile(r"^(linux-vdso|ld-linux|libc|libm|libdl|librt|libpthread|libutil|libgcc_s|libstdc\+\+)(?![A-Za-z0-9_])")
# Where the release's toolchain image (docker/release.Dockerfile) keeps the licence files that Ubuntu leaves out of its packages.
UPSTREAM_NOTICES = Path(os.environ.get("MARGEN_UPSTREAM_NOTICES", "/opt/notices"))
# The licence texts that Debian's copyright files point to instead of repeating them.
COMMON_LICENCES = Path("/usr/share/common-licenses")
COMMON_LICENCE = re.compile(r"/usr/share/common-licenses/([A-Za-z0-9][A-Za-z0-9.+-]*[A-Za-z0-9+])")


class LibraryError(Exception):
    """The libraries are not the ones release.json lists. The message says which, and what to do."""


def run(*args, **kwargs):
    kwargs.setdefault("check", True)
    return subprocess.run([str(a) for a in args], capture_output=True, text=True, **kwargs)


def packages_to_install():
    """The Ubuntu packages that a machine needs to run libmargen from the SDK. The package manager adds what those need."""
    return sorted(package for entry in LIBRARIES.values() if "libmargen" in entry["needed_by"] for package in entry["packages"])


# ---- what a file needs ------------------------------------------------------------------------------------------------


def file_stem(name):
    """The name release.json lists for a library's file: `libz` for `libz.so.1.3`, and for the copy a package carries,
    `libz-1a2b3c4d.so.1.3`."""
    return re.sub(r"-[0-9a-f]{8}$", "", name.partition(".so")[0])


def listed_as(name):
    """The entry of release.json that lists the library file `name`, or None."""
    return next((key for key, entry in LIBRARIES.items() if file_stem(name) in entry["files"]), None)


def debian_owner(*paths):
    """What dpkg knows of the package that installed one of `paths`: its name and version, and those of its source package."""
    if not shutil.which("dpkg-query"):
        return {}
    for path in paths:
        found = run("dpkg-query", "-S", path, check=False)
        if found.returncode == 0:
            package = found.stdout.split(":")[0].strip()
            fields = run("dpkg-query", "-W", "-f=${Version}\n${source:Package}\n${source:Version}", package).stdout.split("\n")
            return dict(zip(("package", "version", "source_package", "source_version"), (package, *fields)))
    return {}


def system_libraries(library):
    """The shared libraries `library` needs at run time, as `ldd` resolves them, without the ones every system has."""
    found = []
    for line in run("ldd", library).stdout.splitlines():
        match = re.match(r"\s*(\S+)\s+=>\s+(not found|\S+)", line)
        if not match:
            continue
        soname, path = match.groups()
        if BASE_LIBRARIES.match(soname) or soname.startswith("libmargen"):
            continue
        if path == "not found":
            raise LibraryError(f"{Path(library).name} needs {soname}, which is not installed here")
        real = os.path.realpath(path)
        found.append({"soname": soname, "path": real, **debian_owner(real, path)})
    return sorted(found, key=lambda entry: entry["soname"])


def directly_needed(library):
    """The sonames that `library` itself asks for, without what those need in turn."""
    return re.findall(r"\(NEEDED\).*\[(.+)\]", run("readelf", "-d", "-W", library).stdout)


# ---- the check --------------------------------------------------------------------------------------------------------


def notice_files(entry):
    """The notices of one library of `system_libraries`, as {name in the package: file}: the copyright file of its Debian
    package, and the licence files of the library's own project that release.json asks for."""
    package = entry.get("package")
    if not package:
        raise LibraryError(f"{entry['soname']}: no installed package owns {entry['path']}, so its licence cannot be told")
    notices = {f"{package}.copyright": Path("/usr/share/doc") / package / "copyright"}
    for name in LIBRARIES[listed_as(entry["path"].rsplit("/", 1)[-1])].get("upstream_notices", []):
        notices[f"{package}.{name}"] = UPSTREAM_NOTICES / package / name
    return notices


def differences(found, unused=()):
    """What is wrong between the libraries `found` and the ones release.json lists, as sentences."""
    problems, seen = [], set()
    for entry in found:
        file = entry["path"].rsplit("/", 1)[-1]
        key = listed_as(file)
        if key is None:
            problems.append(f"{file_stem(file)} ({entry['soname']}, package {entry.get('package', 'unknown')}) is linked, and release.json does "
                            "not list it under bundled_libraries: add it with its licence, from the licence file of this version")
            continue
        seen.add(file_stem(file))
        if "package" in entry and entry["package"] not in LIBRARIES[key]["packages"]:
            problems.append(f"{file_stem(file)} comes from the package {entry['package']}, and release.json lists {LIBRARIES[key]['packages']} for {key}")
    for key, entry in LIBRARIES.items():
        gone = sorted(set(entry["files"]) - seen)
        if gone:
            problems.append(f"release.json lists {', '.join(gone)} under {key}, and it is not linked: remove it")
    return problems


def report(found):
    lines = [f"{'library':<24}{'package':<20}{'version':<34}licence"]
    for entry in found:
        lines.append(f"{entry['soname']:<24}{entry.get('package', '?'):<20}{entry.get('version', '?'):<34}{LIBRARIES[listed_as(Path(entry['path']).name)]['licence']}")
    return "\n".join(lines)


def check(library):
    """Raises LibraryError unless `library`, a built libmargen, needs exactly the libraries release.json lists."""
    found = system_libraries(library)
    problems = differences(found)
    direct = {listed_as(name) for name in directly_needed(library)} - {None}
    said = {key for key, entry in LIBRARIES.items() if "libmargen" in entry["needed_by"]}
    for key in sorted(direct ^ said):
        problems.append(f"libmargen {'calls' if key in direct else 'does not call'} {key} itself: correct its needed_by in release.json")
    if problems:
        raise LibraryError("\n".join(problems))
    return found


# ---- without a build --------------------------------------------------------------------------------------------------

# The stand-in for the C and C++ compiler. Asked to compile, it writes an object file with nothing in it. Asked anything else
# (which compiler it is, what a header expands to), it passes the question on to the real one.
STAND_IN = """#!/bin/sh
compile= output= next=
for argument; do
  if [ "$next" ]; then output=$argument next=; continue; fi
  case $argument in -c) compile=1 ;; -o) next=1 ;; -o*) output=${argument#-o} ;; esac
done
if [ "$compile" ] && [ "$output" ]; then exec cp '@EMPTY@' "$output"; fi
exec @REAL@ "$@"
"""


def build_script_libraries(crates, target_dir, declarations=None):
    """What the build scripts of `crates` (package ids) tell Cargo to link: ({library: crates that name it}, search folders).
    The libraries that a crate compiles itself are not among them, since the crate's own licence covers those.
    With a folder `declarations`, the Rust declarations that the scripts wrote are copied there, as <crate>.rs."""
    with tempfile.TemporaryDirectory() as temporary:
        work = Path(temporary)
        run("cc", "-c", "-x", "c", "/dev/null", "-o", work / "empty.o")
        environment = dict(os.environ, CARGO_TARGET_DIR=str(target_dir))
        for variable, usual in (("CC", "clang-20"), ("CXX", "clang++-20")):
            stand_in = work / variable.lower()
            stand_in.write_text(STAND_IN.replace("@EMPTY@", str(work / "empty.o")).replace("@REAL@", os.environ.get(variable, usual)))
            stand_in.chmod(0o755)
            environment[variable] = str(stand_in)
        result = subprocess.run(["cargo", "check", "--release", "--locked", "-p", "margen", "--message-format", "json-render-diagnostics"],
                                cwd=ROOT, env=environment, stdout=subprocess.PIPE, text=True)
    if result.returncode != 0:
        raise LibraryError("the build scripts did not run (cargo's messages are above)")
    named, folders, compiled = {}, set(), set()
    scripts = [message for message in map(json.loads, result.stdout.splitlines())
               if message["reason"] == "build-script-executed" and message["package_id"] in crates]
    if not scripts:
        raise LibraryError("no crate of libmargen ran a build script: this check no longer sees what they link")
    if declarations:
        declarations.mkdir(parents=True, exist_ok=True)
        for script in scripts:
            written = Path(script["out_dir"]) / "ffi.rs"
            if written.is_file():
                shutil.copy2(written, declarations / f"{crates[script['package_id']]}.rs")
    for script in scripts:
        paths = [Path(path.partition("=")[2] or path) for path in script["linked_paths"]]
        folders.update(paths)
        for path in paths:
            if path.is_relative_to(target_dir):
                compiled.update(archive.name[3:-2] for archive in path.glob("lib*.a"))
    for script in scripts:
        for library in script["linked_libs"]:
            kind, separator, name = library.rpartition("=")
            if name in compiled:
                continue
            if separator and kind.split(":")[0] == "static":
                raise LibraryError(f"{crates[script['package_id']]} links the static library {name} of the system into libmargen: its licence and notice need "
                                   "a place in the packages that release.json does not have yet")
            named.setdefault(name, set()).add(crates[script["package_id"]])
    return named, sorted(path for path in folders if path.is_dir() and not path.is_relative_to(target_dir))


def check_declared(crates, target_dir, declarations=None):
    """Raises LibraryError unless the libraries that the crates of libmargen ask the linker for, with everything those need,
    are the ones release.json lists."""
    named, folders = build_script_libraries(crates, target_dir, declarations)
    unused = set(CONFIG["unused_libraries"])
    if unused - set(named):
        raise LibraryError(f"release.json lists {', '.join(sorted(unused - set(named)))} under unused_libraries, and no crate asks for it: remove it")
    with tempfile.TemporaryDirectory() as temporary:
        probe = Path(temporary) / "probe.so"
        run("cc", "-shared", "-o", probe, "-Wl,--no-as-needed", *(f"-L{folder}" for folder in folders), *(f"-l{name}" for name in sorted(set(named) - unused)))
        found = system_libraries(probe)
        direct = {listed_as(name): name for name in directly_needed(probe)}
    problems = differences(found)
    if problems:
        asked = "; ".join(f"{name}: {', '.join(sorted(by))}" for name, by in sorted(named.items()))
        raise LibraryError("\n".join(problems) + f"\nThe libraries that crates ask for, and the crates: {asked}")
    missing = {key for key, entry in LIBRARIES.items() if "libmargen" in entry["needed_by"]} - set(direct)
    if missing:
        raise LibraryError(f"release.json says that libmargen calls {', '.join(sorted(missing))}, and no crate asks for it")
    return found


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    commands = parser.add_subparsers(dest="command", required=True)
    commands.add_parser("check").add_argument("--library", required=True)
    commands.add_parser("declared").add_argument("--declarations", type=Path, help="copy the crates' generated Rust declarations to this folder")
    args = parser.parse_args()
    try:
        if args.command == "check":
            found = check(args.library)
        else:
            import package
            # A folder of its own in Cargo's target folder: what is compiled here is empty, and no real build may pick it up.
            target_dir = Path(os.environ.get("CARGO_TARGET_DIR", ROOT / "target")).resolve() / "declared-libraries"
            found = check_declared({crate["id"]: crate["name"] for crate in package.engine_crates()}, target_dir, args.declarations)
    except LibraryError as error:
        sys.exit(f"libraries.py: {error}")
    print(report(found))
    print(f"libraries: the {len(found)} libraries are the ones release.json lists")


if __name__ == "__main__":
    main()
