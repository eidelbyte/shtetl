# Sprint 3: questions for the author

## A foundation's own files and scripts, after its first build

A foundation's recipe can copy files into the system (`files/`) and
run scripts in it (`setup/`). As we agreed for everything, that
happens once, when it is first made.

For containers and systems this is right: what they changed is carried
over by each update. A foundation is different. Each of its builds
installs FreeBSD over the last one, and that puts the stock files of
/etc back: master.passwd, ssh/sshd_config, crontab, motd.template and
the like. So what a foundation's recipe did to such a file is there in
its first version and silently gone in its second.
The box run showed it: a motd.template the recipe gave was the stock
one again after the first update.

The choice:

1. A foundation copies its files and runs its scripts again at every
   build, from its stored recipe. Every version is then what the recipe
   says. A script must bear being run twice: the stock files are put
   back, but a file FreeBSD does not ship, such as /etc/rc.conf, keeps
   what the last run wrote. A `nostore` answer cannot be used in a
   foundation, as it is not kept for the second build.
2. Leave it at once, and say in the guide that a foundation's recipe
   may only add things FreeBSD does not ship. Changes to stock files
   belong in the recipes of containers and systems, where they last.

Recommended: 1. It is how the first format worked, it is the smaller
surprise, and it is a small change.
