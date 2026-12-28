# The quiz (step 8)

A container's or system's recipe may ask questions, all of them before
anything is made. The format is recipe-format/README.md's.

## What was built

- `shtetl create NAME --on FOUNDATION [QUESTION=ANSWER ...]`. The daemon
  refuses a create that lacks an answer, "NAME: quiz not answered", and
  sends each question with the refusal, a new record of the wire. The
  command asks them, readpassphrase(3), and sends its arguments again,
  each answer one more. The daemon holds nothing between the two.
- An empty answer at a terminal is asked again. From a file or a pipe an
  answer is a line, and none left ends it: "quiz.Q: no answer".
- The recipe is resolved twice, by one function: with no answers, where
  a value that holds `@name@` is not checked yet, and with them, where
  each is filled in before the recipe is parsed and everything is
  checked. `shtetl show` is the first.
- The flattened recipe has each answer beside its question, `answer`,
  which only a stored recipe may hold. files/ and jail.options are
  stored filled in.
- setup and setup-host scripts have the answers in their environment,
  set in the child (sh_job_env) and not by env(1), whose words every
  user of the host could read. SHTETL_ROOT, SHTETL_NAME and SHTETL_KIND
  of setup-host go the same way now.
- A nostore answer is not shown as it is typed and is in no file and no
  log. `@name@` of one outside a script is refused before anything is
  asked.

## Decided on the way

- An answer may not begin or end with a blank, or hold a control
  character: a recipe file could not give it back as it is.
- No bsddialog(1): the command asks in plain lines, which also work from
  a pipe and in a script, and the form is the TUI's own (step 9). The
  author, 2026-12-28: "I agree with your bsddialog reasoning".
- derive scripts have no answers: they run at every update, when a
  nostore one is long gone.
- An answer given with the command can be seen in ps while the command
  runs. The README says so; it is the person's choice.
- A daemon stopped in the middle of a create destroys what was made when
  it starts, as before. The answers are gone with it: the person creates
  the house again and is asked again.

## Gotchas

- A question's record ends with a NUL. The first version left it off and
  two questions ran together, which check_daemon found.
- readpassphrase(3) with RPP_STDIN prints no prompt and leaves the echo
  on, though the input is a terminal. The first box run found a nostore
  answer shown as it was typed (QZ14); the flag is now given only where
  the input is no terminal.

## Verified

On the Mac: make check, the gate and the FreeBSD cross-check. On
shtetl-dev, at 7e0daca: tests/box/results/build-20261228T101233Z.log,
"253 ok, 0 failed", QZ14 and QZ15 the quiz at a real
terminal and from a pipe. Commits 856f9e2, 7a6c18a. On shtetl-sys,
QZ12 in tests/vm/results/20261228T085932Z.log.
