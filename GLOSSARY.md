# Otter

A tool to facilitate data-driven parallelisation of serial code with OpenMP and task graphs.

## Language

**Task Manager**:
An internal dictionary managing named task pools, mapping task label strings to a collection of logically equivalent task contexts.
_Avoid_: Task registry, task map, task cache

**Task Pool**:
The collection of logically equivalent task contexts associated with a given task label string in the task manager.
_Avoid_: Task list, task backlog
