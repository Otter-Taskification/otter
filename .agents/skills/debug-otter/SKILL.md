---
name: debug-otter
description: Diagnose Otter crashes, segfaults, memory errors, and malformed OTF2 traces using ASan, debug OTF2, gdb, and otf2-print. Use when debugging an Otter runtime failure, inspecting OTF2 writer/archive state, or verifying trace definitions.
---

# Debugging Otter

Otter/OTF2-specific mechanics for crash and trace diagnosis. Pair with `diagnosing-bugs` for loop discipline, `get-otf2` for fetching OTF2, and `build-otter` for standard presets.

## Steps

### 1. Choose instrumentation and build Otter

- **Memory / lifecycle bugs (segfault, UAF, OOB, leaks)**: configure `clang-debug-asan` (or `clang-debug-asan-tests` for unit tests) first so AddressSanitizer reports exact allocation, free, and use stacks immediately.
- **Stepping into OTF2 internals**: build a static debug OTF2 install in `build-otf2/<ver>-debug` and build Otter with `clang-dev`.
  - Run `scripts/get-otf2.sh --install --debug <ver>` (leaves the unpacked source tree in `/tmp` so `gdb` resolves OTF2 source lines).
  - Confirm debug symbols exist: `readelf -S build-otf2/<ver>-debug/lib/libotf2.a | grep -m1 .debug_info`.
- **Switch `OTF2_ROOT` cleanly**: remove `build/<preset>/CMakeCache.txt` before running `cmake --preset <preset> -DOTF2_ROOT=<path>`, then verify `OTF2_LIBRARY` in `CMakeCache.txt` points to the target install.

*Done when*: Otter library (and test target, if applicable) links against the intended OTF2 build.

### 2. Reproduce (red)

- Isolate trace output by setting `OTTER_TRACE_PATH=/tmp/otter-debug-trace` so runs keep the workspace clean.
- When building a `scratch/` demonstrator, pass `BUILD_DIR=../build/<preset> OTF2_DIR=../build-otf2/<ver>-debug` on the `make` command line to avoid editing `scratch/Makefile`.
- Run the reproducer directly and capture its exit status / stderr.

*Done when*: one deterministic command reproduces the exact failure (signal, non-zero exit, or sanitizer error).

### 3. Inspect crash state

- **ASan build**: capture the full ASan report (faulting access, prior `free()` stack, allocation stack).
- **`gdb` (batch, non-interactive)**:
```bash
  OTTER_TRACE_PATH=/tmp/otter-debug-trace gdb -batch \
    -ex run -ex "bt full" \
    -ex "frame 0" -ex list \
    -ex "frame 1" -ex list \
    -ex "frame 2" -ex list \
    <binary>
```
- Inspect the live Otter and OTF2 structs at the crash frame (`p *writerHandle`, `p *state`). Check for freed-chunk telltales (non-canonical pointer values, glibc tcache mangled pointers/keys, destroyed mutex `__kind = -1`) and verify lifecycle order against `trace_finalise()` / `OTF2_Archive_Close()`.

*Done when*: root cause is pinned to exact file, line, and violated invariant (with live gdb or ASan evidence).

### 4. Verify fix (green) and inspect trace

- Rebuild Otter and the reproducer, re-run the Step 2 command, and confirm exit `0` (plus `ctest --test-dir build/<preset> --output-on-failure` when tests are enabled).
- Validate written OTF2 global definitions and ordering (e.g. `STRING` definitions preceding `REGION` / `LOCATION` refs):
  ```bash
  ANCHOR=$(find /tmp/otter-debug-trace -name '*.otf2' | head -n 1)
  <otf2-root>/bin/otf2-print -G "$ANCHOR"
  ```
- Remove `/tmp/otter-debug-trace`.

*Done when*: reproducer exits `0`, `otf2-print -G` shows expected definitions with resolved refs, and temporary traces are removed.
