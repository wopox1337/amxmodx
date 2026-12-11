#include "entity_data.h"
#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

static int owner_a, owner_b;
#define CAPACITY 256

typedef struct Fixture
{
	int live[CAPACITY], serial[CAPACITY], checks;
} Fixture;

static int Resolve(int index, int *serial, void *ctx)
{
	Fixture *f = (Fixture *)ctx;
	++f->checks;
	*serial = f->serial[index];
	return f->live[index];
}

static void Expect(EntityDataStore *store, int index, int serial, const void *owner,
                   const char *key, enum EntityDataType want_type, const void *want, size_t want_bytes)
{
	enum EntityDataType type;
	size_t bytes;
	const void *value = EntityDataGet(store, index, serial, owner, key, &type, &bytes);
	if (!want)
	{
		assert(!value);
		return;
	}
	assert(value && type == want_type && bytes == want_bytes);
	assert(memcmp(value, want, bytes) == 0);
}

int main(void)
{
	EntityDataStore store = {0};
	Fixture f = {0};
	int32_t zero = 0, negative = -15;
	int32_t array[] = {0, 0x3f800000, -7, 0};
	char longkey[ENTITY_DATA_KEY_MAX + 2], large[ENTITY_DATA_CELLS_MAX * 4 + 1] = {0};
	int i;

	memset(longkey, 'a', sizeof(longkey));
	longkey[sizeof(longkey) - 1] = '\0';
	EntityDataSweep(&store, Resolve, &f);
	assert(f.checks == 0 && !store.slots);
	assert(!EntityDataSet(&store, CAPACITY, 0, 1, &owner_a, "x", EntityDataCell, &zero, sizeof(zero)));
	assert(!EntityDataSet(&store, CAPACITY, -1, 1, &owner_a, "x", EntityDataCell, &zero, sizeof(zero)));
	assert(!EntityDataSet(&store, CAPACITY, CAPACITY, 1, &owner_a, "x", EntityDataCell, &zero, sizeof(zero)));
	assert(!EntityDataSet(&store, CAPACITY, 1, 1, &owner_a, "", EntityDataCell, &zero, sizeof(zero)));
	assert(!EntityDataSet(&store, CAPACITY, 1, 1, &owner_a, longkey, EntityDataCell, &zero, sizeof(zero)));
	assert(!EntityDataSet(&store, CAPACITY, 1, 1, &owner_a, "x", EntityDataArray, large, sizeof(large)));
	assert(!EntityDataSet(&store, CAPACITY, 1, 1, &owner_a, "x", EntityDataArray, large, 0));
	assert(!store.slots);

	assert(EntityDataSet(&store, CAPACITY, 1, 11, &owner_a, "key", EntityDataCell, &zero, sizeof(zero)));
	assert(EntityDataSet(&store, CAPACITY, 1, 11, &owner_b, "key", EntityDataCell, &negative, sizeof(negative)));
	Expect(&store, 1, 11, &owner_a, "key", EntityDataCell, &zero, sizeof(zero));
	Expect(&store, 1, 11, &owner_a, "Key", EntityDataCell, NULL, 0);
	Expect(&store, 1, 11, &owner_b, "key", EntityDataCell, &negative, sizeof(negative));

	assert(EntityDataSet(&store, CAPACITY, 1, 11, &owner_a, "key", EntityDataString, "", 1));
	Expect(&store, 1, 11, &owner_a, "key", EntityDataString, "", 1);
	assert(EntityDataSet(&store, CAPACITY, 1, 11, &owner_a, "key", EntityDataArray, array, sizeof(array)));
	array[1] = 1234;
	{
		int32_t saved[] = {0, 0x3f800000, -7, 0};
		Expect(&store, 1, 11, &owner_a, "key", EntityDataArray, saved, sizeof(saved));
	}
	longkey[ENTITY_DATA_KEY_MAX] = '\0';
	assert(EntityDataSet(&store, CAPACITY, 1, 11, &owner_a, longkey, EntityDataArray, large, sizeof(large) - 1));
	Expect(&store, 1, 11, &owner_a, longkey, EntityDataArray, large, sizeof(large) - 1);
	assert(EntityDataRemove(&store, 1, 11, &owner_a, longkey));
	assert(!EntityDataRemove(&store, 1, 11, &owner_a, longkey));

	/* Immediate reuse invalidates stale data before the next sweep. */
	Expect(&store, 1, 12, &owner_a, "key", EntityDataArray, NULL, 0);
	assert(!store.active && !store.slots[1]);
	assert(EntityDataSet(&store, CAPACITY, 1, 12, &owner_b, "key", EntityDataCell, &zero, sizeof(zero)));
	assert(EntityDataSet(&store, CAPACITY, 1, 13, &owner_a, "key", EntityDataCell, &negative, sizeof(negative)));
	Expect(&store, 1, 13, &owner_b, "key", EntityDataCell, NULL, 0);
	Expect(&store, 1, 13, &owner_a, "key", EntityDataCell, &negative, sizeof(negative));
	assert(!EntityDataRemove(&store, 1, 14, &owner_a, "key") && !store.slots[1]);

	for (i = 1; i < CAPACITY; ++i)
	{
		assert(EntityDataSet(&store, CAPACITY, i, 9, &owner_a, "x", EntityDataCell, &zero, sizeof(zero)));
		f.live[i] = i % 3 != 0;
		f.serial[i] = i % 3 == 1 ? 9 : 10;
		if (i % 7 == 1)
			assert(EntityDataSet(&store, CAPACITY, i, 9, &owner_b, "x", EntityDataCell, &negative, sizeof(negative)));
	}
	EntityDataSweep(&store, Resolve, &f);
	assert(f.checks == CAPACITY - 1);
	for (i = 1; i < CAPACITY; ++i)
	{
		assert((store.slots[i] != NULL) == (i % 3 == 1));
		Expect(&store, i, 9, &owner_a, "x", EntityDataCell, i % 3 == 1 ? &zero : NULL, sizeof(zero));
	}
	EntityDataForgetOwner(&store, &owner_a);
	for (i = 1; i < CAPACITY; ++i)
		assert((store.slots[i] != NULL) == (i % 3 == 1 && i % 7 == 1));

	f.checks = 0;
	EntityDataSweep(&store, Resolve, &f);
	assert(f.checks == 13);
	for (i = 1; i < CAPACITY; ++i)
	{
		if (i % 3 == 1 && i % 7 == 1)
			Expect(&store, i, 9, &owner_b, "x", EntityDataCell, &negative, sizeof(negative));
		EntityDataForget(&store, i);
	}
	assert(!store.active);
	EntityDataClear(&store);
	EntityDataClear(&store);
	assert(!store.active && !store.capacity && !store.slots);
	assert(EntityDataSet(&store, CAPACITY, 1, 1, &owner_a, "map", EntityDataCell, &zero, sizeof(zero)));
	EntityDataClear(&store);
	Expect(&store, 1, 1, &owner_a, "map", EntityDataCell, NULL, 0);
	puts("entity_data: store tests passed");
	return 0;
}
