// vim: set ts=4 sw=4 tw=99 noet:
//
// AMX Mod X, based on AMX Mod by Aleksander Naszko ("OLO").
// Copyright (C) The AMX Mod X Development Team.
//
// This software is licensed under the GNU General Public License, version 3 or higher.
// Additional exceptions apply. For full license details, see LICENSE.txt or visit:
//     https://alliedmods.net/amxmodx-license

/* Engine-independent entity data storage for AMX Mod X. */
#include "entity_data.h"
#include <stdlib.h>
#include <string.h>

typedef struct Entry
{
	struct Entry *next;
	const void *owner;
	char key[ENTITY_DATA_KEY_MAX + 1];
	enum EntityDataType type;
	size_t bytes;
	int public_read;
	/* Payload follows the header in the same allocation. */
} Entry;

typedef struct EntityDataSlot
{
	struct EntityDataSlot *next, *prev;
	Entry *entries;
	int index, serial;
} Slot;

static Slot *FindSlot(EntityDataStore *store, int index)
{
	return index > 0 && (size_t)index < store->capacity ? store->slots[index] : NULL;
}

void EntityDataForget(EntityDataStore *store, int index)
{
	Slot *slot = FindSlot(store, index);
	if (!slot)
		return;
	if (slot->prev)
		slot->prev->next = slot->next;
	else
		store->active = slot->next;
	if (slot->next)
		slot->next->prev = slot->prev;
	while (slot->entries)
	{
		Entry *entry = slot->entries;
		slot->entries = entry->next;
		free(entry);
	}
	store->slots[index] = NULL;
	free(slot);
}

static Slot *CurrentSlot(EntityDataStore *store, int index, int serial)
{
	Slot *slot = FindSlot(store, index);
	if (slot && slot->serial != serial)
	{
		EntityDataForget(store, index);
		return NULL;
	}
	return slot;
}

static Entry **FindEntry(Slot *slot, const void *owner, const char *key)
{
	Entry **link = &slot->entries;
	while (*link && ((*link)->owner != owner || strcmp((*link)->key, key)))
		link = &(*link)->next;
	return link;
}

int EntityDataSet(EntityDataStore *store, size_t capacity, int index, int serial,
	const void *owner, const char *key, enum EntityDataType type,
	const void *value, size_t bytes)
{
	Slot *slot;
	Entry *entry, **link;
	size_t keylen = strlen(key);
	if (index <= 0 || (size_t)index >= capacity || !keylen ||
	    keylen > ENTITY_DATA_KEY_MAX || !bytes || bytes > ENTITY_DATA_CELLS_MAX * 4)
		return 0;
	/* Engine capacity is constant for a map. Allocate only on first use. */
	if (!store->slots)
	{
		store->slots = (Slot **)calloc(capacity, sizeof(*store->slots));
		if (!store->slots)
			return 0;
		store->capacity = capacity;
	}
	if ((size_t)index >= store->capacity)
		return 0;

	slot = CurrentSlot(store, index, serial);
	entry = (Entry *)malloc(sizeof(*entry) + bytes);
	if (!entry)
		return 0;
	entry->owner = owner;
	memcpy(entry->key, key, keylen + 1);
	entry->type = type;
	entry->bytes = bytes;
	entry->public_read = 0;
	memcpy(entry + 1, value, bytes);
	if (!slot)
	{
		slot = (Slot *)calloc(1, sizeof(*slot));
		if (!slot)
		{
			free(entry);
			return 0;
		}
		slot->index = index;
		slot->serial = serial;
		slot->next = store->active;
		if (slot->next)
			slot->next->prev = slot;
		store->active = slot;
		store->slots[index] = slot;
	}
	link = FindEntry(slot, owner, key);
	if (*link)
	{
		entry->next = (*link)->next;
		entry->public_read = (*link)->public_read;
		free(*link);
		*link = entry;
	}
	else
	{
		entry->next = slot->entries;
		slot->entries = entry;
	}
	return 1;
}

static const void *GetValue(EntityDataStore *store, int index, int serial,
	const void *owner, const char *key, enum EntityDataType *type,
	size_t *bytes, int require_public)
{
	Slot *slot = CurrentSlot(store, index, serial);
	Entry *entry = slot ? *FindEntry(slot, owner, key) : NULL;
	if (!entry || (require_public && !entry->public_read))
		return NULL;
	*type = entry->type;
	*bytes = entry->bytes;
	return entry + 1;
}

const void *EntityDataGet(EntityDataStore *store, int index, int serial,
	const void *owner, const char *key, enum EntityDataType *type,
	size_t *bytes)
{
	return GetValue(store, index, serial, owner, key, type, bytes, 0);
}

const void *EntityDataGetPublic(EntityDataStore *store, int index, int serial,
	const void *owner, const char *key, enum EntityDataType *type,
	size_t *bytes)
{
	return GetValue(store, index, serial, owner, key, type, bytes, 1);
}

int EntityDataSetPublic(EntityDataStore *store, int index, int serial,
	const void *owner, const char *key, int public_read)
{
	Slot *slot = CurrentSlot(store, index, serial);
	Entry *entry = slot ? *FindEntry(slot, owner, key) : NULL;
	if (!entry)
		return 0;
	entry->public_read = public_read != 0;
	return 1;
}

int EntityDataRemove(EntityDataStore *store, int index, int serial,
	const void *owner, const char *key)
{
	Slot *slot = CurrentSlot(store, index, serial);
	Entry **link, *entry;
	if (!slot)
		return 0;
	link = FindEntry(slot, owner, key);
	entry = *link;
	if (!entry)
		return 0;
	*link = entry->next;
	free(entry);
	if (!slot->entries)
		EntityDataForget(store, index);
	return 1;
}

void EntityDataForgetOwner(EntityDataStore *store, const void *owner)
{
	Slot *slot = store->active;
	while (slot)
	{
		Slot *next = slot->next;
		Entry **link = &slot->entries;
		while (*link)
		{
			Entry *entry = *link;
			if (entry->owner == owner)
			{
				*link = entry->next;
				free(entry);
			}
			else
				link = &entry->next;
		}
		if (!slot->entries)
			EntityDataForget(store, slot->index);
		slot = next;
	}
}

void EntityDataSweep(EntityDataStore *store, EntityDataResolve resolve, void *context)
{
	Slot *slot = store->active;
	while (slot)
	{
		Slot *next = slot->next;
		int serial;
		if (!resolve(slot->index, &serial, context) || serial != slot->serial)
			EntityDataForget(store, slot->index);
		slot = next;
	}
}

void EntityDataClear(EntityDataStore *store)
{
	while (store->active)
		EntityDataForget(store, store->active->index);
	free(store->slots);
	store->slots = NULL;
	store->capacity = 0;
}
