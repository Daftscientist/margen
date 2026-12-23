#!/usr/bin/env python3
"""Checks the shared conformance suite and what each language reported of it.

    check.py --validate                    the case file is well formed (what the languages' runners rely on)
    check.py --adapters                    every language's runner mentions every operation the cases use
    check.py LANGUAGE REPORT               REPORT, written by LANGUAGE's runner, covers every case
    check.py --all DIRECTORY               DIRECTORY/<language>.txt covers every case, for every language
    check.py --engine DIRECTORY            the same for every language that runs the suite against the real engine, and
                                           DIRECTORY/<language>-web.txt covers every case of the web suite
    check.py --web LANGUAGE REPORT         REPORT covers every case of the web suite (web-cases.json)
    check.py --self-test

`languages` in the case file are the languages that run the suite against the C test double; `engineLanguages` are
the ones that run it against libmargen, the real engine (the supported languages). A runner writes one line per case: `ok ID`, `na ID reason`, or `not ok ID message`. The check fails when a case has no
line, a line names an unknown case, a case failed, or a language says `na` for a case that does not list it under
`notApplicable` (a language may skip only what the case file says it cannot do, and says why there).

Needs Python 3.9 or newer, no packages.
"""

import json
import re
import sys
import tempfile
from pathlib import Path

import web_cases

HERE = Path(__file__).resolve().parent
BINDINGS = HERE.parent

# Where each language's runner lives, relative to bindings/. --adapters looks for every operation name in these files.
RUNNERS = {
    "python": ["python/tests/test_conformance.py"],
    "node": ["js/test/conformance.mjs"],
    "bun": ["js/test/conformance.mjs"],
    "go": ["go/margen/conformance_test.go"],
    "csharp": ["csharp/tests/Margen.Tests/ConformanceTests.cs"],
    "swift": ["swift/Tests/MargenTests/ConformanceTests.swift"],
    "rust": ["../crates/margen/tests/conformance.rs"],
    "c": ["c/test/conformance.c"],
    "cpp": ["cpp/test/conformance.cpp"],
}


def all_languages(spec):
    """Every language of the suite, against the test double or the engine, each once."""
    return list(dict.fromkeys(spec.get("languages", []) + spec.get("engineLanguages", [])))

LISTENER_ACTIONS = {"log", "keep", "throw", "appendChild"}
LOG_KINDS = {"type", "currentTargetIs", "eventClass", "text"}
DICTIONARIES = {"EventInit", "AddEventListenerOptions"}
TYPES = {"Node", "Element", "Document", "EventTarget", "Event", "EventListener", "DOMTokenList"}
STEP_KEYS = {"op", "on", "args", "as", "is", "throws", "var"}
ERROR_KEYS = {"kind", "name", "code", "message"}
ERROR_KINDS = {"DomException", "TypeError"}
# Operations whose argument is the name of a variable, not its value.
NAMES_A_VARIABLE = {"release", "dropOnOtherThread"}


def load_web_cases():
    return json.loads((HERE / "web-cases.json").read_text(encoding="utf-8"))


def load_cases(path=None):
    return json.loads((path or HERE / "cases.json").read_text(encoding="utf-8"))


def validate(spec):
    """Returns a list of problems with the case file; empty when it is well formed."""
    problems = []
    languages = all_languages(spec)
    ops = set(spec.get("ops", []))
    if spec.get("format") != 1:
        problems.append("format must be 1")
    seen = set()
    for case in spec.get("cases", []):
        cid = case.get("id", "?")
        where = f"case {cid}"
        if not re.fullmatch(r"[a-z]+\.[a-z0-9-]+", cid):
            problems.append(f"{where}: the id must be area.lower-case-words")
        if cid in seen:
            problems.append(f"{where}: duplicate id")
        seen.add(cid)
        if not case.get("summary"):
            problems.append(f"{where}: no summary")
        if cid.split(".")[0] != case.get("area"):
            problems.append(f"{where}: the id must start with the area ({case.get('area')})")
        for language, reason in case.get("notApplicable", {}).items():
            if language not in languages:
                problems.append(f"{where}: notApplicable names an unknown language {language}")
            if len(reason) < 20:
                problems.append(f"{where}: the reason a case does not apply to {language} must be a sentence")
        defined = set()
        for index, step in enumerate(case.get("steps", [])):
            here = f"{where} step {index + 1}"
            problems += validate_step(step, here, ops, defined)
        if not case.get("steps"):
            problems.append(f"{where}: no steps")
    used = {step["op"] for case in spec.get("cases", []) for step in case.get("steps", []) if "op" in step}
    for op in sorted(ops - used):
        problems.append(f"operation {op} is declared and no case uses it")
    return problems


