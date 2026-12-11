#include <amxmodx>
#include <amxmisc>
#include <engine>

new g_RemovedIndex;
new g_RemovalWatch;
new g_RemovalCalls;
new Array:g_RemovalArray;

public plugin_init()
{
	set_task_ex(0.1, "RunEntityDataSmoke");
}

public RunEntityDataSmoke()
{
	new ent = create_entity("info_target");
	new value = 99;
	new Float:scalar;
	new Float:vec[3] = {0.0, -2.0, 3.5};
	new Float:out[4] = {1.0, 1.0, 1.0, 8.0};
	new text[16];

	if (!ent
		|| entity_data_get(ent, "missing", value) || value != 99
		|| !entity_data_set(ent, "value", 0)
		|| !entity_data_exists(ent, "value")
		|| !entity_data_get(ent, "value", value) || value != 0
		|| !entity_data_set(ent, "float", -1.25)
		|| !entity_data_get(ent, "float", scalar) || scalar != -1.25
		|| !entity_data_set_array(ent, "vec", vec, sizeof vec)
		|| entity_data_get_array(ent, "vec", out, 2) != 0 || out[0] != 1.0
		|| entity_data_get_array(ent, "vec", out, sizeof out) != 3
		|| out[0] != 0.0 || out[1] != -2.0 || out[2] != 3.5 || out[3] != 8.0
		|| !entity_data_set_string(ent, "text", "Hello")
		|| !entity_data_get_string(ent, "text", text, charsmax(text)) || !equal(text, "Hello")
		|| !entity_data_remove(ent, "text") || entity_data_exists(ent, "text"))
	{
		set_fail_state("entity-data smoke: value round trip failed");
		return;
	}

	if (!CheckPeer(ent, false)
		|| !entity_data_set_visibility(ent, "value", ENTITY_DATA_PUBLIC_READ)
		|| !CheckPeer(ent, true)
		|| !entity_data_get(ent, "value", value) || value != 0
		|| !entity_data_set_visibility(ent, "value", ENTITY_DATA_PRIVATE)
		|| !CheckPeer(ent, false)
		|| !entity_data_set_visibility(ent, "value", ENTITY_DATA_PUBLIC_READ))
	{
		set_fail_state("entity-data smoke: publication, revocation or plugin-local isolation failed");
		return;
	}

	g_RemovedIndex = ent;
	g_RemovalArray = ArrayCreate(1);
	ArrayPushCell(g_RemovalArray, 12345);
	g_RemovalWatch = entity_data_watch_removal(ent, "OnTrackedRemoval", g_RemovalArray);
	new cancelled = entity_data_watch_removal(ent, "OnCancelledRemoval");
	if (!g_RemovalWatch || !cancelled || !entity_data_unwatch_removal(cancelled))
	{
		remove_entity(ent);
		set_fail_state("entity-data smoke: removal watch registration or cancellation failed");
		return;
	}
	remove_entity(ent);
	if (entity_data_exists(ent, "value"))
	{
		set_fail_state("entity-data smoke: removed entity still has data");
		return;
	}

	// GoldSrc may delay index recycling after the first two seconds of a map.
	set_task_ex(0.7, "CheckEntityDataReuse");
}

stock bool:CheckPeer(entity, bool:public_read)
{
	if (callfunc_begin("PeerCheck", "entity_data_peer.amxx") != 1)
		return false;

	callfunc_push_int(entity);
	callfunc_push_int(public_read);
	return callfunc_end() == 1;
}

public OnTrackedRemoval(entity, Array:items)
{
	if (entity != g_RemovedIndex || items != g_RemovalArray || ArrayGetCell(items, 0) != 12345
		|| entity_data_unwatch_removal(g_RemovalWatch))
	{
		set_fail_state("entity-data smoke: removal callback arguments or one-shot semantics failed");
		return;
	}

	ArrayDestroy(items);
	g_RemovalArray = Invalid_Array;
	++g_RemovalCalls;
}

public OnCancelledRemoval(entity, any:data)
{
	#pragma unused entity, data
	set_fail_state("entity-data smoke: cancelled callback was called");
}

public plugin_end()
{
	if (g_RemovalArray)
	{
		entity_data_unwatch_removal(g_RemovalWatch);
		ArrayDestroy(g_RemovalArray);
	}
}

public CheckEntityDataReuse()
{
	if (g_RemovalCalls != 1 || g_RemovalArray)
	{
		set_fail_state("entity-data smoke: removal callback did not release its resource");
		return;
	}
	new ent = create_entity("info_target");
	if (!ent || ent != g_RemovedIndex)
	{
		if (ent)
			remove_entity(ent);
		set_fail_state("entity-data smoke: cannot prove reuse on this busy map");
		return;
	}
	if (entity_data_exists(ent, "value") || entity_data_exists(ent, "vec")
		|| !CheckPeer(ent, false))
	{
		set_fail_state("entity-data smoke: stale data after edict reuse");
		return;
	}
	remove_entity(ent);
	server_print("ENTITY_DATA_SMOKE: PASS");
}
