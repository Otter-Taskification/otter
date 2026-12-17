---
name: get-otf2
description: Download, compile and install a project-local copy of OTF2. Use when asked to get OTF2, fetch dependencies, or build the project.
---

## Useful Facts

- The recommended default installation location is `build-otf2/`.

## Skill Workflow

1. List the available OTF2 versions with `scripts/get-otf2.sh --list`. The default is `2.3`.

2. Confirm the OTF2 version: if the user already specified a version, check it against `--list`; otherwise ask them which version to use. If a requested version is not listed, STOP and ask the user directly which listed version they want instead.

3. Confirm the install location: default to `build-otf2/` unless the user already specified a path. If the user asks to install outside the project root, STOP and recommend installing manually via their system package manager, a modulefile, or calling `scripts/get-otf2.sh` directly; proceed only if the user insists.

4. Download, compile, and install with `scripts/get-otf2.sh --install <version> <install-path>` (add `--debug` for a debug static build installed to `<install-path>/<version>-debug`).

## Available scripts

- **<project root>/scripts/get-otf2.sh**: Downloads and extracts OTF2 source by default; pass `--build` to configure and build, `--install` to build and install inside the project, and `--debug` to build with `--enable-debug` into `<dest-path>/<version>-debug`.

## Notes

If a non-standard configuration of OTF2 is required beyond `--debug`, run `scripts/get-otf2.sh <version>` to fetch and unpack the OTF2 source, then configure, compile, and install OTF2 manually into the project root.
