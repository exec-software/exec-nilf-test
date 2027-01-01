# NIL-0297: Reduce and replay generated inputs in niltest

**Status** Implemented in the test runner source unit.

## Problem

A seed alone cannot reproduce a failure after a generator changes. Drawing
values separately inside each backend would also let the VM and the native
executable observe different examples.

## Decision

Consume checked `property` entries from `nil.tests.v1`. Start a fresh
`std::mt19937` per test with the chosen unsigned 32-bit seed. For bound
`b`, discard samples below `2^32 mod b` before taking the remainder modulo
`b`. Use all zeros and all inclusive maxima at trial indices 1 and 2
without advancing the engine. Supply decimal values after the test ID to
each compiled route. Each invocation has fresh globals and a child process.
Compare raw streams before any conversion for display.

On failure repeat the input once. Accept a smaller coordinate only if each
route preserves its outcome and the same assertion site and operator, or
both routes complete and the disagreeing streams retain their exact bytes.
Preserve the original on an unstable repeat. Never substitute a timeout,
signal or partial build for the failure. Try zero and bisect each coordinate.
Stop at 64 attempts including confirmation, at the shorter of five seconds
and the per-case deadline, or on cancellation or exhausted capture. Cap
initial tuples and additional retries separately at 10,000 per run.

Use the data-only token
`np1.id.target.clock.seed.trial.bounds.inputs`.
The target is `vm`, `native` or `all`. Clock is `live` or fixed Unix
milliseconds. Bounds and inputs are comma-separated decimal lists.
Limit tokens to 256 bytes. Reject unknown IDs, changed domains, invalid
numbers, out-of-range values and conflicting controls. Use the supplied
values directly without generating or reducing them again.

After ordinary cases, default `NIL_CRASH_REPORT` to zero for generated
processes when neither crash setting was supplied. A reduced assertion
otherwise leaves one file per failed VM attempt in the project directory.
Keep stderr in the result and honor explicit `NIL_CRASH_DIR` and
`NIL_CRASH_REPORT` settings. Check the default and opt-in paths in
`niltest.properties`.

## Tradeoffs

A fresh process per tuple costs startup time. Coordinate reduction is
bounded and cannot promise a global minimum. The existing human-readable
assertion panic supplies the site and method. An unrecognized diagnostic
stays unreduced. Reports retain only the last passing tuple or the chosen
failure. Inputs can be replayed after a body edit at the same test identity.
The token cannot restore an old compiler or an external resource.

## Verification

Run the framework's `niltest.properties`, `niltest.process-contract`,
`niltest.harness-inputs` and `niltest.clock` tests with a matching compiler.
Check that the three languages reduce the same failing example, a changed
range is refused, no user initialization occurs for invalid selections,
different raw bytes produce a failure and changing output stops reduction.
See the [runner guide](../tools/testing.md#generate-and-replay-inputs).