def validate_step(step, here, ops, defined):
    problems = []
    if not set(step) <= STEP_KEYS:
        problems.append(f"{here}: unknown keys {sorted(set(step) - STEP_KEYS)}")
    op = step.get("op")
    if op not in ops:
        problems.append(f"{here}: unknown operation {op}")
        return problems
    for ref in ([step["on"]] if "on" in step else []):
        if ref not in defined:
            problems.append(f"{here}: {ref} is used before it is defined")
    if op in NAMES_A_VARIABLE:
        if step.get("var") not in defined:
            problems.append(f"{here}: {step.get('var')} is not defined")
        else:
            defined.discard(step["var"])
        return problems
    for arg in step.get("args", []):
        problems += validate_value(arg, here, defined)
    if "is" in step:
        problems += validate_expectation(step["is"], here, defined)
    if "throws" in step:
        error = step["throws"]
        if not isinstance(error, dict) or not set(error) <= ERROR_KEYS or not error:
            problems.append(f"{here}: throws must name some of {sorted(ERROR_KEYS)}")
        elif error.get("kind", "DomException") not in ERROR_KINDS:
            problems.append(f"{here}: unknown error kind {error['kind']}")
    if op == "EventListener.new":
        actions = step.get("args", [None])[0]
        for action in actions if isinstance(actions, list) else []:
            problems += validate_action(action, here, defined)
    if "as" in step:
        defined.add(step["as"])
    return problems


def validate_value(value, here, defined):
    problems = []
    if isinstance(value, str) and value.startswith("$"):
        if value not in defined:
            problems.append(f"{here}: {value} is used before it is defined")
    elif isinstance(value, dict):
        if "dict" in value:
            if value["dict"] not in DICTIONARIES:
                problems.append(f"{here}: unknown dictionary {value['dict']}")
        elif "repeat" in value:
            if not isinstance(value.get("times"), int):
                problems.append(f"{here}: repeat needs times")
        elif "utf16" in value:
            if not all(isinstance(unit, int) and 0 <= unit < 65536 for unit in value["utf16"]):
                problems.append(f"{here}: utf16 holds 16-bit code units")
        else:
            problems.append(f"{here}: an argument object is dict, repeat or utf16")
    elif isinstance(value, list):
        for item in value:
            if not isinstance(item, dict):
                problems += validate_value(item, here, defined)
    return problems


def validate_expectation(value, here, defined):
    if isinstance(value, dict) and not ({"repeat", "utf16"} & set(value)):
        if not set(value) <= {"startsWith", "endsWith"}:
            return [f"{here}: an expectation object is repeat, utf16 or startsWith/endsWith"]
    return []


def validate_action(action, here, defined):
    problems = []
    kinds = LISTENER_ACTIONS & set(action)
    if len(kinds) != 1:
        return [f"{here}: a listener action is one of {sorted(LISTENER_ACTIONS)}"]
    if "log" in action:
        if action["log"] not in LOG_KINDS:
            problems.append(f"{here}: unknown log {action['log']}")
        if action["log"] == "currentTargetIs" and action.get("var") not in defined:
            problems.append(f"{here}: {action.get('var')} is not defined")
    if "appendChild" in action and action.get("document") not in defined:
        problems.append(f"{here}: {action.get('document')} is not defined")
    if "keep" in action:
        defined.add(action["keep"])
    return problems


def parse_report(text):
    """Returns {id: ('ok'|'na'|'not ok', rest)} and a list of problems with the lines."""
    results, problems = {}, []
    for line in text.splitlines():
        if not line.strip():
            continue
        match = re.fullmatch(r"(ok|na|not ok) (\S+)(?: (.*))?", line.strip())
        if not match:
            problems.append(f"cannot read the report line: {line!r}")
            continue
        status, cid, rest = match.group(1), match.group(2), match.group(3) or ""
        if cid in results:
            problems.append(f"{cid} is reported twice")
        results[cid] = (status, rest)
    return results, problems


def check_report(spec, language, text):
    """Returns the problems in one language's report; empty when it covers the whole suite."""
    results, problems = parse_report(text)
    cases = {case["id"]: case for case in spec["cases"]}
    if language not in all_languages(spec):
        return [f"{language} is not a language of the suite"]
    for cid in sorted(cases.keys() - results.keys()):
        problems.append(f"{language} did not report {cid}")
    for cid in sorted(results.keys() - cases.keys()):
        problems.append(f"{language} reported {cid}, which is not a case")
    for cid, (status, rest) in sorted(results.items()):
        if cid not in cases:
            continue
        if status == "not ok":
            problems.append(f"{language} failed {cid}: {rest}")
        elif status == "na" and language not in cases[cid].get("notApplicable", {}):
            problems.append(f"{language} skipped {cid}, and the case does not say it may")
        elif status == "ok" and language in cases[cid].get("notApplicable", {}):
            problems.append(f"{language} ran {cid}, which the case lists as not applicable: remove it from the case")
    return problems


def only_in_cases_it_skips(spec, language, op):
    """Whether `language` is not applicable to every case that has a step with `op` (and at least one case has it)."""
    using = [case for case in spec["cases"] if any(step.get("op") == op for step in case.get("steps", []))]
    return bool(using) and all(language in case.get("notApplicable", {}) for case in using)


