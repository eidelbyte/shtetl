# t-facts: shtetl facts, the daemon's structured reply

## What was built

`shtetl facts` (plan 3, Q-T1): what `shtetl status` says, as one JSON
document that libucl writes, for the TUI to read with libucl. It
holds the spaces by name; each foundation's name, state, newest
version, step and stall; each house's name, kind, state, active
version, step, stall, the house it is held by, and its queue; and the
beam's state, its step and versions left, or its failures and the time
it tries again. A key with nothing to say is left out. A queue that
cannot be read is said as status says it, and the rest is written,
with exit 1.

1. src/core/facts.c builds the document as a libucl object and emits
   it whole. With the parse, it is the one module that knows UCL, and
   only these two get libucl's include path in the Makefile and in
   tools/xcheck-freebsd.sh.
2. The places where status decided what to say became accessors, so
   that facts and status read the same values and cannot disagree:
   - sh_house_state: a house's word and its act's step, the choice of
     pull, beam or the job's step among them.
   - sh_house_queue: a house's queue as a list; sh_house_queued now
     prints it.
   - sh_beam_state: the beam's step and versions left, or its last
     failures and the time it tries again.
   - sh_fstates: each foundation state's word.
   The status printers now format those values, and print exactly
   what they printed before: every status cell passes unchanged.
3. act_facts in the daemon reads zconfig for the queues as act_status
   does, and the usage gains `shtetl facts`.

## Decisions

- The page proposed one large t-facts holding every fact of the three
  pages. It is split by page instead (plan 8): this issue holds what
  status says, and each page's facts come with the page that shows
  them, so nothing is built before something reads it.
- The document is pretty JSON (UCL_EMIT_JSON), so that a person can
  read `shtetl facts` too. The TUI does not care, since libucl reads
  any form.
- A house's version, stall and step are written whenever they exist,
  not only where status's line shows them. A rolling house's facts
  thus say its active version as well as its step.
- The beam's next try is a time in seconds since the epoch, a binary
  fact, which the TUI shows in local time as status does.
- `shtetl facts` takes no name, unlike status. The TUI always wants
  everything, and no issue asks for less.

## Tests

- tests/factread.c, the tests' reader: `fact` gives a value by its
  path, and `fact_lines` words a document's foundations, houses and
  beam again as status's lines. Each test program's status helper
  (check_foundation, check_roll, check_house, check_hroll, check_beam)
  now also reads the facts of the same objects and checks that they
  say the same (FA7 to FA9). So every state a status cell reaches is a
  facts cell too.
- check_daemon: FA1, the lake-only daemon's document whole, which pins
  libucl's JSON; FA2 to FA4, the full daemon's spaces, its lines
  against status, the kinds, and the usage; FA5, a frozen house with a
  version queued; FA6, a queue that cannot be read.
- Breaks tried, each failing its cell: a held house's `by` wrong
  (check_hroll); the beam's time shifted (check_beam); the queues
  never read (FA5); a house's kind left out (FA2 to FA4).

## Verification

On the mac: make check passes all 23 programs and doccheck, the gate
is clean, and tools/xcheck-freebsd.sh passes every source.

On shtetl-sys at c9cf9be, on 2026-12-25: make check-freebsd, the
tests against FreeBSD's libucl package, passes all 23 programs, FA1
among them, so the package writes JSON as the source tree's copy
does. Then the new build's daemon, run in place of the installed one,
answered `shtetl facts` in m6-vm's leftover state: the four spaces,
box idle on its newest version, s2sys a system, stalled with the
failing roll's reason, on its second version, the pkg version queued,
and the beam converged. Each fact is what its status line says, with
s2sys's kind and active version besides. The installed daemon was
started again afterwards.

## Gotchas

- The tests read the document through libucl, never with string
  matching, except FA1, which pins the format on purpose. If FreeBSD's
  libucl package writes JSON differently from the source tree's copy,
  FA1 is the cell that says so.

## Commits

- c9cf9be t-facts: shtetl facts, what status says as JSON libucl
  writes
- 545ef61 t-facts: an emit libucl cannot allocate meets sh_nomem.
  Found while t-frame was written: facts printed what
  ucl_object_emit returned without meeting its failure, where the
  parse meets libucl's failed allocations with sh_nomem. The first
  commit was pushed, so the fix is a commit of its own.
