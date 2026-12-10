// vim: set ts=4 sw=4 tw=99 noet:
//
// AMX Mod X, based on AMX Mod by Aleksander Naszko ("OLO").
// Copyright (C) The AMX Mod X Development Team.
//
// This software is licensed under the GNU General Public License, version 3 or higher.
// Additional exceptions apply. For full license details, see LICENSE.txt or visit:
//     https://alliedmods.net/amxmodx-license

#ifndef AMXX_ENTITY_DATA_H
#define AMXX_ENTITY_DATA_H

#include <stddef.h>

#define ENTITY_DATA_KEY_MAX 63
#define ENTITY_DATA_STRING_MAX 1023
#define ENTITY_DATA_CELLS_MAX 1024

#ifdef __cplusplus
extern "C" {
#endif

enum EntityDataType
{
	EntityDataCell,
	EntityDataString,
	EntityDataArray
};

struct EntityDataSlot;
typedef struct EntityDataStore
{
	struct EntityDataSlot **slots;
	struct EntityDataSlot *active;
	size_t capacity;
} EntityDataStore;

typedef int (*EntityDataResolve)(int index, int *serial, void *context);

int EntityDataSet(EntityDataStore *store, size_t capacity, int index, int serial,
	const void *owner, const char *key, enum EntityDataType type,
	const void *value, size_t bytes);
const void *EntityDataGet(EntityDataStore *store, int index, int serial,
	const void *owner, const char *key, enum EntityDataType *type,
	size_t *bytes);
int EntityDataSetPublic(EntityDataStore *store, int index, int serial,
	const void *owner, const char *key, int public_read);
const void *EntityDataGetPublic(EntityDataStore *store, int index, int serial,
	const void *owner, const char *key, enum EntityDataType *type,
	size_t *bytes);
int EntityDataRemove(EntityDataStore *store, int index, int serial,
	const void *owner, const char *key);
void EntityDataForget(EntityDataStore *store, int index);
void EntityDataForgetOwner(EntityDataStore *store, const void *owner);
void EntityDataSweep(EntityDataStore *store, EntityDataResolve resolve, void *context);
void EntityDataClear(EntityDataStore *store);

#ifdef __cplusplus
}
struct tagAMX;
tagAMX *FindEntityDataOwner(const char *filename);
void EntityDataClientReset(int index);
void EntityDataPluginUnload(const void *owner);
void EntityDataFrame();
void EntityDataMapEnd();
#endif

#endif
