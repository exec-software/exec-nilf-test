#!/usr/bin/env python3
"""Check provider argument boundaries, compiler reports and replay parsing."""

import argparse
import json
from pathlib import Path
import subprocess
import tempfile


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--tester", required=True, type=lambda arg: Path(arg).resolve())
    tester = parser.parse_args().tester
    with tempfile.TemporaryDirectory(prefix="niltest provider ") as folder:
        root = Path(folder).resolve()
        source = root / "source.ny"
        source.touch()
        tool = root / "test tool"
        tool.write_text('''#!/usr/bin/env python3
import json
from pathlib import Path
import sys

args = sys.argv[1:]
with Path("calls").open("a") as log:
    print(json.dumps(args), file=log)
if "--test-list" in args:
    print(Path("manifest").read_text())
elif "--test" in args:
    Path(args[args.index("--output") + 1]).touch()
else:
    sys.exit(77)
''', encoding="utf-8")
        tool.chmod(0o700)
        test = dict(id="niltest-abcd", kind="property", name="sample", function="sample", suite="",
                    bounds=[10], file=str(source), line=1)
        service = dict(name="shop.price", provider="fake_price", path=["sample", "price"])
        unknown = dict(reason="indirect call", path=["sample", "lookup"])
        details = dict(complete=False, services=[service], unknownCalls=[unknown])
        log = root / "calls"

        def run(*args, command="run", status=0, fmt="json"):
            log.write_text("")
            (root / "manifest").write_text(json.dumps({"schema": "nil.tests.v1", "tests": [test]}))
            result = subprocess.run([tester, command, "--compiler", tool, "--interpreter", tool,
                                     "--format", fmt, source, *args], cwd=root, stdin=subprocess.DEVNULL,
                                    capture_output=True, text=True, timeout=15)
            assert result.returncode == status, result
            return json.loads(result.stdout) if fmt == "json" else result.stdout

        def rejected(*args):
            result = run(*args, status=2)
            assert result["errors"] and not log.read_text(), result

        def check_calls(names, reporting):
            discovery, build, child = map(json.loads, log.read_text().splitlines())
            assert "--test-list" in discovery and "--test" in build, (discovery, build)
            assert ("--services" in discovery) == reporting and "--services" not in build
            for call in (discovery, build):
                assert [call[i + 1] for i, arg in enumerate(call) if arg == "--test-provider"] == names, call
            assert "--test-provider" not in child and "--services" not in child, child

        names = ["a" * 63, "b.c", "c0", "d", "e", "f", "g", "shop.price"]
        selection = [word for name in reversed(names) for word in ("--provider", name)]
        test["serviceReport"] = details
        result = run("--services", *selection, "--trials", "1")
        check_calls(names, True)
        case, = result["tests"]
        assert result["providers"] == names and case["serviceReport"] == details, result
        token = case["property"]["replay"]
        assert token.startswith("np2.") and token.endswith(":" + ",".join(names)), token
        human = run("--services", *selection, command="list", fmt="human")
        assert "shop.price [fake_price] via sample -> price" in human, human
        assert "indirect call" in human and "sample -> lookup" in human and "incomplete" in human, human
        del test["serviceReport"]
        replayed = run("--replay", token)
        check_calls(names, False)
        assert replayed["tests"][0]["property"]["replay"] == token, replayed

        rejected("--provider", names[0], "--replay", token)
        rejected(*selection, "--provider", "extra")
        rejected("--provider", "foo", "--provider", "foo")
        rejected("--services", "--services")
        base = token.partition(":")[0]
        rejected("--replay", base)
        rejected("--replay", token.replace("np2.", "np1."))
        for invalid in ("", ".price", "shop.", "shop..price", "shop.1", "shop._price",
                        "Upper", "time.now", "a" * 64, "é", "../a", "--services", "a:b"):
            rejected("--provider", invalid)
            rejected("--replay", base + ":" + invalid)
        for suffix in ("z,a", "a,a", "a,b,c,d,e,f,g,h,i", "a,", "a" * 768):
            rejected("--replay", base + ":" + suffix)

        for invalid in (None, dict(details, complete=True), dict(details, complete="false"),
                        dict(details, services=[dict(service, path=[])]),
                        dict(details, unknownCalls=[dict(unknown, path=[7])]),
                        dict(details, services=[dict(service, provider="")])):
            if invalid is not None:
                test["serviceReport"] = invalid
            report = run("--services", status=2)
            assert report["errors"] and not report["tests"] and len(log.read_text().splitlines()) == 1, report


if __name__ == "__main__":
    main()