def check_adapters(spec):
    problems = []
    for language in all_languages(spec):
        files = RUNNERS.get(language)
        if not files:
            problems.append(f"no runner is registered for {language}")
            continue
        text = ""
        for name in files:
            path = BINDINGS / name
            if not path.is_file():
                problems.append(f"{language}: the runner {name} does not exist")
            else:
                text += path.read_text(encoding="utf-8")
        for op in spec["ops"]:
            if only_in_cases_it_skips(spec, language, op):
                continue   # the runner never meets it: every case that uses it is not applicable to this language
            if not any(f"{quote}{op}{quote}" in text for quote in "\"'`"):
                problems.append(f"{language}: the runner does not handle {op}")
    return problems


def self_test():
    spec = load_cases()
    assert validate(spec) == [], validate(spec)
    ids = [case["id"] for case in spec["cases"]]
    na = {case["id"]: set(case.get("notApplicable", {})) for case in spec["cases"]}

    def report(language, drop=(), extra=(), fail=()):
        lines = []
        for cid in ids:
            if cid in drop:
                continue
            if language in na[cid]:
                lines.append(f"na {cid} because")
            elif cid in fail:
                lines.append(f"not ok {cid} it broke")
            else:
                lines.append(f"ok {cid}")
        lines += list(extra)
        return "\n".join(lines)

    assert check_report(spec, "python", report("python")) == []
    assert any("did not report" in p for p in check_report(spec, "python", report("python", drop=[ids[0]])))
    assert any("not a case" in p for p in check_report(spec, "python", report("python", extra=["ok made.up"])))
    assert any("failed" in p for p in check_report(spec, "python", report("python", fail=[ids[1]])))
    assert any("reported twice" in p for p in check_report(spec, "python", report("python", extra=[f"ok {ids[0]}"])))
    skipped = report("python").replace(f"ok {ids[0]}", f"na {ids[0]} not today")
    assert any("does not say it may" in p for p in check_report(spec, "python", skipped))
    assert any("cannot read" in p for p in check_report(spec, "python", report("python") + "\nnonsense"))
    swift_na = next(cid for cid in ids if "swift" in na[cid])
    assert any("not applicable" in p for p in check_report(spec, "swift", report("swift").replace(f"na {swift_na} because", f"ok {swift_na}")))
    broken = json.loads(json.dumps(spec))
    broken["cases"][0]["steps"][0]["op"] = "noSuchOp"
    assert any("unknown operation" in p for p in validate(broken))
    broken = json.loads(json.dumps(spec))
    broken["cases"][2]["steps"][1]["on"] = "$nobody"
    assert any("before it is defined" in p for p in validate(broken))
    broken = json.loads(json.dumps(spec))
    broken["cases"][1]["id"] = broken["cases"][0]["id"]
    assert any("duplicate" in p for p in validate(broken))
    print("self-test ok")


def main(argv):
    if argv == ["--self-test"]:
        self_test()
        return 0
    if len(argv) == 2 and argv[0].endswith("-web"):   # the name of a report, as in DIRECTORY/<language>-web.txt
        argv = ["--web", argv[0].removesuffix("-web"), argv[1]]
    spec = load_cases()
    if argv == ["--validate"]:
        web = load_web_cases()
        problems = validate(spec) + web_cases.validate(web)
        if not problems:
            print(f"{len(spec['cases'])} cases, {len(spec['ops'])} operations, and {len(web['cases'])} cases of the web suite: well formed")
    elif argv == ["--adapters"]:
        problems = check_adapters(spec)
        if not problems:
            print(f"every runner handles all {len(spec['ops'])} operations")
    elif len(argv) == 2 and argv[0] in ("--all", "--engine"):
        problems = []
        languages = spec["languages"] if argv[0] == "--all" else spec["engineLanguages"]
        for language in languages:
            path = Path(argv[1]) / f"{language}.txt"
            if not path.is_file():
                problems.append(f"{language} left no report at {path}")
            else:
                problems += check_report(spec, language, path.read_text(encoding="utf-8"))
        if argv[0] == "--engine":
            web = load_web_cases()
            for language in web["languages"]:
                path = Path(argv[1]) / f"{language}-web.txt"
                if not path.is_file():
                    problems.append(f"{language} left no report of the web suite at {path}")
                else:
                    problems += check_report(web, language, path.read_text(encoding="utf-8"))
            if not problems:
                print(f"every language reported all {len(web['cases'])} cases of the web suite: {', '.join(web['languages'])}")
        if not problems:
            against = "the test double" if argv[0] == "--all" else "the engine"
            print(f"every language reported all {len(spec['cases'])} cases against {against}: {', '.join(languages)}")
    elif len(argv) == 2 and not argv[0].startswith("-") or len(argv) == 3 and argv[0] == "--web":
        if argv[0] == "--web":
            spec, argv = load_web_cases(), argv[1:]
        problems = check_report(spec, argv[0], Path(argv[1]).read_text(encoding="utf-8"))
        if not problems:
            results, _ = parse_report(Path(argv[1]).read_text(encoding="utf-8"))
            skipped = sum(1 for status, _ in results.values() if status == "na")
            print(f"{argv[0]}: all {len(spec['cases'])} cases reported ({len(results) - skipped} passed, {skipped} not applicable)")
    else:
        print(__doc__)
        return 2
    for problem in problems:
        print(f"conformance: {problem}", file=sys.stderr)
    return 1 if problems else 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
