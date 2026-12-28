# NIL-0208: Ship the Hivemind project test in the niltest archive

- **Status:** Implemented in the test runner source unit
- **Scope:** `exec-nilf-test`, mounted at `niltest`

## Context

CMake registers `niltest.hivemind-project` using `tests/hivemind_project.py`.
A source checkout contained the fixture. Djinn omitted the tests directory,
so an archive consumer could register a test it could never run.

## Decision

Include `tests` in `djinn.nilf-test.nildata`. Keep the same relative path
for CTest and for developers running the fixture directly.

## Tradeoffs

The source archive includes a Python fixture and will include future
tracked fixtures in that directory. The installed test runner has no new
runtime dependency. Keep generated test output outside the tracked sources.

## Verification

With the Execute launcher configured and `NIL_SDK` pointing to an installed
development SDK, run from the unit root.

```sh
"$DJINN" package --project "$PWD"
unit="nilf-test-$(cat version)"
archive=".execute/djinn-void/packages/$unit.tar.gz"
tar -xOzf "$archive" "$unit/tests/hivemind_project.py" | cmp - tests/hivemind_project.py
python3 ".execute/djinn-void/packages/$unit/tests/hivemind_project.py" \
  --builder "$NIL_SDK/nilbuild" --tester "$NIL_SDK/niltest" \
  --compiler "$NIL_SDK/nilcompiler" --interpreter "$NIL_SDK/nilinterpreter"
```

The fixture builds and runs the binary Hivemind entry, discovers its
embedded probe and verifies one passing test with the expected output.
