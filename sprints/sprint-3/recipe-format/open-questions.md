# The recipe format: questions for the author

## Does a changed recipe reach a container at its next roll?

You add a package to nginx's recipe. Today the next roll installs it,
runs any setup script that is new, and takes the new jail options,
even when that roll is an update at night. The other way is that a
roll changes the foundation only, with the recipe the container was
made from, and a changed recipe waits for the recipe update.

The second is simpler, and an update at night then never does
anything but update FreeBSD. Its cost: until the recipe update is
built, a change to a recipe reaches nothing already made, golem
included. You would make the change by hand as well.

Recommended: the second, with the recipe update built soon after
golem.

## Who writes a container's address?

The host needs the address to start the container, so it stands in
the jail options on the host. A quiz script runs inside the container
and cannot reach them.

Recommended: you write it, in a jail.conf of your own beside your
recipe, as containers/workspace does. The TUI could ask for it and
write that file some day.
