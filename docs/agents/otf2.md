# OTF2 Dependency and Definitions

Otter depends directly on the OTF2 (Open Trace Format 2) library.

## Location

The user must provide an installation, usually rooted at `build-otf2/2.3/`. Headers are under `include/otf2/`.

> [!IMPORTANT]
> `build-otf2/` is ignored by git (`.gitignore`). Running `git grep` will not find definitions in this directory. Always use regular `grep -rn` or `find` when inspecting OTF2 headers.

## Key Headers by Concern

- **Types and Constants**: `OTF2_GeneralDefinitions.h`
  - Defines `OTF2_Type` values (e.g. `OTF2_TYPE_UINT64`, `OTF2_TYPE_STRING`, `OTF2_TYPE_INT32`).
- **Attributes**: `OTF2_AttributeList.h`
  - Routines to allocate, delete, populate, and query event attribute lists (e.g. `OTF2_AttributeList_GetAttributeByID`, `OTF2_AttributeList_GetUint64`).
- **Event Writing**: `OTF2_EvtWriter.h`
  - Write routines invoked when recording events into a location's event writer (e.g. `OTF2_EvtWriter_ThreadTaskCreate`).
- **Global Definition Writing**: `OTF2_GlobalDefWriter.h`
  - Routines to write global definitions (strings, system tree nodes, locations, region definitions).
- **Trace Reading & Lifecycle**: `OTF2_Reader.h`
  - Reader management (`OTF2_Reader_Open`, `OTF2_Reader_SetSerialCollectiveCallbacks`, `OTF2_Reader_SelectLocation`, `OTF2_Reader_OpenDefFiles`, `OTF2_Reader_OpenEvtFiles`, `OTF2_Reader_ReadAllGlobalDefinitions`, `OTF2_Reader_ReadAllGlobalEvents`).
- **Reader Callbacks**:
  - `OTF2_GlobalDefReaderCallbacks.h`: Callback function signatures for global definitions (e.g. `OTF2_GlobalDefReaderCallback_Location`).
  - `OTF2_GlobalEvtReaderCallbacks.h`: Callback function signatures for global events (e.g. `OTF2_GlobalEvtReaderCallback_ThreadTaskCreate`).

## Examples & Reference Implementations

Self-contained reference reader programs are available in `share/doc/otf2/examples/` (e.g. `otf2_reader_example.c`). Refer to these examples when setting up the callback and location selection sequences required by `OTF2_Reader`.
