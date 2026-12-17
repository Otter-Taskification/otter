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

## Unit Testing Trace Events with `OTF2_Reader`

When writing unit tests that record events with Otter and read them back via `OTF2_Reader`, tests must follow a strict lifecycle order:

1. **Location Definitions Must Be Destroyed Between Recording Events And Finalising The Trace**:
   Location definitions (`trace_location_def_t *`) are not committed to OTF2 global definitions when created. You must call `trace_destroy_location(location)` *after* recording events and *before* `trace_finalise()`. Destroying the location writes the location definition to OTF2's global definition writer.
2. **Archive Must Be Finalised Before It Can Be Opened For Reading**:
   Call `trace_finalise()` before attempting to open the trace with `OTF2_Reader_Open(anchor_path)`. OTF2 event files cannot be opened or parsed by `OTF2_Reader` while Otter's archive writers hold open handles.
3. **The OTF2_Reader Needs A Strict Setup Order To Read Events**:
   `OTF2_Reader` requires this exact discovery pipeline to read events:
   - Read global definitions first (`OTF2_Reader_ReadAllGlobalDefinitions`) using a callback to collect all `OTF2_LocationRef` IDs.
   - Select each location: `OTF2_Reader_SelectLocation(reader, loc_ref)`.
   - Open definition & event files (`OTF2_Reader_OpenDefFiles`, `OTF2_Reader_OpenEvtFiles`).
   - Read local definitions (`OTF2_Reader_ReadAllLocalDefinitions`) and close local definition readers.
   - Register global event callbacks on an `OTF2_GlobalEvtReader` and call `OTF2_Reader_ReadAllGlobalEvents`.
4. **Attribte Lists Are Ephemeral**:
   The `OTF2_AttributeList *` passed to OTF2 event reader callbacks is ephemeral and freed once the callback returns. Copy or assert on attributes directly inside the callback, or extract values into a test fixture struct before returning.

## Inspecting Traces and Isolating Output

- **Isolate trace output**: Otter defaults to `OTTER_TRACE_PATH=trace` relative to CWD. Prefix ad-hoc runs with `OTTER_TRACE_PATH=$(mktemp -t -d otter-debug-trace.XXXXXX)` so traces stay out of the workspace.
- **Inspect global definitions**: Verify definition order (e.g., `STRING` definitions preceding `REGION` / `LOCATION` refs) and resolved refs with `<otf2-root>/bin/otf2-print -G <anchor.otf2>`.

