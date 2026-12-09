// vim: set ts=4 sw=4 tw=99 noet:
//
// AMX Mod X, based on AMX Mod by Aleksander Naszko ("OLO").
// Copyright (C) The AMX Mod X Development Team.
//
// This software is licensed under the GNU General Public License, version 3 or higher.
// Additional exceptions apply. For full license details, see LICENSE.txt or visit:
//     https://alliedmods.net/amxmodx-license

#include <amxmodx>

#if !defined ENVVARS_API_VERSION
	#error Environment Variables API is required for this test
#endif

public plugin_init()
{
	new const key[] = "AMXX_ENV_MODULE_SMOKE";
	new text[16], error = 99;
	if (envvars_api_version() != ENVVARS_API_VERSION
		|| unset_environment_variable(key) != 0
		|| environment_variable_exists(key)
		|| set_environment_variable(key, "", true, error) != 0 || error != 0
		|| !environment_variable_exists(key)
		|| get_environment_variable(key, text, charsmax(text)) != 0
		|| set_environment_variable(key, "ignored", false) != 0
		|| get_environment_variable(key, text, charsmax(text)) != 0
		|| set_environment_variable(key, "hé", true) != 0
		|| get_environment_variable(key, text, .buffLength = 2) != 1
		|| !equal(text, "h")
		|| get_environment_variable(key, text, charsmax(text)) != 3
		|| !equal(text, "hé")
		|| set_environment_variable("a=b", "invalid", true, error) != -1 || error != ENVVARS_EINVAL
		|| unset_environment_variable(key, error) != 0 || error != 0
		|| environment_variable_exists(key)
		|| get_environment_variable(key, text, charsmax(text)) != 0 || text[0])
	{
		unset_environment_variable(key);
		set_fail_state("environmentvariables smoke: unexpected native result");
		return;
	}
	server_print("ENVIRONMENTVARIABLES_SMOKE: PASS");
}
