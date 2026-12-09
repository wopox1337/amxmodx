// vim: set ts=4 sw=4 tw=99 noet:
//
// AMX Mod X, based on AMX Mod by Aleksander Naszko ("OLO").
// Copyright (C) The AMX Mod X Development Team.
//
// This software is licensed under the GNU General Public License, version 3 or higher.
// Additional exceptions apply. For full license details, see LICENSE.txt or visit:
//     https://alliedmods.net/amxmodx-license

#if defined _environment_variables
	#endinput
#endif
#define _environment_variables

// amxmodx.inc includes these declarations. Add the dependency only for
// plugins that actually import an environment variable native.
#if !defined AMXMODX_NOAUTOLOAD
	#pragma library environmentvariables
#endif

// A subset of the portable errno values exposed by this API.
#define ENVVARS_EINVAL 22
#define ENVVARS_ENOMEM 12

/**
 * Copies a variable from the server process environment to a writable buffer.
 *
 * @note Use environment_variable_exists() to distinguish a missing variable from
 *       an empty value. Windows uses a case-insensitive Unicode environment;
 *       on POSIX names are case-sensitive and values are read as bytes.
 * @note The result is truncated to fit. Truncation does not split a valid
 *       UTF-8 character, and the return value is not the source length.
 * @note On supported POSIX systems, privileged executions may hide values.
 *
 * @param name          Nonempty variable name (no '=')
 * @param buffer        Writable unpacked string buffer. Receives an empty
 *                      string if the variable is missing, invalid or unreadable.
 * @param buffLength    Maximum content bytes, excluding the terminator (charsmax).
 *                      Zero is valid and writes only the terminator.
 *
 * @return              Number of bytes copied, 0 if none. An invalid output
 *                      address or length is rejected without a write.
 */
native get_environment_variable(const name[], buffer[], buffLength);

/**
 * Checks if the server process environment has a readable variable.
 *
 * @param name          Nonempty variable name (no '=')
 *
 * @return              True if readable and present, even if its value is empty.
 *                      False if missing, invalid or unreadable.
 */
native bool:environment_variable_exists(const name[]);

/**
 * Sets a variable for the running server process only.
 *
 * @note This change is not persisted to service configuration or shell
 *       settings and is not undone on map change. Only run trusted plugins:
 *       any plugin using this module can read and modify process variables.
 * @param name          Nonempty variable name (no '=')
 * @param value         Value; an empty string sets an empty value, not deletion
 * @param overwrite     False preserves an existing value, including empty.
 *                      Keeping that value is considered success.
 * @param _error        Optional output; receives 0 on success or a positive
 *                      errno-style value on failure (not a Windows error code).
 *
 * @return              0 on success, -1 on failure
 */
native set_environment_variable(const name[], const value[], bool:overwrite, &_error = 0);

/**
 * Removes a variable from the running server process environment only.
 *
 * @param name          Nonempty variable name (no '=')
 * @param _error        Optional output; receives 0 on success or a positive
 *                      errno-style value on failure (not a Windows error code).
 *
 * @return              0 on success (including a missing variable), -1 on failure
 */
native unset_environment_variable(const name[], &_error = 0);
