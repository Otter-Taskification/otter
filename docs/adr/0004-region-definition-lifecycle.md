# Region Definition Interface and Two-Phase Lifecycle

Define an OTF2-free **Region Definition** interface in `otter-trace` where `otter-trace` owns unique `OTF2_RegionRef` allocation and OTF2 serialisation, while `otter-task-graph` owns static region storage via a single custom ELF section and drives a two-phase startup/finalisation lifecycle.

## Context

Following [ADR-0002](./0002-lift-trace-state-to-event-source.md) (state-free `otter-trace`), [ADR-0003](./0003-lift-task-and-thread-context.md) (lifting Task Context and Thread Context out of `otter-trace` with zero upward dependency on `api/otter-task-graph/`), and removal of legacy OMPT region code, Otter needs a clean mechanism to record OTF2 `Region` global definitions for annotated application code.

In Otter's domain, a **Region** is a continuous span of annotated application code (task, loop body, function body, etc.), represented concretely by a **Region Definition** encapsulating the metadata needed to identify it in a trace (`OTF2_GlobalDefWriter_WriteRegion`).

## Decision

1. **Strict layer boundary & OTF2-free `otter-trace` interface (`trace-region.h`)**:
   - `otter-trace` has no knowledge of custom ELF sections (an implementation detail of `otter-task-graph`) and no dependency on `api/otter-task-graph/`.
   - `otter-trace` owns unique `OTF2_RegionRef` allocation via `trace_get_unique_region_ref(trace_state_t *state)`, backed by an atomic per-session `uint32_t` counter in `trace_state_t.ref_generators` starting at `0`. Unlike task IDs (lifted to `otter-task-graph` in ADR-0003 as application-level `uint64_t` attributes), region IDs are OTF2 global definition references (`OTF2_RegionRef`) parallel to `OTF2_StringRef` and `OTF2_LocationRef`; allocating them in `otter-trace` guarantees 1:1 correspondence with OTF2 region definitions.
   - `otter-trace` internally uses `bool trace_write_region_definition(trace_state_t *state, const trace_region_def_t *def)` taking a scalar-only value struct (`ref`, `name`, `canonical_name`, `description`, `source_file`, `start_line`, `end_line`). Role, paradigm, and flags use internal OTF2 defaults (`OTF2_REGION_ROLE_CODE`, `OTF2_PARADIGM_USER`, `OTF2_REGION_FLAG_NONE`) as placeholders until region classification is needed. An array of these structs is passed to `trace_finalise()` and `otter-trace` manages the correct ordering of definitions within the trace.

2. **Minimal static `otter_region_def_t` & string interning at finalisation**:
   - Static `otter_region_def_t` structs stay minimal with 5 flat fields (`file`, `func`, `start_line`, `end_line`, `id`), avoiding an intermediate source-line wrapper (no dead `end.file`/`end.func` fields) while keeping `end_line` on `otter_region_def_t` so each **Region Definition** is self-contained (usable without static end tags for future dynamically created regions such as `otter-ompt`). Custom `name`/`description` and cached `*_ref` fields are deferred until user-facing region macros or event recording actually require them.
   - `OTTER_REGION_UNDEFINED` (`UINT32_MAX` in internal common types, mirrored as `OTTER_REGION_ID_UNDEFINED` in the user-facing header) is distinct from valid region ID `0`. Existing `OTTER_STRING_UNDEFINED` (`0`, matching OTF2 string ref `0` = `""`) remains unchanged; `get_string_ref()` returns `OTTER_STRING_UNDEFINED` (`0`) for `NULL` or `""` to avoid crashing the string registry or creating duplicate empty strings.
   - `otter-task-graph` converts raw strings via `get_string_ref()` during `otterTraceFinalise()` (`func` for both `name` and `canonical_name`, `"application code"` for `description`, `file` for `source_file`), keeping `trace_region_def_t` purely scalar across the boundary.

3. **Single custom ELF section via end-tag registration**:
   - At the start of an annotated region, user code declares `static otter_region_def_t` with compile-time `file`, `func`, `start_line`, and `id = OTTER_REGION_ID_UNDEFINED` (no ELF section entry).
   - At the end of the region, user code declares `static const otter_region_tag_t` holding `{ .rgn = &rgn, .end_line = __LINE__ }` and places a pointer to it into a single custom ELF section (`otter_region_def_tags`).
   - A missing start annotation is caught at compile time (undeclared identifier); a missing end annotation omits the region from the section. Otter assumes annotations are semantically valid and traverses every registered region in a single pass.

4. **Two-phase startup/finalisation lifecycle & OTF2 definition write order**:
   - **Startup (`otterTraceInitialise`)**: single pass over `otter_region_def_tags` populates `rgn->end_line` and allocates `rgn->id` via `trace_get_unique_region_ref()`.
   - **Finalisation (`otterTraceFinalise`)**: a loop over `otter_region_def_tags` before `trace_finalise()` interns the region's strings via `get_string_ref()`, and another loop resets `rgn->id` to `OTTER_REGION_ID_UNDEFINED` so stale IDs cannot leak across consecutive in-process sessions ([ADR-0001](./0001-in-process-trace-testing.md)). These loops are separate so their effects are not coupled in a single callback which both interns strings *and* resets state.
   - Deferring writes until finalisation allows future code (including a rebuilt `otter-ompt`) to discover and register dynamic regions at runtime using the same write path.
   - `trace_finalise()` requires an array of `trace_region_def_t` and manages writing the interned string definitions (in `trace_state_t`) strictly before the region definitions in order to maintain the proper order of definitions in the trace.
   - It is later work to improve the `otter-trace` interface to allow region definitions to be registered with `trace_state_t` so that they can be cached at runtime and batch-written at finalisation.

## Considered Options

- **Two ELF sections (`otter_region_def_ptrs` and `otter_region_def_end_ptrs`)**: Rejected because it requires two traversal passes and introduces count-mismatch states between start declarations and end tags.
- **Caching `*_ref` string references and custom `name`/`description` fields on `otter_region_def_t` now**: Deferred as premature before events or user-facing region macros consume them; adding `name`/`description` or cached `file_ref`/`func_ref` later is a localised extension.
- **Splitting `OTTER_STRING_UNDEFINED` into `OTTER_STRING_EMPTY` (`0`) vs `OTTER_STRING_UNDEFINED` (`UINT32_MAX`)**: Deferred to avoid unrelated churn in `task-context` when no consumer distinguishes uninitialised vs empty string refs.
- **Writing static region definitions immediately at startup**: Rejected because deferring writes to finalisation provides a single unified path for both static regions and future dynamically discovered regions (e.g. `otter-ompt`).
- **Writing strings immediately on insertion (or flushing strings before regions)**: Deferred to preserve current batch string-writing behaviour and keep scope focused.

## Consequences

- `otter-trace` remains stateless, OTF2-encapsulated, and usable by any event source (static or dynamic regions, future `otter-ompt`).
- Installed user header `otter-task-graph.h` defines clean, minimal `otter_`-prefixed region types without leaking internal `include/public/` headers or `<otf2/...>`.
- Static Region Definitions reset cleanly between consecutive in-process sessions without leaking stale IDs.
- Consumers and tests reading OTF2 global definitions should collect all global definitions before resolving string references from `Region` records while batch string flushing remains after region writes.
