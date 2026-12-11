// vim: set ts=4 sw=4 tw=99 noet:
//
// AMX Mod X, based on AMX Mod by Aleksander Naszko ("OLO").
// Copyright (C) The AMX Mod X Development Team.
//
// This software is licensed under the GNU General Public License, version 3 or higher.
// Additional exceptions apply. For full license details, see LICENSE.txt or visit:
//     https://alliedmods.net/amxmodx-license

// AMX Mod X core natives for plugin-local data attached to live edicts.
#include "amxmodx.h"
#include "entity_data.h"
#include <limits.h>

static EntityDataStore g_EntityData;
static float g_EntityDataNextSweep;

struct EntityRemovalWatch
{
	EntityRemovalWatch *next;
	AMX *owner;
	int index;
	int serial;
	int forward;
	cell token;
	cell data;
};

static EntityRemovalWatch *g_EntityRemovalWatches;
static EntityRemovalWatch *g_PendingEntityRemovals;
static EntityRemovalWatch *g_ReadyEntityRemovals;
static cell g_LastEntityRemovalToken;
static bool g_DispatchingEntityRemovals;

static void MoveToPending(EntityRemovalWatch **link)
{
	auto watch = *link;
	*link = watch->next;
	watch->next = g_PendingEntityRemovals;
	g_PendingEntityRemovals = watch;
}

static void DeleteWatch(EntityRemovalWatch *watch)
{
	unregisterSPForward(watch->forward);
	free(watch);
}

static bool CancelWatches(EntityRemovalWatch **link, const void *owner, cell token = 0)
{
	bool cancelled = false;
	while (*link)
	{
		auto watch = *link;
		if ((!owner || watch->owner == owner) && (!token || watch->token == token))
		{
			*link = watch->next;
			DeleteWatch(watch);
			if (token)
				return true;
			cancelled = true;
		}
		else
			link = &watch->next;
	}
	return cancelled;
}

static int ResolveEntity(int index, int *serial, void *)
{
	if (!gpGlobals || index <= 0 || index >= gpGlobals->maxEntities)
		return 0;

	edict_t *edict = INDEXENT(index);
	if (!edict || edict->free)
		return 0;

	*serial = edict->serialnumber;
	return 1;
}

void EntityDataFrame()
{
	if (g_DispatchingEntityRemovals || !gpGlobals)
		return;

	if ((g_EntityData.active || g_EntityRemovalWatches || g_PendingEntityRemovals) &&
	    gpGlobals->time >= g_EntityDataNextSweep)
	{
		g_EntityDataNextSweep = gpGlobals->time + 0.25f;
		EntityDataSweep(&g_EntityData, ResolveEntity, nullptr);

		for (auto link = &g_EntityRemovalWatches; *link;)
		{
			auto watch = *link;
			int serial;
			if (!ResolveEntity(watch->index, &serial, nullptr) || serial != watch->serial)
				MoveToPending(link);
			else
				link = &watch->next;
		}

		// Remove each subscription before running Pawn. A callback can cancel
		// another pending watch or register a watch for a new occupant of the slot.
		g_DispatchingEntityRemovals = true;
		g_ReadyEntityRemovals = g_PendingEntityRemovals;
		g_PendingEntityRemovals = nullptr;
		while (auto watch = g_ReadyEntityRemovals)
		{
			g_ReadyEntityRemovals = watch->next;
			executeForwards(watch->forward, static_cast<cell>(watch->index), watch->data);
			DeleteWatch(watch);
		}
		g_DispatchingEntityRemovals = false;
	}
}

void EntityDataClientReset(int index)
{
	EntityDataForget(&g_EntityData, index);
	for (auto link = &g_EntityRemovalWatches; *link;)
	{
		if ((*link)->index == index)
			MoveToPending(link);
		else
			link = &(*link)->next;
	}
}

void EntityDataPluginUnload(const void *owner)
{
	EntityDataForgetOwner(&g_EntityData, owner);
	CancelWatches(&g_EntityRemovalWatches, owner);
	CancelWatches(&g_PendingEntityRemovals, owner);
	CancelWatches(&g_ReadyEntityRemovals, owner);
}

void EntityDataMapEnd()
{
	CancelWatches(&g_EntityRemovalWatches, nullptr);
	CancelWatches(&g_PendingEntityRemovals, nullptr);
	CancelWatches(&g_ReadyEntityRemovals, nullptr);
	EntityDataClear(&g_EntityData);
	g_EntityDataNextSweep = 0.0f;
}

static size_t AccessibleCells(AMX *amx, cell address)
{
	if (address < 0 || address % sizeof(cell) != 0 || address >= amx->stp)
		return 0;
	if (address < amx->hea)
		return (amx->hea - address) / sizeof(cell);
	if (address >= amx->stk)
		return (amx->stp - address) / sizeof(cell);
	return 0;
}

