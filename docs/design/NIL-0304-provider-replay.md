# NIL-0304: Record and replay test providers

**Status** Implemented in the test runner source unit.

## Problem

An input may fail only with a particular test implementation of a service.
Discovery, compilation and replay must agree about the implementation.
A reviewer also needs to see when the compiler cannot resolve a call.

## Decision

Accept `--provider NAME` on `niltest list` and `niltest run`. Select at most
eight distinct service names. Each name contains 1 to 63 ASCII characters
with dot-separated segments matching `[a-z][a-z0-9_]*`. Reserve `time.now`
for `--clock-ms`. Sort the names and pass each as a separate
`--test-provider NAME` pair to discovery and to every test build.
Record the selection as the report's top-level `providers` array.

Keep [np1](NIL-0297-property-replay.md) byte-for-byte when no provider
is selected. Otherwise use `np2.id.target.clock.seed.trial.bounds.inputs:names`.
The base retains its 256-byte limit. The colon and comma-separated names
add at most 512 bytes. Reject malformed, unsorted and duplicate names.
Replay supplies the provider set, so reject any explicit selection.

`--services` requests `serviceReport` from compiler discovery. Validate the
report shape and completeness flag before using the result and preserve
the report on each route. Print service names, providers, unresolved calls
and paths in human mode. This display option remains available on replay.

## Tradeoffs

Only the selected identifiers persist. Editing a provider can change a
replay just as editing a test can. Preserve the source revision separately.
Service reports increase discovery output and remain subject to the runner's
capture limits. A complete report covers the compiler's named services and
clock reads. Host permissions and other effects require separate review.

## Verification

On Linux run `ctest --test-dir .execute/djinn-void/cmake --output-on-failure --no-tests=error -R '^niltest[.]provider-controls$'`.
The fixture checks the compiler arguments, plain and replayed runs, invalid
tokens, missing or inconsistent reports and human diagnostics. Run
`nilbuild.project-replay` for the paired compiler and real execution routes.
See the [runner guide](../tools/testing.md#select-test-providers-and-trace-services).
