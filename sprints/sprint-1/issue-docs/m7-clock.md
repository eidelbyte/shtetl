# m7-clock: the scheduled roll

## What was built

The issue was planned as a clock actor that read a schedule key from
each foundation's recipe. On 2026-12-23 the author ruled that shtetl
keeps no clock (plan 18): a foundation's schedule is a line the
person writes in the host's crontab, `shtetl roll F --scheduled`. So
this issue builds that flag and its docs, and nothing else. The ruling
was recorded first (47e7c9e), and the cells SC1 to SC7 of
tests/MATRIX.md were written before the code (e0c0fd2).

1. The flag (daemon.c, act_roll). `shtetl roll F --scheduled` asks
   the roll that `shtetl roll F` asks, with two differences. It names
   a foundation alone, so a house's name is refused with "H: no such
   foundation" (SC5). And a stalled foundation refuses it with "F:
   stalled", its stall kept, since only the person's own roll lifts a
   stall (plan 7.4; SC2). Any other word in the flag's place, or a
   word more, gets the usage (SC6).
2. The usage gains the line "shtetl roll FOUNDATION --scheduled".
3. The docs. docs/configuration.md, section 1, shows the crontab line
   and says what a scheduled roll does, and the recipe page's
   foundation tab says the same (its generator, pages/recipes.py, is
   kept outside the repository).
4. The plan. The ruling's commit changed 2 rule 4, 6, 9, 11 and 13.
   This issue adds the stalled refusal to 7.4.

## Decisions

- The stalled check sits in act_roll, after the foundation is found
  and before sh_roll_ask, which would lift the stall. The build space
  is still mounted first, as for any roll, so a stalled foundation on
  a host with no build space is refused "no build space", as its plain
  roll is.
- A name with no foundation yet is a first roll, as it is without the
  flag (SC4). A crontab line written before the foundation's first
  build makes that build when it is first due.
- A busy foundation is refused by sh_roll_ask, "F: rolling", as it is
  without the flag. The flag adds no path there, so SC3 maps to F19.

## Findings, not built

1. cron mails the crontab's owner whatever a command writes. While a
   foundation is stalled, each due time of its line writes "shtetl: F:
   stalled", so root is mailed at every scheduled time until the
   person rolls it. That is a reminder rather than a fault, and a
   quiet refusal would need a branch, so I left it as it is.
2. The schedule lives outside shtetl, in the host's crontab, where no
   recipe and no `shtetl show` holds it. The author asked to come back
   to this later (sprints/future-work.md, "A schedule kept with
   shtetl").

## Tests

- check_daemon: SC5 and SC6 in the first daemon session. SC1, SC2 and
  SC4 run in a third session, with lake, config and build spaces: g,
  idle, is rolled and stalls at once for want of a recipe; s, stalled,
  is refused with its stall kept; n, with no foundation, gets a first
  roll, which fails and writes its log.
- Removing the stalled check fails SC2.

## Verification

On the mac, make check passed all 21 programs, make gate was clean,
and tools/xcheck-freebsd.sh passed every source. On shtetl-dev, at
49260a4, build.sh gave 167 ok and run.sh 146 ok, none failed. The
box has no cell of this issue's own, since the flag is one check in
the command, and check_daemon runs the command itself.

## Commits

- 47e7c9e sprints: no clock actor; the beam's lag in versions left
- e0c0fd2 matrix: families ST and SC, status and the scheduled roll
- 1ba3a37 m7-clock: shtetl roll F --scheduled, for the person's
  crontab
