// vim: set ts=4 sw=4 tw=99 noet:
//
// AMX Mod X, based on AMX Mod by Aleksander Naszko ("OLO").
// Copyright (C) The AMX Mod X Development Team.
//
// This software is licensed under the GNU General Public License, version 3 or higher.
// Additional exceptions apply. For full license details, see LICENSE.txt or visit:
//     https://alliedmods.net/amxmodx-license

#define AMXX_ENVVARS_OPTIONAL
#include <amxmodx>

#if defined ENVVARS_API_VERSION
	#if ENVVARS_API_VERSION < 1
		#error Environment Variables API v1 or newer is required
	#endif

	new bool:g_hasEnvironmentVariables = true;

	public plugin_natives()
	{
		set_native_filter("OnMissingNative");
	}

	public OnMissingNative(const name[], index, trap)
	{
		if (!trap && (equal(name, "envvars_api_version") || equal(name, "get_environment_variable")))
		{
			g_hasEnvironmentVariables = false;
			return PLUGIN_HANDLED;
		}

		return PLUGIN_CONTINUE;
	}
#endif

public plugin_init()
{
#if defined ENVVARS_API_VERSION
	if (g_hasEnvironmentVariables && envvars_api_version() >= 1)
	{
		new host[128];
		get_environment_variable("AMXX_OPTIONAL_TEST_HOST", host, charsmax(host));
		server_print("ENVVARS_OPTIONAL: available");
		return;
	}
#endif

	server_print("ENVVARS_OPTIONAL: fallback");
}
