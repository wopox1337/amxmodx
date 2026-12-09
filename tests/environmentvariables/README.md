# EnvironmentVariables tests

- On Linux/macOS, run `tests/environmentvariables/run.sh` to test the C
  backend. You can also set `CFLAGS='-fsanitize=address,undefined -g'` on
  targets with those sanitizers.
- On Windows, run from a Visual Studio Developer Command Prompt at the
  repository root:
  `cl /nologo /W4 /I modules\environmentvariables modules\environmentvariables\env.c tests\environmentvariables\env_test.c /Fe:env_test.exe`,
  then `env_test.exe`. This checks Win32 case-insensitivity, Unicode
  conversion, separate empty/unset values, and OS-level visibility.
- After AMBuild, run `tests/environmentvariables/run_module.sh "$(pwd)/build/packages/base/addons/amxmodx/modules/environmentvariables_amxx_i386.so"`
  on a 32-bit-capable Linux host with multilib. It loads the packaged module,
  negotiates the AMXX SDK interface, and exercises its registered natives
  using a test VM address space. `TEST_RUNNER` can point at an i386 launcher.
- Compile `plugins/testsuite/environmentvariables_test.sma` against the packaged includes, then
  load it with the module on an isolated GoldSrc test server and look for the
  line `ENVIRONMENTVARIABLES_SMOKE: PASS`. It only touches a dedicated
  disposable test variable and cleans up on success or failure.

- Compile `plugins/testsuite/environmentvariables_optional_test.sma` with the
  new include. Load the same plugin with and without the module in
  `modules.ini`: expect `ENVVARS_OPTIONAL: available` and
  `ENVVARS_OPTIONAL: fallback`, respectively. Compile once with the stock
  SDK (without the API) to exercise the compile-time fallback.
- Compile `plugins/testsuite/environmentvariables_unused_test.sma` against
  the new SDK. It includes `amxmodx` but never calls an env native. Load it
  with the module absent and expect `NO_ENV_DEPENDENCY: PASS`: simply
  including `amxmodx` must not create a module dependency.
