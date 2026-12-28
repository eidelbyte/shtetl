# syntax: the new syntax, read and written

## What was built

src/core/lines.c: a file of the new syntax as the tree the rest of
shtetl already uses, and that tree written back. `name: words` is a
string, `name {` an object, a word alone true. Nothing in shtetl calls
it yet; the recipes step puts it in parse.c's place, and shtetl.conf
moves with it.

## Decisions on the way

- A comment has a line of its own. The draft's examples had one after
  a value. A quiz answer is stored as a value, and one holding " #"
  would have come back cut short, so quoting would have been needed.
  Now everything after `name:` is the value, and nothing is quoted. A
  comment written after a value is not lost quietly: it makes a
  package name or a path that the keys' own checks refuse.
- What the writer is given must be what a line can hold: no newline,
  no blank at either end. A file cannot give anything else; the quiz
  is where an answer is checked.
- The first problem ends the read, with its line.

## How it was verified

tests/check_lines.c, family CL of tests/MATRIX.md; every example
recipe of recipe-format/examples read; make check, the gate and the
FreeBSD cross-check; the tests under the undefined-behaviour checker
and macOS's leaks. The address checker hangs on this Mac even for an
empty program, so it was not used.
