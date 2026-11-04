# Using CMake

The workflow for building Otter is:

1. Configure a preset with `cmake --preset <preset-name>`. Stick to the provided presets unless none fit the needs of the build.
2. Build the preset with `cmake --build --preset <preset-name>`.

The main dependency is OTF2. When configuring a CMake preset, the variable OTF2_ROOT must be the root of an OTF2 installation. If none was given by the user, default to `build-otf2/2.3` if it exists and mention this to the user. Otherwise, ask the user where to find the OTF2 installation. Never assume the install location. Never search for an OTF2 installation unless explicitly asked to.

## Choosing a preset

The provided presets will be suitable for most builds. List them with `cmake --list-presets`, default to 'clang-dev'.

To check the variables a preset defines, use `cmake --preset <preset-name> --log-level=verbose -N`.
