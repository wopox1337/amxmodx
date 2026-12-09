#include <amxmodx>
#include <EnvironmentVariables>

public plugin_init()
{
	new const key[] = "AMXX_ENV_MODULE_SMOKE";
	new text[16], error = 99;
	if (UnSetEnvironmentVariable(key) != 0
		|| EnvironmentVariableExists(key)
		|| SetEnvironmentVariable(key, "", true, error) != 0 || error != 0
		|| !EnvironmentVariableExists(key)
		|| GetEnvironmentVariable(key, text, charsmax(text)) != 0
		|| SetEnvironmentVariable(key, "ignored", false) != 0
		|| GetEnvironmentVariable(key, text, charsmax(text)) != 0
		|| SetEnvironmentVariable(key, "hé", true) != 0
		|| GetEnvironmentVariable(key, text, .buffLength = 2) != 1
		|| !equal(text, "h")
		|| GetEnvironmentVariable(key, text, charsmax(text)) != 3
		|| !equal(text, "hé")
		|| SetEnvironmentVariable("a=b", "invalid", true, error) != -1 || error != EINVAL
		|| UnSetEnvironmentVariable(key, error) != 0 || error != 0
		|| EnvironmentVariableExists(key)
		|| GetEnvironmentVariable(key, text, charsmax(text)) != 0 || text[0])
	{
		UnSetEnvironmentVariable(key);
		set_fail_state("environmentvariables smoke: unexpected native result");
		return;
	}
	server_print("ENVIRONMENTVARIABLES_SMOKE: PASS");
}