static cell *GetCells(AMX *amx, cell address, size_t count)
{
	cell *cells;
	return count <= AccessibleCells(amx, address) &&
	       amx_GetAddr(amx, address, &cells) == AMX_ERR_NONE ? cells : nullptr;
}

static bool ReadText(AMX *amx, cell address, char *out, size_t capacity)
{
	const size_t available = AccessibleCells(amx, address);
	const cell *src = GetCells(amx, address, 1);
	if (!src)
		return false;
	for (size_t i = 0; i < capacity && i < available; ++i)
	{
		if (src[i] < 0 || src[i] > 255)
			return false;
		out[i] = static_cast<char>(src[i]);
		if (!src[i])
			return true;
	}
	return false;
}

struct EntityDataKey
{
	int index;
	int serial;
	char name[ENTITY_DATA_KEY_MAX + 1];

	bool Read(AMX *amx, cell *params, int expected, int key_param = 2)
	{
		if (params[0] != expected * static_cast<int>(sizeof(cell)))
			return false;
		index = params[1];
		if (!ResolveEntity(index, &serial, nullptr))
		{
			EntityDataForget(&g_EntityData, index);
			return false;
		}
		return ReadText(amx, params[key_param], name, sizeof(name)) && name[0];
	}

	bool Set(AMX *amx, EntityDataType type, const void *value, size_t bytes) const
	{
		return EntityDataSet(&g_EntityData, gpGlobals->maxEntities, index, serial, amx,
		                     name, type, value, bytes) != 0;
	}

	const void *Get(AMX *owner, EntityDataType *type, size_t *bytes, bool public_only = false) const
	{
		if (!owner)
			return nullptr;
		return public_only
		    ? EntityDataGetPublic(&g_EntityData, index, serial, owner, name, type, bytes)
		    : EntityDataGet(&g_EntityData, index, serial, owner, name, type, bytes);
	}
};

// bool:entity_data_set(entity, const key[], any:value)
static cell AMX_NATIVE_CALL entity_data_set(AMX *amx, cell *params)
{
	EntityDataKey key;
	return key.Read(amx, params, 3) && key.Set(amx, EntityDataCell, &params[3], sizeof(cell));
}

static cell GetValue(AMX *amx, cell *params, EntityDataType wanted, bool public_only)
{
	EntityDataKey key;
	EntityDataType type;
	size_t bytes;
	const int shift = public_only ? 1 : 0;
	if (!key.Read(amx, params, (wanted == EntityDataCell ? 3 : 4) + shift, 2 + shift))
		return 0;

	AMX *owner = amx;
	if (public_only)
	{
		char filename[256];
		if (!ReadText(amx, params[2], filename, sizeof(filename)) || !filename[0])
			return 0;
		owner = FindEntityDataOwner(filename);
	}

	const void *value = key.Get(owner, &type, &bytes, public_only);
	if (!value || wanted != type)
		return 0;

	if (type == EntityDataString)
	{
		const cell capacity = params[4 + shift];
		if (capacity < 0 || bytes - 1 > static_cast<size_t>(capacity))
			return 0;
		cell *out = GetCells(amx, params[3 + shift], bytes);
		if (!out)
			return 0;
		auto text = static_cast<const unsigned char *>(value);
		for (size_t i = 0; i < bytes; ++i)
			out[i] = text[i];
		return 1;
	}

	const size_t count = bytes / sizeof(cell);
	if (type == EntityDataArray &&
	    (params[4 + shift] < 1 || count > static_cast<size_t>(params[4 + shift])))
		return 0;
	cell *out = GetCells(amx, params[3 + shift], count);
	if (!out)
		return 0;
	memcpy(out, value, bytes);
	return type == EntityDataArray ? static_cast<cell>(count) : 1;
}

static cell AMX_NATIVE_CALL entity_data_get(AMX *amx, cell *params)
{
	return GetValue(amx, params, EntityDataCell, false);
}

// bool:entity_data_set_string(entity, const key[], const value[])
static cell AMX_NATIVE_CALL entity_data_set_string(AMX *amx, cell *params)
{
	EntityDataKey key;
	char value[ENTITY_DATA_STRING_MAX + 1];
	return key.Read(amx, params, 3) && ReadText(amx, params[3], value, sizeof(value)) &&
	       key.Set(amx, EntityDataString, value, strlen(value) + 1);
}

// bool:entity_data_get_string(entity, const key[], output[], maxlen)
static cell AMX_NATIVE_CALL entity_data_get_string(AMX *amx, cell *params)
{
	return GetValue(amx, params, EntityDataString, false);
}

