# The network card (step 10)

`jail.interface` in shtetl.conf names the card that containers' own
addresses go on. A container with an address says so in its
`jail.options`; which card the machine has is not the recipe's to know.

## What was built

- The setting, a name, with no built-in value.
- Each jail's config gets `interface = "CARD";`, jail(8)'s own
  parameter, before the recipe's jail.options, so that a recipe may name
  another. jail(8) puts the jail's ip4.addr and ip6.addr on the card
  before the jail is made and takes them off after it is removed. A
  container without an address of its own is not touched by it.
- shtetl.conf is read at each start of a jail, so a changed card holds
  from the container's next start. The stop uses the config the start
  wrote, and so the card the addresses are on.

## Decided on the way

- A shtetl.conf that is refused, or a zconfig that is not mounted, now
  refuses the start of a jail: "block: shtetl.conf: why". Starting it
  without its address would look well and not be. The house stays
  active and its next start reads the file again.
- A card's name is checked as any name here is: letters, digits, - and
  _. A VLAN named "rge0.10" is refused; none is needed yet.

## Gotchas

- ip6 stays inherited unless jail.options says otherwise: a container
  with `ip4 = new` still has the machine's IPv6 addresses.

## A running jail is left alone (found by the box run at f303b00)

A daemon started while its containers run on, as after its own stop,
ran `jail -cm` for each. jail(8) refuses that for a running jail with
`ip4 = new`: "ip4 cannot be changed after creation". The container ran
on unharmed, but its start was said to have failed, at every start of
the daemon. The start now asks jls(8) first, as the stop did already,
and runs `jail -c` only where the jail does not run. Nothing is lost
by it: a block that changes is always followed by a stop and a start.

## Verified

On the Mac: make check, the gate and the FreeBSD cross-check. On
shtetl-dev, at 7e0daca: tests/box/results/build-20261228T101233Z.log,
"253 ok, 0 failed", N22 the address on the card and in
its jail alone, O19 the running jail left alone. Commits fa4aa81,
1814ebd. And on shtetl-sys, in golem-trial.md, the workspace.
