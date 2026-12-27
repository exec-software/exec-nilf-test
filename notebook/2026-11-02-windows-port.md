# Reading process identities during replacement · November 2026

A test worker publishes a complete PID and creation-time record by atomic
rename. The Windows reader at `f4d5d04` allows `FILE_SHARE_DELETE` so its
own open handle cannot prevent that replacement. Keep the ten-second
deadline and both identity checks. On malformed input the harness must
still clean up the children it already knows about.

The regression exercise covered 39 process invocations. The exact handle
responsible for the earlier interference was never identified.

---

Source record · NIL Framework `22516aa` · `notebook/2026-11-02-windows-port.md`
