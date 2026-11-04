---
name: build-otter
description: Build Otter with CMake. Use this when asked to build the project, compile Otter, build or run tests, or when another skill, task or action requires a build of Otter.
---

## Useful Facts

- The available presets can be listed with `cmake --list-presets`. The default is 'clang-dev'.
- The default place to find an OTF2 installation is in `build-otf2/` at the project root.

## Skill Workflow

1. Ask the user which preset they want to build. If they already specified a preset, use that preset instead of asking. Assume a requested preset exists: do not check for the preset first, just build it as-asked. 

2. Look for `otf2.h` in `build-otf2/` to confirm whether OTF2 is available there. If the folder doesn't exist or you can't find `otf2.h` there, ask the user DIRECTLY whether they have a preferred OTF2 installation to use in the build, or if they want you to fetch and install the dependency locally within the project. Never start searching for an OTF2 installation outside the project root, unless the user DIRECTLY asks you to.

3. Configure the preset with `cmake --preset <preset>`. If the user specified an OTF2 installation, add this to the config with `-DOTF2_ROOT=<path>`.

4. Build the preset with `cmake --build --preset <preset>`.

## Gotchas

- When building a preset that includes unit or integration tests, these tests live in `build/<preset-name>/test/[unit|integration]`.
