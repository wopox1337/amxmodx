#include "amxmodx.h"
#include "entity_data.h"

#include <cassert>
#include <cstdio>

enginefuncs_t g_engfuncs;
globalvars_t *gpGlobals;

static edict_t edicts[16];
static unsigned lookups = 0;
static AMX *public_owner_a, *public_owner_b;

AMX *FindEntityDataOwner(const char *filename)
{
	if (!strcmp(filename, "owner_a.amxx"))
		return public_owner_a;
	if (!strcmp(filename, "owner_b.amxx"))
		return public_owner_b;
	return nullptr;
}

static edict_t *Lookup(int index)
{
	assert(index > 0 && index < 16);
	++lookups;
	return &edicts[index];
}

extern "C" int AMXAPI amx_GetAddr(AMX *vm, cell address, cell **result)
{
	assert(address >= 0 && address < vm->stp && (address < vm->hea || address >= vm->stk));
	*result = reinterpret_cast<cell *>(vm->data + address);
	return AMX_ERR_NONE;
}

struct Plugin
{
	AMX vm;
	cell memory[2304];

	Plugin() : vm{}, memory{}
	{
		vm.data = reinterpret_cast<unsigned char *>(memory);
		vm.hea = 2048 * sizeof(cell);
		vm.stk = 2100 * sizeof(cell);
		vm.stp = sizeof(memory);
	}

	void text(size_t start, const char *value)
	{
		do
			memory[start++] = static_cast<unsigned char>(*value);
		while (*value++);
	}

	cell call(const char *name, cell entity, int argc, cell arg = 0, cell extra = 0, cell last = 0)
	{
		cell params[] = {argc * static_cast<cell>(sizeof(cell)), entity, 0, arg, extra, last};
		for (auto *api = g_EntityDataNatives; api->name; ++api)
			if (!strcmp(name, api->name))
				return api->func(&vm, params);
		assert(false);
		return 0;
	}
};

