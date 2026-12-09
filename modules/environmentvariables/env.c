// vim: set ts=4 sw=4 tw=99 noet:
//
// AMX Mod X, based on AMX Mod by Aleksander Naszko ("OLO").
// Copyright (C) The AMX Mod X Development Team.
//
// This software is licensed under the GNU General Public License, version 3 or higher.
// Additional exceptions apply. For full license details, see LICENSE.txt or visit:
//     https://alliedmods.net/amxmodx-license

#ifndef _WIN32
# ifndef _GNU_SOURCE
#  define _GNU_SOURCE
# endif
# ifndef _POSIX_C_SOURCE
#  define _POSIX_C_SOURCE 200809L
# endif
# if defined(__APPLE__) && !defined(_DARWIN_C_SOURCE)
#  define _DARWIN_C_SOURCE
# endif
#endif

#include "env.h"

#include <errno.h>
#include <stdlib.h>
#include <string.h>

static int ValidName(const char *name)
{
	return name && *name && !strchr(name, '=');
}

size_t EnvPrefixLength(const char *value, size_t maxlen)
{
	size_t length = strlen(value);
	if (length <= maxlen)
		return length;

	/* The first excluded byte is a continuation if maxlen cuts a character. */
	while (maxlen && ((unsigned char)value[maxlen] & 0xC0) == 0x80)
		--maxlen;
	return maxlen;
}

#ifdef _WIN32

#include <windows.h>
#include <wchar.h>

static int WindowsError(DWORD error)
{
	switch (error)
	{
		case ERROR_NOT_ENOUGH_MEMORY:
		case ERROR_OUTOFMEMORY: return ENOMEM;
		case ERROR_ACCESS_DENIED: return EACCES;
		case ERROR_INSUFFICIENT_BUFFER:
		case ERROR_BUFFER_OVERFLOW: return ERANGE;
		case ERROR_NO_UNICODE_TRANSLATION: return EILSEQ;
		default: return EINVAL;
	}
}

static int ToWide(const char *input, wchar_t **output)
{
	int size = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, input, -1, NULL, 0);
	wchar_t *value;
	if (!size)
		return WindowsError(GetLastError());
	if ((size_t)size > (size_t)-1 / sizeof(wchar_t))
		return ENOMEM;
	value = (wchar_t *)malloc((size_t)size * sizeof(wchar_t));
	if (!value)
		return ENOMEM;
	if (!MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, input, -1, value, size))
	{
		int error = WindowsError(GetLastError());
		free(value);
		return error;
	}
	*output = value;
	return 0;
}

static int FromWide(const wchar_t *input, char **output)
{
	int size = WideCharToMultiByte(CP_UTF8, WC_ERR_INVALID_CHARS, input, -1, NULL, 0, NULL, NULL);
	char *value;
	if (!size)
		return WindowsError(GetLastError());
	value = (char *)malloc((size_t)size);
	if (!value)
		return ENOMEM;
	if (!WideCharToMultiByte(CP_UTF8, WC_ERR_INVALID_CHARS, input, -1, value, size, NULL, NULL))
	{
		int error = WindowsError(GetLastError());
		free(value);
		return error;
	}
	*output = value;
	return 0;
}

/* Probe again if a native thread changes the value between the calls. */
static int GetWide(const wchar_t *name, char **output)
{
	unsigned int attempt;
	for (attempt = 0; attempt < 4; ++attempt)
	{
		DWORD size, written, error;
		wchar_t *value;
		int result;

		SetLastError(ERROR_SUCCESS);
		size = GetEnvironmentVariableW(name, NULL, 0);
		error = GetLastError();
		if (!size && error == ERROR_ENVVAR_NOT_FOUND)
			return 0;
		if (!size && error != ERROR_SUCCESS)
			return WindowsError(error);
		if (!size)
			size = 1;
		if ((size_t)size > (size_t)-1 / sizeof(wchar_t))
			return ENOMEM;
		value = (wchar_t *)malloc((size_t)size * sizeof(wchar_t));
		if (!value)
			return ENOMEM;

		SetLastError(ERROR_SUCCESS);
		written = GetEnvironmentVariableW(name, value, size);
		error = GetLastError();
		if (!written && error != ERROR_SUCCESS)
		{
			free(value);
			return error == ERROR_ENVVAR_NOT_FOUND ? 0 : WindowsError(error);
		}
		if (written >= size)
		{
			free(value);
			continue;
		}
		value[written] = L'\0';
		result = FromWide(value, output);
		free(value);
		return result;
	}
	return EAGAIN;
}

int EnvGet(const char *name, char **value)
{
	wchar_t *key;
	int error;

	*value = NULL;
	if (!ValidName(name))
		return EINVAL;
	error = ToWide(name, &key);
	if (!error)
	{
		error = GetWide(key, value);
		free(key);
	}
	return error;
}

int EnvSet(const char *name, const char *value, int overwrite)
{
	wchar_t *key, *text;
	int error;
	if (!ValidName(name) || !value)
		return EINVAL;
	error = ToWide(name, &key);
	if (error)
		return error;

	if (!overwrite)
	{
		DWORD size, winerror;
		SetLastError(ERROR_SUCCESS);
		size = GetEnvironmentVariableW(key, NULL, 0);
		winerror = GetLastError();
		if (size || winerror == ERROR_SUCCESS)
		{
			free(key);
			return 0;
		}
		if (winerror != ERROR_ENVVAR_NOT_FOUND)
		{
			free(key);
			return WindowsError(winerror);
		}
	}

	error = ToWide(value, &text);
	if (!error)
	{
		if (!SetEnvironmentVariableW(key, text))
			error = WindowsError(GetLastError());
		free(text);
	}
	free(key);
	return error;
}

int EnvUnset(const char *name)
{
	wchar_t *key;
	int error;
	if (!ValidName(name))
		return EINVAL;
	error = ToWide(name, &key);
	if (!error)
	{
		if (!SetEnvironmentVariableW(key, NULL))
		{
			DWORD winerror = GetLastError();
			if (winerror != ERROR_ENVVAR_NOT_FOUND)
				error = WindowsError(winerror);
		}
		free(key);
	}
	return error;
}

#else

# if defined(__APPLE__) || defined(__FreeBSD__) || defined(__OpenBSD__) || defined(__NetBSD__)
#  include <unistd.h>
# endif

int EnvGet(const char *name, char **value)
{
	const char *current;

	*value = NULL;
	if (!ValidName(name))
		return EINVAL;
# if defined(__GLIBC__)
	current = secure_getenv(name);
# elif defined(__APPLE__) || defined(__FreeBSD__) || defined(__OpenBSD__) || defined(__NetBSD__)
	current = issetugid() ? NULL : getenv(name);
# else
	current = getenv(name);
# endif
	if (current && !(*value = strdup(current)))
		return ENOMEM;
	return 0;
}

int EnvSet(const char *name, const char *value, int overwrite)
{
	if (!ValidName(name) || !value)
		return EINVAL;
	return setenv(name, value, overwrite != 0) ? errno : 0;
}

int EnvUnset(const char *name)
{
	if (!ValidName(name))
		return EINVAL;
	return unsetenv(name) ? errno : 0;
}

#endif
