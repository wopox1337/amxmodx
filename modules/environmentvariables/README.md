# Environment Variables

A standard AMX Mod X module for the environment of the running server process.
`#include <EnvironmentVariables>` registers a dependency and autoloads the
module. When autoloading is disabled, add `environmentvariables` to
`addons/amxmodx/configs/modules.ini`. No ReAPI, Metamod hooks, or Pawn helper
plugin is required.

The three original native names and status conventions from the [standalone
EnvironmentVariables module](https://github.com/wopox1337/EnvironmentVariables)
are retained. The module replaces that binary; do not install both. The new
`EnvironmentVariableExists()` distinguishes an empty variable from a missing
one. The implementation uses the AMXX module SDK and a small native C backend.

## Read configuration supplied at startup

Set a variable like `AMXX_MYPLUGIN_DB_PASSWORD` in the service or container
configuration that starts the game server. Do not write its value in commands,
ConVars, plugin configs, or server logs. Restart the server to apply changes
made in the service or container configuration.

```pawn
#include <amxmodx>
#include <EnvironmentVariables>

public plugin_init()
{
    new password[256];
    new length = GetEnvironmentVariable("AMXX_MYPLUGIN_DB_PASSWORD",
        password, charsmax(password));
    if (!length || length >= charsmax(password) - 3)
    {
        set_fail_state("Database password missing, empty, or too long");
        return;
    }

    // Pass password to the database client, not to the console or the log.
}
```

The example leaves room for the edge of a four-byte UTF-8 character: a result
of 252 bytes or more could mean the value was truncated, so it rejects it.
The native returns bytes written, not the untruncated source size. Truncation
does not split valid UTF-8 characters.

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
- An empty string is a present value; call `UnSetEnvironmentVariable` to
  delete it. With `overwrite = false`, a present empty value is preserved too.
