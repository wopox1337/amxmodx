# Entity data tests

Entity data is implemented in the AMX Mod X core. It needs no ReAPI, optional
module, or companion Pawn plugin. The API is inspired by
[CustomEntityData](https://github.com/DeMNiX/customentitydata_amxx), but is not
a drop-in implementation of the `ced_*` API. It uses plugin-local string keys
rather than a global numeric key namespace; it does not dispatch change forwards.
Keys are private by default. A plugin can opt a key into cross-plugin reads
without surrendering write or removal access. Use a plugin's own natives or
forwards for commands, validated writes, or notifications.

```pawn
new Float:origin[3];
entity_data_set(ent, "spawn-count", 0);
entity_data_set_string(ent, "owner-name", "example");
entity_data_set_array(ent, "spawn-origin", origin, sizeof origin);
```

To publish a key from `weapon_system.amxx`:

```pawn
if (entity_data_set(ent, "rarity", 3)) {
	entity_data_set_visibility(ent, "rarity", ENTITY_DATA_PUBLIC_READ);
}
```

A different plugin reads the named owner's value, not a shared global slot:

```pawn
new rarity;
if (entity_data_get_public(ent, "weapon_system.amxx", "rarity", rarity)) {
	// Use a copy of the value. Only weapon_system.amxx may change its key.
}
```

The same key name can exist independently in other plugins. Owner filenames
are exact and case-sensitive, including the extension; ambiguous owners fail
rather than choosing one. Public access is for non-sensitive values intended
for every loaded plugin, not for granting permission to individual readers.
The owner can revoke access with `ENTITY_DATA_PRIVATE`. Visibility persists
when that owner replaces the value; deleting the key clears visibility.

A missing value is distinct from a stored zero or empty string. A failed
getter leaves the output untouched. An entity's edict serial separates two
entities with the same index, even before periodic cleanup runs. Player slots
also have explicit connect/disconnect cleanup; a death or respawn alone does
not remove data. Unloaded plugins and maps release their data. Worldspawn and
edicts the engine does not expose through `INDEXENT` are not supported.

## Release a Pawn-owned resource on removal

Entity data copies cells, strings and array contents. A dynamic `Array:` handle
is only a cell; Entity Data never destroys the handle for you. Watch the live
entity and pass the handle (or your own resource ID) as callback data. For a
plugin that owns several handles, keep them in a plugin-local registry as
well, so `plugin_end()` can release anything still owned. This example tracks
one entity:

```pawn
new Array:g_Items;
new g_RemovalWatch;

stock bool:TrackEntity(entity)
{
	if (g_RemovalWatch)
		return false;

	g_Items = ArrayCreate();
	if (!g_Items)
		return false;

	g_RemovalWatch = entity_data_watch_removal(entity, "OnTrackedEntityRemoved", g_Items);
	if (!g_RemovalWatch)
	{
		ArrayDestroy(g_Items);
		return false;
	}
	return true;
}

public OnTrackedEntityRemoved(entity, Array:items)
{
	// 'entity' is a historical index. Do not query or modify it here.
	#pragma unused entity
	g_RemovalWatch = 0;
	g_Items = Invalid_Array;
	ArrayDestroy(items);
}

public plugin_end()
{
	if (g_RemovalWatch)
		entity_data_unwatch_removal(g_RemovalWatch);
	if (g_Items)
		ArrayDestroy(g_Items);
}
```

Delivery is deferred to the periodic frame sweep (0.25 seconds of server time
between sweeps while frames are running), and cannot block or veto removal.
Free edicts, changed edict serials, and client slot resets are detected. A
player death alone does not end a watch. There is no ordering guarantee between
watches. No callback is sent for watches abandoned on map end, plugin unload,
or explicit cancellation. If a plugin is paused when delivery is attempted, the
callback is not replayed on unpause. Keep resource cleanup in your plugin's
normal teardown path. Unwatched entities do not add scanning work.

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

Do not deploy the smoke plugins to a live game server.
