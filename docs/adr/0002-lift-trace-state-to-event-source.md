# Lifting Trace State from otter-trace to Event Source

Lift state out of `otter-trace` so `otter-trace` is re-entrant and state-free, with state owned and managed as an explicit handle by the event source layer (`otter-task-graph`).

## Context & Problem Statement

Otter's architectural principles state:
1. *The user should not have to be concerned with the details of tracing, but should instead be free to think in the abstract terms of Otter's event model.*
2. *The management of state should be lifted out of Otter as far as possible, leaving it up to the application being traced to manage state through the use of opaque types.*
3. *Abstractions should be as closed as reasonably possible.*

Currently, state is scattered across global variables in `src/otter-trace` (`trace_state_t state` holding `OTF2_Archive*`, `OTF2_GlobalDefWriter*`, and `string_registry*`) as well as static ID and reference generators (`unique_id`, `get_unique_str_ref`, `get_unique_uint64_ref`). In addition, `src/otter-task-graph` maintains disparate file-scope static variables (`root_task`, `phase_task`, `task_manager`, `thread_queue`, `opt`).

Because `otter-task-graph` annotations can appear across multiple translation units without explicit thread lifecycle hooks from user runtimes, application code relies on automatic thread-local initialization (`get_thread_data()`). Passing a trace state handle through every user-facing API call across multiple translation units would break ergonomic usage and leak internal runtime details.

## Decision

1. **`otter-trace` is state-free**:
   - `trace_state_t` becomes an opaque type allocated via `trace_initialise(otter_opt_t *opt)` and freed via `trace_finalise(trace_state_t *state)`.
   - All static global variables in `otter-trace` are eliminated.
   - All monotonic counters (task IDs, reference IDs, string registry, definition writers) are embedded within `trace_state_t`.
   - `trace_location_def_t` holds a back-pointer to its associated `trace_state_t` so event writing and local string interning do not require additional state parameters on hot paths.

2. **`otter-task-graph` owns the active trace state**:
   - A consolidated state container (`struct otter_task_graph_state g_otter_state`) in `otter-task-graph.c` holds:
     - `trace_state_t *trace_state`
     - `otter_opt_t opt`
     - `otter_task_context *root_task`
     - `otter_task_context *phase_task`
     - `trace_task_manager_t *task_manager` & its mutex
     - `struct thread_data_queue thread_queue` & its mutex
   - The user-facing C/C++/Fortran APIs (`otterTraceInitialise`, `otterTaskStart`, `otterTaskPopLabel`, `otterPhaseBegin`, etc.) retain their current ergonomic signatures across multiple translation units.
   - `get_thread_data()` in `otter-task-graph.c` acquires `g_otter_state.trace_state` when creating new thread-local data via `new_thread_data(g_otter_state.trace_state, otter_thread_worker)`.

3. **`otter-ompt` is deferred**:
   - Refactoring is scoped to `otter-trace` and `otter-task-graph`. `otter-ompt` will be rebuilt atop the refactored `otter-task-graph` in a subsequent phase.

## Consequences & Invariants

- **Consecutive & isolated tracing sessions**: Eliminating static counters and archive globals ensures that multiple test traces or consecutive runs within a single process do not share stale ID counters or dangling references.
- **Strict layer separation**: `otter-trace` does not depend on any higher-level global state, allowing it to be tested and consumed independently as a pure trace-recording engine.
- **Preserved user API**: Application-level annotations across arbitrary translation units do not require manual passing of state handles or custom macro plumbing.
