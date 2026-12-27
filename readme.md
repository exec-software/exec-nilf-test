# NIL Test

Discover and run tests in Ny and Matrix projects.

The runner shares process handling and manifest parsing with the build tools. Qualify it against the framework test projects.

## Component references

- [Engineering notes](notebook/README.md)
- [NIL-0024: Tests alongside source](docs/design/NIL-0024-colocated-testing.md)
- [Testing Ny and Matrix programs](docs/tools/testing.md)

## Source package

[NIL Framework](https://github.com/exec-software/exec-nil-framework) mounts this
unit at `niltest`. The [Execute project](djinn.nilf-test.nildata) and
[version](version) identify the source archive independently of SDK releases.

With the [Execute starter kit](https://github.com/exec-software/exec) CMake
driver installed, set `DJINN` to its `.execute/djinn.an` launcher. Run these
commands from this repository to inspect the unit and package its sources.

```sh
"$DJINN" inspect --project .
"$DJINN" package --project .
```

Find the archive in `.execute/djinn-void/packages/`. For integration testing,
use a framework checkout that pins this revision. The CMake target is `niltest`.
Run the following from the framework root with its build prerequisites installed.

```sh
python3 scripts/nilf_units.py verify
cmake -S . -B build -DBUILD_TESTING=ON
cmake --build build --target niltest
cmake --build build
ctest --test-dir build --output-on-failure --no-tests=error
```

See the [source packaging decision](docs/design/NIL-0181-version-framework-source-units.md)
for provenance and compatibility checks. Submit source changes here and
update the framework pin in a separate review.

[Contributors](contributors.md) · [MIT license](LICENSE) · [Security](SECURITY.md) · [Support Execute Software on Ko-fi](https://ko-fi.com/execsoftware)
