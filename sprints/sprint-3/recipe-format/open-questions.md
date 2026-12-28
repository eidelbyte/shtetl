# The recipe format: questions for the author

## May a recipe carry whole files?

The examples have a `files/` directory: nginx's config is an ordinary
file in it, copied into the container. It was not in the author's
list. Without it, a config file has to be written by a setup script,
and that brings heredocs back.

Recommended: yes.

## What happens when a recipe's file changes after you edited it?

You edit nginx.conf inside the container. Later the recipe brings a
new nginx.conf. shtetl can overwrite yours, keep yours, or stop.

Recommended: when you never touched the file, replace it. When you
did, stop and tell you, as a conflict does today.

## What if an update brings a new question?

A shared recipe adds a script to `ask/`, and the update runs at
night with nobody there.

Recommended: the update stops before the switch, the old version
keeps running, and shtetl tells you. You run the update yourself and
answer.

## Should the quiz also fill in things shtetl itself needs?

A container's address is needed by shtetl, not by the container, so
a script inside the container cannot set it. In the examples you
write it in a jail.conf of your own, four lines long. The TUI could
ask for it and write that file.

Recommended: by hand for now. The files stay the same if the TUI
learns to write them later.

## Our own small syntax, or UCL for what is left?

What is left in `recipe` is names and lists. UCL can hold that, but
it brings quoting, priorities and rules that shtetl already has to
switch off. The syntax here has three kinds of line, and it is ours
to maintain, with no editor support.

Recommended: our own.