int main()
{
	globalvars_t globals{};
	gpGlobals = &globals;
	gpGlobals->maxEntities = 16;
	g_engfuncs.pfnPEntityOfEntIndex = Lookup;
	Plugin a, b;
	public_owner_a = &a.vm;
	public_owner_b = &b.vm;
	a.text(0, "test");
	b.text(0, "test");
	const cell output = 64 * sizeof(cell);
	const cell input = 128 * sizeof(cell);
	const cell heap_end = a.vm.hea - sizeof(cell);
	const cell stack_end = a.vm.stp - sizeof(cell);

	assert(!a.call("entity_data_set", 0, 3, 10));
	assert(!a.call("entity_data_set", -1, 3, 10));
	assert(!a.call("entity_data_set", 16, 3, 10));
	assert(lookups == 0);
	assert(!a.call("entity_data_set", 1, 2, 10));
	a.memory[64] = 17;
	assert(!a.call("entity_data_get", 1, 3, output) && a.memory[64] == 17);
	assert(a.call("entity_data_set", 1, 3, 0));
	assert(a.call("entity_data_get", 1, 3, output) && a.memory[64] == 0);
	assert(a.call("entity_data_exists", 1, 2));
	assert(!b.call("entity_data_exists", 1, 2));
	assert(b.call("entity_data_set", 1, 3, 123));
	assert(b.call("entity_data_get", 1, 3, output) && b.memory[64] == 123);
	assert(!a.call("entity_data_get", 1, 3, -1));
	assert(!a.call("entity_data_get", 1, 3, output + 1));
	assert(!a.call("entity_data_get", 1, 3, a.vm.hea));
	assert(a.call("entity_data_get", 1, 3, stack_end));

	a.text(128, "A\xc3\xa9");
	assert(a.call("entity_data_set_string", 1, 3, input));
	a.text(128, "changed");
	a.memory[64] = 999;
	assert(!a.call("entity_data_get", 1, 3, output) && a.memory[64] == 999);
	assert(!a.call("entity_data_get_string", 1, 4, output, 2) && a.memory[64] == 999);
	assert(!a.call("entity_data_get_string", 1, 4, stack_end, 3));
	assert(a.call("entity_data_get_string", 1, 4, output, 3));
	assert(a.memory[64] == 'A' && a.memory[65] == 0xc3 && a.memory[66] == 0xa9 && a.memory[67] == 0);
	a.text(128, "");
	assert(a.call("entity_data_set_string", 1, 3, input));
	assert(a.call("entity_data_get_string", 1, 4, output, 0) && a.memory[64] == 0);
	assert(!a.call("entity_data_get_string", 1, 4, output, -1));

	a.memory[128] = 0;
	a.memory[129] = 0x3f800000;
	a.memory[130] = -9;
	assert(!a.call("entity_data_set_array", 1, 4, input, 0));
	assert(!a.call("entity_data_set_array", 1, 4, input, -1));
	assert(!a.call("entity_data_set_array", 1, 4, input, 1025));
	assert(!a.call("entity_data_set_array", 1, 4, heap_end, 2));
	assert(a.call("entity_data_set_array", 1, 4, input, 3));
	a.memory[129] = 7;
	a.memory[64] = 666;
	a.memory[67] = 777;
	assert(!a.call("entity_data_get_array", 1, 4, output, 2) && a.memory[64] == 666);
	assert(!a.call("entity_data_get_array", 1, 4, stack_end, 3));
	assert(a.call("entity_data_get_array", 1, 4, output, 4) == 3);
	assert(a.memory[64] == 0 && a.memory[65] == 0x3f800000 && a.memory[66] == -9 && a.memory[67] == 777);

	/* Public reads use an exact owner and never change which VM owns writes. */
	b.text(0, "owner_a.amxx");
	b.text(32, "shared");
	a.text(0, "shared");
	const cell key_addr = 32 * sizeof(cell);
	b.memory[64] = 77;
	assert(!a.call("entity_data_set_visibility", 2, 3, 1));
	assert(a.call("entity_data_set", 2, 3, 0));
	assert(!b.call("entity_data_get_public", 2, 4, key_addr, output) && b.memory[64] == 77);
	assert(!a.call("entity_data_set_visibility", 2, 3, 2));
	assert(a.call("entity_data_set_visibility", 2, 3, 1));
	assert(b.call("entity_data_get_public", 2, 4, key_addr, output) && b.memory[64] == 0);
	b.text(0, "owner_a");
	assert(!b.call("entity_data_get_public", 2, 4, key_addr, output));
	b.text(0, "owner_a.amxx");
	assert(!b.call("entity_data_get_public", 2, 4, key_addr, heap_end + sizeof(cell)));
	assert(!b.call("entity_data_get_public", 2, 3, key_addr, output));
	b.text(0, "shared");
	assert(!b.call("entity_data_remove", 2, 2));
	assert(!b.call("entity_data_set_visibility", 2, 3, 0));
	assert(b.call("entity_data_set", 2, 3, 222));
	assert(b.call("entity_data_get", 2, 3, output) && b.memory[64] == 222);
	b.text(0, "owner_a.amxx");
	assert(b.call("entity_data_get_public", 2, 4, key_addr, output) && b.memory[64] == 0);

	/* New payloads keep visibility; public readers receive copies. */
	a.text(128, "");
	assert(a.call("entity_data_set_string", 2, 3, input));
	assert(!b.call("entity_data_get_public", 2, 4, key_addr, output));
	assert(b.call("entity_data_get_public_string", 2, 5, key_addr, output, 0) && b.memory[64] == 0);
	a.memory[128] = -55;
	a.memory[129] = 66;
	assert(a.call("entity_data_set_array", 2, 4, input, 2));
	assert(!b.call("entity_data_get_public_array", 2, 5, key_addr, output, 1) && b.memory[64] == 0);
	assert(b.call("entity_data_get_public_array", 2, 5, key_addr, output, 2) == 2);
	b.memory[64] = 1234;
	assert(b.call("entity_data_get_public_array", 2, 5, key_addr, output, 2) == 2);
	assert(b.memory[64] == -55 && b.memory[65] == 66);
	assert(a.call("entity_data_set_visibility", 2, 3, 0));
	assert(!b.call("entity_data_get_public_array", 2, 5, key_addr, output, 2));
	assert(a.call("entity_data_set_visibility", 2, 3, 1));
	assert(a.call("entity_data_remove", 2, 2));
	assert(a.call("entity_data_set", 2, 3, 11));
	assert(!b.call("entity_data_get_public", 2, 4, key_addr, output));

	assert(a.call("entity_data_set_visibility", 2, 3, 1));
	++edicts[2].serialnumber;
	assert(!b.call("entity_data_get_public", 2, 4, key_addr, output));
	assert(a.call("entity_data_set", 2, 3, 10));
	assert(a.call("entity_data_set_visibility", 2, 3, 1));
	EntityDataPluginUnload(public_owner_a);
	assert(!b.call("entity_data_get_public", 2, 4, key_addr, output));
	b.text(0, "test");

	char key[65];
	memset(key, 'x', sizeof(key) - 1);
	key[64] = '\0';
	a.text(0, key);
	assert(!a.call("entity_data_set", 1, 3, 0));
	key[63] = '\0';
	a.text(0, key);
	assert(a.call("entity_data_set", 1, 3, 0));
	assert(a.call("entity_data_remove", 1, 2));
	assert(!a.call("entity_data_remove", 1, 2));
	a.text(0, "");
	assert(!a.call("entity_data_set", 1, 3, 0));
	a.text(0, "test");

	/* Both VM owners' records go away on immediate edict reincarnation. */
	++edicts[1].serialnumber;
	assert(!a.call("entity_data_exists", 1, 2) && !b.call("entity_data_exists", 1, 2));
	assert(a.call("entity_data_set", 1, 3, 123));
	edicts[1].free = 1;
	assert(!a.call("entity_data_get", 1, 3, output));
	assert(!a.call("entity_data_set", 1, 3, 10));
	edicts[1].free = 0;
	assert(!a.call("entity_data_exists", 1, 2));

	assert(a.call("entity_data_set", 1, 3, 1));
	assert(b.call("entity_data_set", 1, 3, 2));
	EntityDataPluginUnload(&a.vm);
	assert(!a.call("entity_data_exists", 1, 2) && b.call("entity_data_exists", 1, 2));
	EntityDataClientReset(1);
	assert(!b.call("entity_data_exists", 1, 2));
	assert(b.call("entity_data_set", 1, 3, 2));
	edicts[1].free = 1;
	EntityDataFrame();
	edicts[1].free = 0;
	assert(!b.call("entity_data_exists", 1, 2));
	assert(b.call("entity_data_set", 1, 3, 2));
	EntityDataMapEnd();
	assert(!b.call("entity_data_exists", 1, 2));
	EntityDataFrame();
	EntityDataMapEnd();
	puts("entity_data: native adapter tests passed");
}
