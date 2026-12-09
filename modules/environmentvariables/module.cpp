// vim: set ts=4 sw=4 tw=99 noet:
//
// AMX Mod X, based on AMX Mod by Aleksander Naszko ("OLO").
// Copyright (C) The AMX Mod X Development Team.
//
// This software is licensed under the GNU General Public License, version 3 or higher.
// Additional exceptions apply. For full license details, see LICENSE.txt or visit:
//     https://alliedmods.net/amxmodx-license

#include "amxxmodule.h"
#include "env.h"

#include <errno.h>
#include <stdlib.h>

// MF_GetAmxAddr does not validate the address or the accessible span.
static size_t AccessibleCells(AMX *amx, cell offset)
{
	if (offset < 0 || offset >= amx->stp || offset % sizeof(cell))
		return 0;
	if (offset < amx->hea)
		return (amx->hea - offset) / sizeof(cell);
	if (offset >= amx->stk)
		return (amx->stp - offset) / sizeof(cell);
	return 0;
}

static int ReadPawnString(AMX *amx, cell offset, char **output)
{
	const size_t available = AccessibleCells(amx, offset);
	*output = nullptr;
	if (!available)
		return EINVAL;

	const cell *source = MF_GetAmxAddr(amx, offset);
	size_t length = 0;
	while (length < available && source[length])
	{
		if (source[length] < 0 || source[length] > 255)
			return EINVAL;
		++length;
	}
	if (length == available)
		return EINVAL;
	auto result = static_cast<char *>(malloc(length + 1));
	if (!result)
		return ENOMEM;
	for (size_t i = 0; i <= length; ++i)
		result[i] = static_cast<char>(source[i]);
	*output = result;
	return 0;
}

static cell AMX_NATIVE_CALL GetVariable(AMX *amx, cell *params)
{
	if (params[0] != 3 * sizeof(cell) || params[3] < 0 ||
	    static_cast<size_t>(params[3]) >= AccessibleCells(amx, params[2]))
		return 0;

	char *name = nullptr, *value = nullptr;
	if (!ReadPawnString(amx, params[1], &name))
		EnvGet(name, &value);
	free(name);

	cell *buffer = MF_GetAmxAddr(amx, params[2]);
	const size_t length = value ? EnvPrefixLength(value, params[3]) : 0;
	for (size_t i = 0; i < length; ++i)
		buffer[i] = static_cast<unsigned char>(value[i]);
	buffer[length] = 0;
	free(value);
	return static_cast<cell>(length);
}

static cell AMX_NATIVE_CALL VariableExists(AMX *amx, cell *params)
{
	if (params[0] != sizeof(cell))
		return 0;
	char *name = nullptr, *value = nullptr;
	bool exists = !ReadPawnString(amx, params[1], &name) && !EnvGet(name, &value) && value;
	free(value);
	free(name);
	return exists;
}

static cell AMX_NATIVE_CALL SetVariable(AMX *amx, cell *params)
{
	if (params[0] != 4 * sizeof(cell) || !AccessibleCells(amx, params[4]))
		return -1;
	char *name = nullptr, *value = nullptr;
	int error = ReadPawnString(amx, params[1], &name);
	if (!error)
		error = ReadPawnString(amx, params[2], &value);
	if (!error)
		error = EnvSet(name, value, params[3]);
	free(value);
	free(name);
	*MF_GetAmxAddr(amx, params[4]) = error;
	return error ? -1 : 0;
}

static cell AMX_NATIVE_CALL UnsetVariable(AMX *amx, cell *params)
{
	if (params[0] != 2 * sizeof(cell) || !AccessibleCells(amx, params[2]))
		return -1;
	char *name = nullptr;
	int error = ReadPawnString(amx, params[1], &name);
	if (!error)
		error = EnvUnset(name);
	free(name);
	*MF_GetAmxAddr(amx, params[2]) = error;
	return error ? -1 : 0;
}

// native envvars_api_version();
static cell AMX_NATIVE_CALL GetAPIVersion(AMX *amx, cell *params)
{
	return 1;
}

static AMX_NATIVE_INFO EnvironmentNatives[] =
{
	{ "envvars_api_version",          GetAPIVersion },
	{ "get_environment_variable",    GetVariable },
	{ "environment_variable_exists", VariableExists },
	{ "set_environment_variable",    SetVariable },
	{ "unset_environment_variable",  UnsetVariable },
	{ nullptr,                      nullptr }
};

void OnAmxxAttach()
{
	MF_AddNatives(EnvironmentNatives);
}
