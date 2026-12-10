#include <amxmodx>

public PeerCheck(entity, bool:public_read)
{
	new shared = 99;
	if (public_read)
	{
		if (!entity_data_get_public(entity, "entity_data_test.amxx", "value", shared) || shared != 0
			|| entity_data_get_public(entity, "entity_data_test", "value", shared))
			return 0;
	}
	else if (entity_data_get_public(entity, "entity_data_test.amxx", "value", shared) || shared != 99)
	{
		return 0;
	}

	new value;
	return entity_data_set(entity, "value", 4321)
		&& entity_data_get(entity, "value", value)
		&& value == 4321
		&& entity_data_remove(entity, "value");
}
