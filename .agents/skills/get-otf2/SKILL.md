---
name: get-otf2
description: Download, compile and install a project-local copy of OTF2. Use when asked to get OTF2, fetch dependencies, or build the project.
---

## Useful Facts

- The recommended default installation location is `build-otf2/`.

## Skill Workflow

1. List the available OTF2 versions to use with `get-otf2.sh --list`. The default is 2.3.

2. Explicitly ask the user which OTF2 version they want to use. Pay close attention to the output of `get-otf2.sh --list` and check carefully whether the user's requested version is among them. If it isn't, you must STOP, tell the user, and ask them DIRECTLY which of the listed versions they want instead.

3. Ask the user where they want to install OTF2. If the user asks to install outside the project root, STOP. Strongly recommend that if an out-of-project install is required, it should be done manually through their system's package manager, a modulefile, or by directly calling `get-otf2.sh`. Proceed only if the user insists.

4. Download, compile and install with `get-otf2.sh <version> <install-path>`.

## Available scripts

- **<project root>/scripts/get-otf2.sh**: Downloads, builds and installs OTF2 inside the project.
