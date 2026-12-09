#include "amxxmodule.h"

#include <assert.h>
#include <dlfcn.h>
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static const AMX_NATIVE_INFO *natives;

static int Register(const AMX_NATIVE_INFO *list)
{
	natives = list;
	return 0;
}

static cell *Address(AMX *vm, cell offset)
{
	assert(offset >= 0 && offset < vm->stp && (offset < vm->hea || offset >= vm->stk));
	return reinterpret_cast<cell *>(vm->data + offset);
}

// The module SDK requests every required callback, even the ones the module
// does not use. Fail loudly if this test unexpectedly calls an unrelated one.
[[noreturn]] static void Unexpected()
{
	fputs("unexpected core callback\n", stderr);
	abort();
}

static void *Request(const char *name)
{
	if (!strcmp(name, "AddNatives"))
		return reinterpret_cast<void *>(&Register);
	if (!strcmp(name, "GetAmxAddr"))
		return reinterpret_cast<void *>(&Address);
	return reinterpret_cast<void *>(&Unexpected);
}

static cell Invoke(const char *name, cell *args)
{
	static cell data[512];
	static AMX vm{};
	vm.data = reinterpret_cast<unsigned char *>(data);
	vm.hea = 256 * sizeof(cell);
	vm.stk = 384 * sizeof(cell);
	vm.stp = sizeof(data);

	if (!strcmp(name, "reset"))
	{
		memset(data, 0, sizeof(data));
		return 0;
	}
	if (!strcmp(name, "poke"))
	{
		data[args[0]] = args[1];
		return 0;
	}
	if (!strcmp(name, "peek"))
		return data[args[0]];
	for (const AMX_NATIVE_INFO *entry = natives; entry->name; ++entry)
		if (!strcmp(name, entry->name))
			return entry->func(&vm, args);
	assert(false);
	return 0;
}

static void Poke(cell index, cell value)
{
	cell args[] = {index, value};
	Invoke("poke", args);
}

static cell Peek(cell index)
{
	cell args[] = {index};
	return Invoke("peek", args);
}

static void Text(cell index, const char *value)
{
	do
		Poke(index++, static_cast<unsigned char>(*value));
	while (*value++);
}

static void ExpectText(cell index, const char *value)
{
	do
		assert(Peek(index++) == static_cast<unsigned char>(*value));
	while (*value++);
}

int main(int argc, char **argv)
{
	assert(argc == 2);
	void *library = dlopen(argv[1], RTLD_NOW | RTLD_LOCAL);
	if (!library)
	{
		fprintf(stderr, "%s\n", dlerror());
		return 1;
	}

	auto query = reinterpret_cast<int (*)(int *, amxx_module_info_s *)>(dlsym(library, "AMXX_Query"));
	auto attach = reinterpret_cast<int (*)(PFN_REQ_FNPTR)>(dlsym(library, "AMXX_Attach"));
	auto detach = reinterpret_cast<int (*)()>(dlsym(library, "AMXX_Detach"));
	assert(query && attach && detach);
	int version = AMXX_INTERFACE_VERSION;
	amxx_module_info_s info{};
	assert(query(&version, &info) == AMXX_OK);
	assert(!strcmp(info.library, "environmentvariables"));
	assert(attach(Request) == AMXX_OK && natives);
	int nativeCount = 0;
	while (natives[nativeCount].name)
		++nativeCount;
	assert(nativeCount == 5);
	cell versionArgs[] = {0};
	assert(Invoke("envvars_api_version", versionArgs) == 1);

	const char *key = "AMXX_ENV_MODULE_ABI_TEST";
	Text(0, key);
	assert(unsetenv(key) == 0);

	const cell width = sizeof(cell);
	cell exists[] = {width, 0};
	cell read[] = {3 * width, 0, 100 * width, 16};
	cell write[] = {4 * width, 0, 50 * width, 1, 200 * width};
	cell clear[] = {2 * width, 0, 200 * width};
	Poke(100, 91);
	assert(!Invoke("environment_variable_exists", exists));
	assert(Invoke("get_environment_variable", read) == 0 && Peek(100) == 0);

	assert(setenv(key, "from-host", 1) == 0);
	assert(Invoke("environment_variable_exists", exists));
	assert(Invoke("get_environment_variable", read) == 9);
	ExpectText(100, "from-host");

	Text(50, "");
	assert(Invoke("set_environment_variable", write) == 0 && Peek(200) == 0);
	assert(Invoke("environment_variable_exists", exists));
	assert(!strcmp(getenv(key), ""));
	assert(Invoke("get_environment_variable", read) == 0 && Peek(100) == 0);

	Text(50, "A\xC3\xA9");
	write[3] = 0;
	assert(Invoke("set_environment_variable", write) == 0 && Peek(200) == 0);
	assert(!strcmp(getenv(key), ""));
	write[3] = 1;
	assert(Invoke("set_environment_variable", write) == 0 && Peek(200) == 0);
	assert(!strcmp(getenv(key), "A\xC3\xA9"));
	read[3] = 2;
	assert(Invoke("get_environment_variable", read) == 1);
	ExpectText(100, "A");
	read[3] = 3;
	assert(Invoke("get_environment_variable", read) == 3);
	ExpectText(100, "A\xC3\xA9");

	// Respect VM memory regions; invalid output doesn't clobber adjacent cells.
	Poke(255, 7);
	read[2] = 255 * width;
	read[3] = 1;
	assert(Invoke("get_environment_variable", read) == 0 && Peek(255) == 7);
	read[3] = 0;
	assert(Invoke("get_environment_variable", read) == 0 && Peek(255) == 0);
	read[2] = 500 * width;
	read[3] = 3;
	assert(Invoke("get_environment_variable", read) == 3);
	ExpectText(500, "A\xC3\xA9");
	read[2] = 100 * width + 1;
	assert(Invoke("get_environment_variable", read) == 0);
	read[2] = 100 * width;
	read[3] = -1;
	assert(Invoke("get_environment_variable", read) == 0);

	Text(0, "a=b");
	assert(Invoke("set_environment_variable", write) == -1 && Peek(200) == EINVAL);
	assert(Invoke("unset_environment_variable", clear) == -1 && Peek(200) == EINVAL);
	read[3] = 10;
	assert(Invoke("get_environment_variable", read) == 0 && Peek(100) == 0);
	assert(!Invoke("environment_variable_exists", exists));

	Text(0, key);
	assert(Invoke("unset_environment_variable", clear) == 0 && Peek(200) == 0);
	assert(Invoke("unset_environment_variable", clear) == 0 && Peek(200) == 0);
	assert(!getenv(key) && !Invoke("environment_variable_exists", exists));
	assert(detach() == AMXX_OK);
	assert(dlclose(library) == 0);
	puts("environmentvariables: compiled module ABI tests passed");
}
