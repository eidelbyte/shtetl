# The obj caches in the build space (step 14)

What the compiler writes for a foundation, its obj cache, was kept in
the lake, beside the foundation. It is the build space's now:
`<build root>/foundation-builds/F`. The foundation itself is installed
in the lake as before, which owns it.

## Why

The author asked why compiling happens in the lake. Installing does
because the lake owns foundations. For the cache no reason was written
down. It can be made again, so it is nothing to archive, and it is
many small writes, which an SSD takes better than the lake's disk.

## What was changed

- spaces.c: the skeleton's row foundation-builds is the build space's.
- daemon.c: the path is made from the build space's root. A roll was
  refused without a build space already, so no check is new.
- roll.c: a new cache gets the site's default properties, no longer
  the lake's. There are none for the build space alone: what it should
  have is set on its root, and inherited.

## Gotchas

- A cache in the lake is not moved and not removed. Where both spaces
  are on one pool, `zfs rename` moves it before shtetl is started;
  otherwise `zfs destroy -r <lake root>/foundation-builds`, and the
  next build is a whole one.
- The fake ZFS counts a fixed size for each dataset, so the lake's
  size in check_daemon's facts went down with the row.

## Verified

On the Mac, 2027-01-01: make check, the gate and the FreeBSD
cross-check; S14 and K17 as changed; the row put back in the lake is
caught by check_spaces.

On FreeBSD, KIDON, 2027-01-01, by the author, at 4483139: the first
roll of base, releng/15.2, with the lake, the build space and the run
on three pools. The world was built in 1992 seconds and the kernel in
127, 12 jobs. foundation-builds/base is in the build space, 2.20G, and
the lake has no foundation-builds; the foundation is in the lake, 495M,
and the beam converged. Its snapshot mounted: world and kernel say
15.2-RELEASE, no program lacks a library. A second roll, over the
cache as it is then, was not run there.