// bool:entity_data_set_array(entity, const key[], const any:values[], count)
static cell AMX_NATIVE_CALL entity_data_set_array(AMX *amx, cell *params)
{
	EntityDataKey key;
	if (!key.Read(amx, params, 4) || params[4] < 1 || params[4] > ENTITY_DATA_CELLS_MAX)
		return 0;

	const cell *value = GetCells(amx, params[3], params[4]);
	return value && key.Set(amx, EntityDataArray, value, params[4] * sizeof(cell));
}

// entity_data_get_array(entity, const key[], any:output[], capacity)
static cell AMX_NATIVE_CALL entity_data_get_array(AMX *amx, cell *params)
{
	return GetValue(amx, params, EntityDataArray, false);
}

// bool:entity_data_exists(entity, const key[])
static cell AMX_NATIVE_CALL entity_data_exists(AMX *amx, cell *params)
{
	EntityDataKey key;
	EntityDataType type;
	size_t bytes;
	return key.Read(amx, params, 2) && key.Get(amx, &type, &bytes);
}

// bool:entity_data_remove(entity, const key[])
static cell AMX_NATIVE_CALL entity_data_remove(AMX *amx, cell *params)
{
	EntityDataKey key;
	return key.Read(amx, params, 2) &&
	       EntityDataRemove(&g_EntityData, key.index, key.serial, amx, key.name);
}

static cell AMX_NATIVE_CALL entity_data_set_visibility(AMX *amx, cell *params)
{
	EntityDataKey key;
	return key.Read(amx, params, 3) && (params[3] == 0 || params[3] == 1) &&
	       EntityDataSetPublic(&g_EntityData, key.index, key.serial, amx, key.name, params[3]);
}

static cell AMX_NATIVE_CALL entity_data_get_public(AMX *amx, cell *params)
{
	return GetValue(amx, params, EntityDataCell, true);
}

static cell AMX_NATIVE_CALL entity_data_get_public_string(AMX *amx, cell *params)
{
	return GetValue(amx, params, EntityDataString, true);
}

static cell AMX_NATIVE_CALL entity_data_get_public_array(AMX *amx, cell *params)
{
	return GetValue(amx, params, EntityDataArray, true);
}

static cell AMX_NATIVE_CALL entity_data_watch_removal(AMX *amx, cell *params)
{
	if (params[0] != 3 * sizeof(cell) || g_LastEntityRemovalToken == INT_MAX)
		return 0;

	int serial;
	char callback[sNAMEMAX + 1];
	if (!ResolveEntity(params[1], &serial, nullptr) ||
	    !ReadText(amx, params[2], callback, sizeof(callback)) || !callback[0])
		return 0;

	auto watch = static_cast<EntityRemovalWatch *>(malloc(sizeof(EntityRemovalWatch)));
	if (!watch)
		return 0;

	int forward = registerSPForwardByName(amx, callback, FP_CELL, FP_CELL, FP_DONE);
	if (forward < 0)
	{
		free(watch);
		return 0;
	}

	watch->owner = amx;
	watch->index = params[1];
	watch->serial = serial;
	watch->forward = forward;
	watch->token = ++g_LastEntityRemovalToken;
	watch->data = params[3];
	watch->next = g_EntityRemovalWatches;
	g_EntityRemovalWatches = watch;
	return watch->token;
}

static cell AMX_NATIVE_CALL entity_data_unwatch_removal(AMX *amx, cell *params)
{
	if (params[0] != sizeof(cell) || params[1] <= 0)
		return 0;

	return CancelWatches(&g_EntityRemovalWatches, amx, params[1]) ||
	       CancelWatches(&g_PendingEntityRemovals, amx, params[1]) ||
	       CancelWatches(&g_ReadyEntityRemovals, amx, params[1]);
}

AMX_NATIVE_INFO g_EntityDataNatives[] =
{
	{"entity_data_set", entity_data_set},
	{"entity_data_get", entity_data_get},
	{"entity_data_set_string", entity_data_set_string},
	{"entity_data_get_string", entity_data_get_string},
	{"entity_data_set_array", entity_data_set_array},
	{"entity_data_get_array", entity_data_get_array},
	{"entity_data_exists", entity_data_exists},
	{"entity_data_remove", entity_data_remove},
	{"entity_data_set_visibility", entity_data_set_visibility},
	{"entity_data_get_public", entity_data_get_public},
	{"entity_data_get_public_string", entity_data_get_public_string},
	{"entity_data_get_public_array", entity_data_get_public_array},
	{"entity_data_watch_removal", entity_data_watch_removal},
	{"entity_data_unwatch_removal", entity_data_unwatch_removal},
	{nullptr, nullptr}
};
