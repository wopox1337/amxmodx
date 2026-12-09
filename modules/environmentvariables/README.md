# Environment Variables

A standard AMX Mod X module for the environment of the running server process.
`#include <amxmodx>` provides the API declarations. No separate include is
required. AMXX autoloads the module when a plugin actually uses a native;
plugins that do not use it have no dependency. If autoloading is disabled,
add `environmentvariables` to `addons/amxmodx/configs/modules.ini`. No ReAPI,
Metamod hooks, or Pawn helper plugin is required.

This module uses the AMXX module SDK and a small native C backend. The native
names follow the AMX Mod X convention. The behavior of get, set, and unset
follows the [standalone EnvironmentVariables module](https://github.com/wopox1337/EnvironmentVariables).
The new `environment_variable_exists()` distinguishes an empty variable
from a missing one.

When migrating from that standalone module, include only `amxmodx`, use these names and recompile
your plugins. Error constants now use the module namespace (`ENVVARS_EINVAL`,
`ENVVARS_ENOMEM`). Do not install both module binaries.

| Standalone native | AMX Mod X native |
| --- | --- |
| `GetEnvironmentVariable` | `get_environment_variable` |
| `SetEnvironmentVariable` | `set_environment_variable` |
| `UnSetEnvironmentVariable` | `unset_environment_variable` |


## Check API availability

- At compile time, check `defined ENVVARS_API_VERSION`, then compare the value
  with the minimum version your plugin needs (initially 1). On a stock SDK
  without this API, the macro is undefined and optional code can be omitted.
- On the server, `envvars_api_version()` reports the version of the loaded
  module. The compiler constant cannot tell you whether the server is using
  the same build. `environment_variable_exists()` checks a variable, not
  the module.
- A required module is still the default. For an optional dependency, put
  `#define AMXX_ENVVARS_OPTIONAL` before the include. Optional mode does not
  autoload the module; list `environmentvariables` in `modules.ini` on
  servers that should use the feature.

See the [optional plugin test](../../plugins/testsuite/environmentvariables_optional_test.sma).
It detects missing natives through `set_native_filter()` in `plugin_natives()`,
then checks the runtime version without calling any unresolved native. If your
plugin already has a native filter, combine the checks in that filter. Add
each optional native your plugin actually imports to the exact-name check,
and leave unrelated missing natives and attempted calls (`trap != 0`) as
errors. Do not treat `LibraryExists()` alone as proof that the API exists;
an older binary may advertise the same library name.

## Why a native module?

AMXX plugins usually read settings from files under the mod directory or from
ConVars. That works for gameplay settings. For deployment settings such as a
database endpoint, metrics target, or installation name, the server launcher
often already knows the right values. This module lets Pawn read that same
process environment directly.

You can ship one server image and one set of compiled plugins, then point
development and production at different services at startup. There is no need
to rebuild the image, edit the Pawn source, or keep a different plugin config
for each instance. This works with Docker, a systemd unit, a shell script, or a
hosting panel that can set the environment of the server process.

If a plugin already exposes a suitable ConVar, passing it on the command line
or using `+exec` with a mounted config is a valid alternative. The module
is useful when the deployment already provides process-wide settings, or
when you do not want to expose a setting as a ConVar. The environment is
not inherently private; use the credential-file pattern below for secrets.

## Docker Compose

Add non-secret configuration to the existing HLDS service. For credentials,
mount a Compose secret and pass its **file path**, not its value, in the
environment:

```yaml
services:
  hlds:
    # Keep the existing image, command and volumes here.
    environment:
      AMXX_MYPLUGIN_DB_HOST: db
      AMXX_MYPLUGIN_DB_PASSWORD_FILE: /run/secrets/amxx_db_password
    secrets:
      - amxx_db_password
secrets:
  amxx_db_password:
    file: ./secrets/amxx-db-password
```

This is a fragment to merge into your existing Compose file. Keep the secret
source file outside version control and readable only by the intended
operators. Container environment variables are not a secret store: their
values can appear in Docker inspection or diagnostic output. The `_FILE`
suffix is a convention, not a feature of this module: the consuming plugin
must explicitly read the mounted file, or use a database client that does so.

## systemd and standalone HLDS

- **systemd:** Set non-secret values with `Environment=` or a service-specific
  `EnvironmentFile=`. For secrets, use `LoadCredential=`; the plugin can read
  `CREDENTIALS_DIRECTORY` and open the expected credential file there.
- **Shell or a hosting panel:** Set non-secret variables before starting HLDS.
  For example, `AMXX_MYPLUGIN_DB_HOST=127.0.0.1 ./hlds_run -game cstrike`.
  Variables have to be part of the launcher process's environment, not just
  local shell variables. For credentials, prefer a protected file and pass
  its path (where the hosting setup supports it).

Restart the server process after changing launcher configuration. In Compose,
recreate the container for changed environment settings. A map change does
not reload the environment of an existing process.

## Read and validate a setting in Pawn

```pawn
#include <amxmodx>

public plugin_init()
{
    new host[256];
    new length = get_environment_variable("AMXX_MYPLUGIN_DB_HOST",
        host, charsmax(host));
    if (!length || length >= charsmax(host) - 3)
    {
        set_fail_state("AMXX_MYPLUGIN_DB_HOST is missing, empty, or too long");
        return;
    }

    // Validate the host as needed, then pass it to the database client.
}
```

The example requires a nonempty endpoint and conservatively rejects a result
close to the buffer limit. The native returns bytes written, not the
untruncated source size. Truncation does not split valid UTF-8 characters.

See [Compose secrets](https://docs.docker.com/compose/how-tos/use-secrets/) and
[systemd.exec](https://www.freedesktop.org/software/systemd/man/latest/systemd.exec.html#Credentials)
for the launcher-specific behavior.

## Scope and trust

- Reads and writes apply to the server process only. A map change does not
  undo a write; a process restart reloads the launcher's environment. Changes
  do not update a shell, container configuration, or other running process.
  Later child processes can inherit the modified environment.
- There is **no per-plugin permission boundary** for this module. Any loaded
  Pawn plugin can read and modify these variables. Only run trusted plugins,
  scope the service's environment to the credentials it actually needs,
  and avoid changing reserved runtime variables such as `PATH`.
- On Windows the module operates on the OS process environment via Unicode
  APIs. Other components relying on a separate CRT environment snapshot can
  observe an older value. Names are case-insensitive on Windows and
  case-sensitive on POSIX. On POSIX, read/write access is not synchronized
  with native extensions changing the environment on other threads.
- An empty string is a present value; call `unset_environment_variable` to
  delete it. With `overwrite = false`, a present empty value is preserved too.
