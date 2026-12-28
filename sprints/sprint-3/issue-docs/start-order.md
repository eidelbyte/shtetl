# The order of starts (step 7)

A container that requires others is started after them when the daemon
starts.

## What was built

- A create is refused where a container it requires is not there, or is
  being made: "requires.O: no such container", "requires.O: O is
  creating". Before, only a missing dataset was refused, and later.
- At the daemon's start, a container is held until each one it requires
  is over its own start, whether that went well or not. Status says
  "house H held O", as it does for one held by a restore. Containers
  that do not require each other start at the same time, as before.

## Decided on the way

- The plan has "a circle is refused". There is no such check, since
  there can be no circle: a container is made after everything it
  requires, and its stored recipe does not change afterwards.
- One whose start fails does not keep the others from starting. The
  failure is said, and one container down takes no other with it.
- A roll of a required container does not restart those that require it.
  It did not before either.

## Verified

On the Mac: make check, the gate and the FreeBSD cross-check. On
shtetl-dev, at 7e0daca: tests/box/results/build-20261228T101233Z.log,
"253 ok, 0 failed", OR2 the containers started in
order. Commit 82fcf83.
