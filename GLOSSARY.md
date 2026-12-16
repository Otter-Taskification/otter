# Otter

A tool to facilitate data-driven parallelisation of serial code with OpenMP and task graphs.

## Language

**Task Context**:
A logical task instance tracked in the task graph, representing a unit of work with a unique identity and optional label.
_Avoid_: Task data, task object, task descriptor

**Task Manager**:
An internal dictionary managing named task pools, mapping task label strings to a collection of logically equivalent task contexts.
_Avoid_: Task registry, task map, task cache

**Task Pool**:
The collection of logically equivalent task contexts associated with a given task label string in the task manager.
_Avoid_: Task list, task backlog

**Thread Context**:
Per-thread execution state tracking which task context is currently active on a thread and linking the thread to its trace location.
_Avoid_: Thread data, worker state

**Trace Location**:
A trace-level event stream representing a single execution thread's recorded events and OS thread metadata within a trace archive.
_Avoid_: Thread location, event stream

**Region**:
A continuous span of annotated application code, such as a task, loop body, or function body.
_Avoid_: Code block, code span

**Region Definition**:
The metadata describing and uniquely identifying a region within a trace, including its name, description, and source boundaries.
_Avoid_: Region descriptor, region metadata
