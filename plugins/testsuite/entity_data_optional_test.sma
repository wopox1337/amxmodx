#include <amxmodx>

#if defined ENTITY_DATA_API_VERSION
	#if ENTITY_DATA_API_VERSION < 1
		#error Entity Data API v1 or newer is required
	#endif

	new bool:g_hasEntityData = true;

	public plugin_natives()
	{
		set_native_filter("OnMissingNative");
	}

	public OnMissingNative(const name[], index, trap)
	{
		if (!trap && (equal(name, "entity_data_api_version") || equal(name, "entity_data_exists")))
		{
			g_hasEntityData = false;
			return PLUGIN_HANDLED;
		}

		return PLUGIN_CONTINUE;
	}

	public client_putinserver(id)
	{
		if (g_hasEntityData && entity_data_api_version() >= 1)
			server_print("Entity Data: ready=%d", entity_data_exists(id, "ready"));
	}
#endif

public plugin_init()
{
#if defined ENTITY_DATA_API_VERSION
	if (g_hasEntityData && entity_data_api_version() >= 1)
	{
		server_print("ENTITY_DATA_OPTIONAL: available");
		return;
	}
#endif

	server_print("ENTITY_DATA_OPTIONAL: fallback");
}
