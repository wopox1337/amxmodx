# Pawn Frame Profiler

An optional native AMX Mod X module. It captures named Pawn entries and native
calls around a slow frame as a local trace. It installs no Pawn natives and
does not require or depend on GoldSrc Alloy or ReHLDS.

## Install

1. Build the instrumented AMXX core and the profiler module from the **same**
   source tree. Install that core in place of the standard Metamod AMXX core
   and put `profiler_amxx_i386.so` (Linux) or `profiler_amxx.dll` (Windows) in
   `addons/amxmodx/modules/`.
2. Add `profiler` to `addons/amxmodx/configs/modules.ini`. Existing Pawn
   plugins do not need to be rebuilt. A standard AMXX core without the
   versioned observer API logs that this module is disabled.
3. Before starting the server process, set `AMXX_PROFILER_SLOW_MS=40` and
   `AMXX_PROFILER_TRACE=/private/local/cs1/slow-frame.json` (Windows example:
   `C:/GoldSrc/diagnostics/cs1/slow-frame.json`). Use a private, pre-created,
   writable directory per server, on a local disk. Unix files are mode 0600;
   on Windows restrict the directory ACL. Omit the threshold, or remove the
   module from `modules.ini`, to turn profiling off.
4. Trigger the issue on an isolated server first. Open `slow-frame.json` via
   **Open trace file** in Perfetto, or **Load** in Chromium's `chrome://tracing`.
   Inspect the game-thread interval and expand the named Pawn/native slices.
   Treat plugin names and timing as operationally sensitive.

## Interpret the result

- A frame in this capture is the **elapsed interval between successive AMXX
  post-StartFrame callbacks**. It includes engine pacing, so set the threshold
  above your server's baseline. It is not the engine's active `SV_Frame` time.
- The script span includes time in nested native/AMX calls and blocking I/O.
  Do not sum parent and child durations. Missing or short Pawn/native spans in
  a slow frame do not prove the engine caused it. These are elapsed times, not
  sampled CPU usage or a profile of internal Pawn functions/opcodes.
- This measures entries through core `amx_Exec` on the game thread and
  calls through AMXX's default native callback. Optimized opcodes or native
  invocations bypassing that callback are not individually attributed.
- There is only one output file, atomically replaced by a newer capture.
  The main thread does not write it: it hands off at most 1,024 spans to one
  background writer. `omitted_spans` shows capacity drops; while the worker is
  busy another slow frame can be skipped. Map changes reset the live buffer.
- To compare with GoldSrc Alloy, pick the same server (e.g. `cs1` in the
  configured trace path and the Grafana server label) and match the trace's
  top-level `unix_end_ms` UTC timestamp to the Grafana spike. This is a time
  correlation, **not an exact shared frame ID**. No trace data goes to Alloy.
- To diagnose intervals that **never finish**, optionally set
  `AMXX_PROFILER_HANG_MS=1000`. The background thread watches for missing
  AMXX frame heartbeats and atomically writes `slow-frame.json.hang.json`
  once per stalled interval. This report is separate from the slow-frame
  timeline and can be saved before the game thread returns. It contains the
  last observed open Pawn or native call (or `null` if there was none).
  The game thread never waits for the writer; an update can be skipped, so
  this is a breadcrumb, **not** a stack, proof of cause, or crash dump.
  Loading/map changes or an intentionally paused server can also delay
  callbacks. A process stopped or killed entirely requires external diagnostics.

Test the overhead under representative load before production use. When
enabled, the core takes timestamps and copies labels for each recorded
entry/native even on frames that never cross the threshold. The optional
hang watchdog also copies an active-call breadcrumb at entry and exit. No network
listener, plugin arguments or game state are recorded.

## Verification

Run the SDK integration smoke test on Linux with
`sh modules/profiler/tests/run.sh`. It loads the real SDK entry points against
a stubbed module host, exercises callback/native nesting and buffer overflow,
and checks that an open native appears in the heartbeat report **before**
returning. It also checks the trace JSON and Unix file mode.

An isolated Linux i386 run with ReHLDS 3.15.0.896, Metamod-r 1.3.0.149 and
ReGameDLL 5.26.0.668-dev measured a 187.966 ms interval with a named
183.007 ms Pawn callback and its nested `server_print` native. A separate
3.594 s Pawn callback produced a heartbeat report at 415.838 ms, while
the callback was still active, and a normal trace after it returned.
The same server also ran GoldSrc Alloy and exported engine metrics.
The stock-core and threshold-unset tests both kept Pawn running without
producing a trace. These are isolated functional checks, not load or
Windows runtime tests.
