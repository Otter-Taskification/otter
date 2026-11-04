# In-Process Trace Testing Against Live OTF2 Archives

To verify that Otter writes valid event streams and correct attribute lists, unit tests initialize and finalize live OTF2 archives on disk in temporary directories and read them back via `OTF2_Reader`, rather than mocking OTF2 C API calls.

## Considered Options
- **Mocking the OTF2 C API**: High maintenance burden, fragile against OTF2 interface nuances, and cannot verify whether written traces conform to OTF2 definition and event reader schemas.
- **In-process real archive writing and reading**: Fully exercises Otter's serialization code, global/local definition sequencing, and OTF2 binary file integrity.

## Consequences & Invariants
- **Archive timestamp reset**: Otter tracks a process-global timestamp datum (`trace_archive_timestamp_datum`) that is asserted to be `0` when opening an archive. Test fixtures running multiple archives within the same test binary must reset `trace_archive_timestamp_datum = 0` during fixture setup and teardown.
- **Deferred location definitions**: Location definition records are not flushed to OTF2 definitions during `trace_new_location_definition`, but rather when `trace_destroy_location` is called (or at thread exit). Tests writing events through a dummy location must call `trace_destroy_location` before `trace_finalise` so the location is visible to reader definitions.
- **Transient attribute lifetimes**: In OTF2 reader callbacks, `OTF2_AttributeList` pointers are ephemeral and owned by the reader buffer. Attribute existence and types (`OTF2_AttributeList_GetAttributeByID`) must be asserted or recorded during callback execution.
