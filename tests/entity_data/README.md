# Entity data tests

Entity data is implemented in the AMX Mod X core. It needs no ReAPI, optional
module, or companion Pawn plugin. The API is inspired by
[CustomEntityData](https://github.com/DeMNiX/customentitydata_amxx), but is not
a drop-in implementation of the `ced_*` API. It uses plugin-local string keys
rather than a global numeric key namespace; it does not dispatch change forwards.
Use a plugin's own natives or forwards if another plugin should consume its data.

```pawn
new Float:origin[3];
entity_data_set(ent, "spawn-count", 0);
entity_data_set_string(ent, "owner-name", "example");
entity_data_set_array(ent, "spawn-origin", origin, sizeof origin);
```

A missing value is distinct from a stored zero or empty string. A failed
getter leaves the output untouched. An entity's edict serial separates two
entities with the same index, even before periodic cleanup runs. Player slots
also have explicit connect/disconnect cleanup; a death or respawn alone does
not remove data. Unloaded plugins and maps release their data. Worldspawn and
edicts the engine does not expose through `INDEXENT` are not supported.

## Check API availability

`ENTITY_DATA_API_VERSION` is defined by the compile-time include (initially
1). Guard optional code with `#if defined ENTITY_DATA_API_VERSION`; a build
against earlier SDK headers can then omit the entire feature.

On the server, `entity_data_api_version()` returns the API version implemented
by the running AMXX core, independent of the header used to compile the
plugin. A binary that should also load on earlier cores needs a narrowly
scoped `set_native_filter()` during `plugin_natives()`. See the
[optional plugin test](../../plugins/testsuite/entity_data_optional_test.sma):
it watches for exactly the natives it imports, never calls a missing native,
and leaves unrelated missing natives and attempted calls as errors. Merge
the check into your existing native filter if your plugin already has one.

## Run

- `tests/entity_data/run.sh`: portable C store tests. With GCC/Clang, rerun with
  `CFLAGS='-fsanitize=address,undefined -g'` for memory and UB checks.
- `tests/entity_data/run_natives.sh /path/to/hlsdk /path/to/metamod-hl1`:
  32-bit tests invoking the actual registered C++ native adapters against a small
  fake engine and AMX address resolver. Requires a multilib compiler on Linux;
  set `TEST_RUNNER` to an i386 launcher if needed.
- Compile `plugins/testsuite/entity_data_peer.sma` and
  `plugins/testsuite/entity_data_test.sma` with the current
  repository includes. On an isolated GoldSrc server with the rebuilt core and
  Engine module, list both compiled plugins in `plugins.ini` (peer first).
  Use a quiet test map and look for `ENTITY_DATA_SMOKE: PASS` in the console.
  Repeat after `changelevel`. A busy map can allocate the freed slot before
  the test can reuse it; the fixture reports that as inconclusive rather than
  reporting success without exercising index reuse.

- Compile `plugins/testsuite/entity_data_optional_test.sma` with the updated
  include. Load the same plugin on both the updated and an older stock AMXX
  core: expect `ENTITY_DATA_OPTIONAL: available` and
  `ENTITY_DATA_OPTIONAL: fallback`, respectively. Compile once against the
  older stock include to exercise the compile-time fallback.

Do not deploy the smoke plugins to a live game server.
