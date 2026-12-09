// vim: set ts=4 sw=4 tw=99 noet:
//
// AMX Mod X, based on AMX Mod by Aleksander Naszko ("OLO").
// Copyright (C) The AMX Mod X Development Team.
//
// This software is licensed under the GNU General Public License, version 3 or higher.
// Additional exceptions apply. For full license details, see LICENSE.txt or visit:
//     https://alliedmods.net/amxmodx-license

#ifndef AMXX_ENVIRONMENT_VARIABLES_H
#define AMXX_ENVIRONMENT_VARIABLES_H

#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Returns zero for both an empty value and an absent variable. On success
 * *value is an owned, NUL-terminated value or NULL if the name is absent. */
int EnvGet(const char *name, char **value);
int EnvSet(const char *name, const char *value, int overwrite);
int EnvUnset(const char *name);

/* Byte length of the prefix to copy, without splitting a UTF-8 character. */
size_t EnvPrefixLength(const char *value, size_t maxlen);

#ifdef __cplusplus
}
#endif

#endif
