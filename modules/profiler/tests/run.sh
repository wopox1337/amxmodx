#!/bin/sh
set -eu
cd "$(dirname "$0")/../../.."
dir=$(mktemp -d)
trap 'rm -rf "$dir"' EXIT
${CXX:-c++} -std=c++11 -pthread -DHAVE_STDINT_H -DLINUX -D_LINUX \
  -Ipublic -Ipublic/sdk -Ipublic/amtl -Ipublic/amtl/amtl -Iamxmodx -Imodules/profiler \
  modules/profiler/tests/sdk-smoke.cpp modules/profiler/Trace.cpp modules/profiler/module.cpp \
  public/sdk/amxxmodule.cpp amxmodx/ExecutionProfiler.cpp -o "$dir/smoke"
AMXX_PROFILER_SLOW_MS=10 AMXX_PROFILER_TRACE="$dir/trace.json" "$dir/smoke" "$dir/trace.json"
python3 - "$dir/trace.json" <<'PY'
import json, stat, sys
from pathlib import Path
path = Path(sys.argv[1])
data = json.loads(path.read_text())
assert stat.S_IMODE(path.stat().st_mode) == 0o600
assert data["omitted_spans"] == 78
frame, pawn, native, *noise = data["traceEvents"]
assert frame["dur"] >= 10000 and frame["name"] == "StartFrame interval"
assert pawn["name"] == "DoWork" and pawn["args"]["plugin"] == 'fixture".amxx'
assert native["name"] == "SlowNative" and native["args"]["error"] == 3
assert pawn["ts"] <= native["ts"] and native["ts"] + native["dur"] <= pawn["ts"] + pawn["dur"]
assert len(noise) == 1022 and native["args"]["complete"]
PY
