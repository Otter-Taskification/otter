# Using CMake

The workflow for building Otter is:

1. Configure a preset with `cmake --preset <preset-name>`. Stick to the provided presets unless none fit the needs of the build.
2. Build the preset with `cmake --build --preset <preset-name>`.

## Choosing a preset

The provided presets will be suitable for most builds. List them with `cmake --list-presets`, default to 'clang-dev'.

To check the variables a preset defines, use `cmake --preset <preset-name> --log-level=verbose -N`.
