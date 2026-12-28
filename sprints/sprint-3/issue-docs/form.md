# The form (step 9)

shtetl-tui asks a recipe's quiz when a container or a system is created
on page 2.

## What was built

- A box with one question and a field for its answer: enter answers, esc
  cancels the create, and an empty answer is not taken. The questions
  come one after another.
- An answer not to be shown is a `*` for each character, so that the
  person sees that their keys arrive. It is cleared from the TUI's
  memory once it is sent.
- The TUI gives the function that `shtetl create` gives to sh_command to
  ask one question (pe_ask). So the daemon, the wire and the order of
  the questions are the command's own, and nothing there changed.
- The add box and this one share the typing into a field.

## Decided on the way

- One question at a time, not a form of all of them: the command's
  interface asks one at a time, and a form would need a second one. So
  an earlier answer cannot be gone back to; esc and create again.
- A question longer than the box, the window's width less 8, is cut.
- While a question is open the facts are not asked again.

## Verified

On the Mac: make check, the gate and the FreeBSD cross-check. On
shtetl-dev, at 7e0daca: tests/box/results/build-20261228T101233Z.log,
"253 ok, 0 failed", TA25 a create whose quiz is answered
in the TUI on a real terminal. Commit 0cf7f20.
