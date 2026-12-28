# Sprint 3: questions for the author

## How a foundation keeps its own changes over an update

Ruled: a foundation's own changes are a layer over the FreeBSD build,
carried over by zfs_rebase. The question is where the result goes.

1. Into the foundation itself. It stays one dataset whose snapshots are
   its versions, as now, with a private copy of the plain FreeBSD build
   beside it. Copying, pruning, containers and the TUI do not change.
2. Into a new dataset for each version, as a container's update does.
   All of those change, for the same resulting files.

Recommended: 1. The design is in ../foundation-layer.md.
