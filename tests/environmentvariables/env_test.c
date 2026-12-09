#include "env.h"

#include <assert.h>
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifdef _WIN32
# include <windows.h>
#endif

static const char name[] = "AMXX_ENV_MODULE_TEST";
static const char unicode[] = "A\xC3\xA9\xE2\x82\xAC\xF0\x9F\x99\x82" "Z";

/* Verify NULL (missing) is distinct from an owned empty string. */
static void expect(const char *key, const char *expected)
{
	char *actual = NULL;
	assert(EnvGet(key, &actual) == 0);
	if (expected)
		assert(actual && !strcmp(expected, actual));
	else
		assert(!actual);
	free(actual);
}

int main(void)
{
	char *bad = NULL;
	char longvalue[8193];
	size_t i;
	const size_t utf8_prefixes[] = {0, 1, 1, 3, 3, 3, 6, 6, 6, 6, 10, 11};

	assert(EnvUnset(name) == 0);
	assert(EnvUnset(name) == 0);
	expect(name, NULL);
	assert(EnvSet(name, "", 0) == 0);
	expect(name, "");
	assert(EnvSet(name, "ignored", 0) == 0);
	expect(name, "");
	assert(EnvSet(name, "alpha=beta", 1) == 0);
	expect(name, "alpha=beta");
	assert(EnvSet(name, "ignored", 0) == 0);
	expect(name, "alpha=beta");

#ifdef _WIN32
	/* Inspect the OS process environment, not this DLL's CRT snapshot. */
	{
		wchar_t buffer[32];
		assert(GetEnvironmentVariableW(L"AMXX_ENV_MODULE_TEST", buffer, 32) == 10);
		assert(!wcscmp(buffer, L"alpha=beta"));
	}
	expect("amxx_env_module_test", "alpha=beta");
	assert(EnvSet(name, "\xC3\x28", 1) == EILSEQ);
	assert(SetEnvironmentVariableW(L"AMXX_ENV_MODULE_TEST", L"\x03BB"));
	expect(name, "\xCE\xBB");
#else
	assert(!strcmp(getenv(name), "alpha=beta"));
	expect("amxx_env_module_test", NULL);
#endif

	assert(EnvSet(name, unicode, 1) == 0);
	expect(name, unicode);
	for (i = 0; i < sizeof(utf8_prefixes) / sizeof(*utf8_prefixes); ++i)
		assert(EnvPrefixLength(unicode, i) == utf8_prefixes[i]);
	assert(EnvPrefixLength(unicode, 100) == strlen(unicode));
	assert(EnvPrefixLength("", 0) == 0);
	assert(EnvSet("AMXX_ENV_MODULE_TEST_\xC3\xA9", "non-ascii key", 1) == 0);
	expect("AMXX_ENV_MODULE_TEST_\xC3\xA9", "non-ascii key");
	assert(EnvUnset("AMXX_ENV_MODULE_TEST_\xC3\xA9") == 0);

	memset(longvalue, 'x', sizeof(longvalue) - 1);
	longvalue[sizeof(longvalue) - 1] = '\0';
	assert(EnvSet(name, longvalue, 1) == 0);
	expect(name, longvalue);
	assert(EnvSet("", "x", 1) == EINVAL);
	assert(EnvSet("foo=bar", "x", 1) == EINVAL);
	assert(EnvSet(name, NULL, 1) == EINVAL);
	assert(EnvUnset("") == EINVAL);
	assert(EnvUnset("foo=bar") == EINVAL);
	assert(EnvGet("", &bad) == EINVAL && !bad);
	assert(EnvGet("foo=bar", &bad) == EINVAL && !bad);
	assert(EnvUnset(name) == 0);
	expect(name, NULL);
	puts("environmentvariables: backend tests passed");
	return 0;
}
