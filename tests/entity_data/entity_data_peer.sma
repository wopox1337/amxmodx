#include <amxmodx>

public PeerCheck(entity)
{
	if (entity_data_exists(entity, "value"))
		return 0;

	new value;
	return entity_data_set(entity, "value", 4321)
		&& entity_data_get(entity, "value", value)
		&& value == 4321;
}
