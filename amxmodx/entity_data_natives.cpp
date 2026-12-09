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

static EntityDataStore g_EntityData;
static float g_EntityDataNextSweep;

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
	if (g_EntityData.active && gpGlobals->time >= g_EntityDataNextSweep)
	{
		EntityDataSweep(&g_EntityData, ResolveEntity, nullptr);
		g_EntityDataNextSweep = gpGlobals->time + 0.25f;
	}
}

void EntityDataClientReset(int index)
{
	EntityDataForget(&g_EntityData, index);
}

void EntityDataPluginUnload(const void *owner)
{
	EntityDataForgetOwner(&g_EntityData, owner);
}

void EntityDataMapEnd()
{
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

	bool Read(AMX *amx, cell *params, int expected)
	{
		if (params[0] != expected * static_cast<int>(sizeof(cell)))
			return false;
		index = params[1];
		if (!ResolveEntity(index, &serial, nullptr))
		{
			EntityDataForget(&g_EntityData, index);
			return false;
		}
		return ReadText(amx, params[2], name, sizeof(name)) && name[0];
	}

	bool Set(AMX *amx, EntityDataType type, const void *value, size_t bytes) const
	{
		return EntityDataSet(&g_EntityData, gpGlobals->maxEntities, index, serial, amx,
		                     name, type, value, bytes) != 0;
	}

	const void *Get(AMX *amx, EntityDataType *type, size_t *bytes) const
	{
		return EntityDataGet(&g_EntityData, index, serial, amx, name, type, bytes);
	}
};

// bool:entity_data_set(entity, const key[], any:value)
static cell AMX_NATIVE_CALL entity_data_set(AMX *amx, cell *params)
{
	EntityDataKey key;
	return key.Read(amx, params, 3) && key.Set(amx, EntityDataCell, &params[3], sizeof(cell));
}

// bool:entity_data_get(entity, const key[], &any:value)
static cell AMX_NATIVE_CALL entity_data_get(AMX *amx, cell *params)
{
	EntityDataKey key;
	EntityDataType type;
	size_t bytes;
	if (!key.Read(amx, params, 3))
		return 0;

	const void *value = key.Get(amx, &type, &bytes);
	cell *out = GetCells(amx, params[3], 1);
	if (!value || type != EntityDataCell || !out)
		return 0;
	memcpy(out, value, sizeof(cell));
	return 1;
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
	EntityDataKey key;
	EntityDataType type;
	size_t bytes;
	if (!key.Read(amx, params, 4) || params[4] < 0)
		return 0;

	auto value = static_cast<const unsigned char *>(key.Get(amx, &type, &bytes));
	if (!value || type != EntityDataString || bytes - 1 > static_cast<size_t>(params[4]))
		return 0;
	cell *out = GetCells(amx, params[3], bytes);
	if (!out)
		return 0;
	for (size_t i = 0; i < bytes; ++i)
		out[i] = value[i];
	return 1;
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
	EntityDataKey key;
	EntityDataType type;
	size_t bytes;
	if (!key.Read(amx, params, 4) || params[4] < 1)
		return 0;

	const void *value = key.Get(amx, &type, &bytes);
	if (!value || type != EntityDataArray || bytes / sizeof(cell) > static_cast<size_t>(params[4]))
		return 0;
	cell *out = GetCells(amx, params[3], bytes / sizeof(cell));
	if (!out)
		return 0;
	memcpy(out, value, bytes);
	return static_cast<cell>(bytes / sizeof(cell));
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

// native entity_data_api_version();
static cell AMX_NATIVE_CALL EntityDataAPIVersion(AMX *amx, cell *params)
{
	return 1;
}

AMX_NATIVE_INFO g_EntityDataNatives[] =
{
	{"entity_data_api_version", EntityDataAPIVersion},
	{"entity_data_set", entity_data_set},
	{"entity_data_get", entity_data_get},
	{"entity_data_set_string", entity_data_set_string},
	{"entity_data_get_string", entity_data_get_string},
	{"entity_data_set_array", entity_data_set_array},
	{"entity_data_get_array", entity_data_get_array},
	{"entity_data_exists", entity_data_exists},
	{"entity_data_remove", entity_data_remove},
	{nullptr, nullptr}
};
