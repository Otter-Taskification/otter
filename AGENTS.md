# Agent Guidelines

## Agent skills

### Issue tracker

Issues and specs live as local markdown files under `.scratch/`. See `docs/agents/issue-tracker.md`.

### Triage labels

Canonical 5-role triage vocabulary defaults (`needs-triage`, `needs-info`, `ready-for-agent`, `ready-for-human`, `wontfix`). See `docs/agents/triage-labels.md`.

### Domain docs

Single-context layout (`GLOSSARY.md` and `docs/adr/` at repo root). See `docs/agents/domain.md`.

### Build instructions

Use the CMake build system, see `docs/agents/cmake-config-and-build.md`.

The main dependency is OTF2. When configuring a CMake preset, the variable OTF2_ROOT must be the root of an OTF2 installation. If none was given by the user, default to `build-otf2/2.3` if it exists and mention this to the user. Otherwise, ask the user where to find the OTF2 installation. Never assume the install location or search for one unless asked to first.
