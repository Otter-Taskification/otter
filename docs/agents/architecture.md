# High-level Architecture of Otter

Otter is a modular library with several logical components encapsulating and separating different concerns. Each logical component is mapped onto a CMake build target. These are:

1. **`otter-dtype`** (in `src/types`): Implements several types used across Otter (a queue, a stack, a string registry (`string_registry`) and a mapping (`vptr_manager`) of `std::string` to `void*` for registering arbitrary data).
2. **`otter-trace`** (in `src/otter-trace`): Encapsulates Otter's connection to, management of and interaction with an OTF2 archive. Defines some abstractions over Otter and OTF2 types (e.g. `trace_state_t`, `trace_location_def_t`, `otter_task_context` and `thread_data_t` are a few non-exhaustive examples).
3. **`otter-task-graph`** (in `src/otter-task-graph`): Defines the abstract task-graph event model and maps this onto calls into `otter-trace` to record events in a trace. This is the main user-facing component.
4. **`otter-ompt`** (in `src/otter-ompt`): Implements an OpenMP tool for tracing OpenMP events via OTF2. Calls directly into `otter-trace`. This component has suffered some "code rot" and may not be up to date with the rest of the components. It is future work to review this component and refactor it to call into `otter-task-graph` so that both OMPT tracing and direct tracing use the same event model.

The architectural principles of Otter are:

1. The user should not have to be concerned with the details of tracing, but should instead be free to think in the abstract terms of Otter's event model, with Otter encapsulating the implementation details away.
2. The management of state should be lifted out of Otter as far as possible, leaving it up to the application being traced to manage state through the use of opaque types.
3. Abstractions should be as closed as reasonably possible i.e. implementation details should not leak across logical boundaries between components wherever possible, to maintain clear separation of concerns and reduce coupling. Pragmatic exceptions may be allowed to keep code complexity under control.

## Headers

Header files are arranged in the following ways depending on how they are consumed by downstream users/code:

1. **`include/api/<component>/`**: Headers for use by the users of Otter. The main headers are `otter-task-graph-user.h` and `otter-task-graph.h`.
2. **`include/public/`**: Headers which are "internally" public within Otter, but not for use by the users of Otter. Headers here represent internal abstraction surfaces between Otter components.
3. **`src/<component>`**: Headers required within Otter components where one source file depends on another within the same logical component.

## Management of State

The key state that Otter must manage is the OTF2 trace archive (`OTF2_Archive`) and associated types such as per-location event and definition writers (`OTF2_EvtWriter` and `OTF2_DefWriter`) and the archive-scope definition writers (`OTF2_GlobalDefWriter`). This is not an exhaustive list, there are many more OTF2 abstractions involved (and many more still unused). For the exhaustive OTF2 abstractions. see the `otf2/otf2.h` header.

It is ongoing work to identify where "state" is owned within Otter and to lift such state out of library code and into application-level code.

## Leaky Abstractions

Each logical component described above may provide abstractions for its consumers. These abstractions should not leak out of the consuming component wherever possible. For example, abstractions defined by `otter-trace` and consumed by `otter-task-graph` should not leak out of `otter-task-graph` into application-level code. Additionally, `OTF2` abstractions are considered an implementation detail of `otter-trace` and should not leak into consumers of `otter-trace`. Any leaky abstractions which cross multiple component boundaries should be explicitly called out and are targets for future refactoring efforts.
