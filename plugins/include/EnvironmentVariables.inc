//
// AMX Mod X, based on AMX Mod by Aleksander Naszko ("OLO").
// Copyright (C) The AMX Mod X Development Team.
//
// This software is licensed under the GNU General Public License, version 3 or higher.
// Additional exceptions apply. For full license details, visit:
//     https://alliedmods.net/amxmodx-license
//

#if defined _environment_variables
	#endinput
#endif
#define _environment_variables

#pragma reqlib environmentvariables
#if !defined AMXMODX_NOAUTOLOAD
	#pragma loadlib environmentvariables
#endif

// Kept for source compatibility with the standalone EnvironmentVariables module.
#if !defined EINVAL
	#define EINVAL 22
#endif
#if !defined ENOMEM
	#define ENOMEM 12
#endif

/**
 * Copies a variable from the server process environment to a writable buffer.
 *
 * @note Use EnvironmentVariableExists() to distinguish a missing variable from
 *       an empty value. Windows uses a case-insensitive Unicode environment;
 *       on POSIX names are case-sensitive and values are read as bytes.
 * @param name          Nonempty variable name (no '=')
 * @param buffer        Output string; cleared for missing/invalid names
 * @param buffLength    Maximum content bytes, excluding the terminator (charsmax)
 * @return              Number of bytes copied, 0 if none. An invalid output
 *                      address or length is rejected without a write.
 */
native GetEnvironmentVariable(const name[], buffer[], buffLength);

/**
 * Checks if the server process environment has a readable variable.
 *
 * @param name          Nonempty variable name (no '=')
 * @return              True if present, even if its value is empty
 */
native bool:EnvironmentVariableExists(const name[]);

/**
 * Sets a variable for the running server process only.
 *
 * @note This change is not persisted to service configuration or shell
 *       settings and is not undone on map change. Only run trusted plugins:
 *       any plugin using this module can read and modify process variables.
 * @param name          Nonempty variable name (no '=')
 * @param value         Value; an empty string sets an empty value, not deletion
 * @param overwrite     False preserves an existing value, including empty
 * @param _error        Receives 0 on success or an errno-style error value
 * @return              0 on success, -1 on failure
 */
native SetEnvironmentVariable(const name[], const value[], bool:overwrite, &_error = 0);

/**
 * Removes a variable from the running server process environment only.
 *
 * @param name          Nonempty variable name (no '=')
 * @param _error        Receives 0 on success or an errno-style error value
 * @return              0 on success (including a missing variable), -1 on failure
 */
native UnSetEnvironmentVariable(const name[], &_error = 0);
