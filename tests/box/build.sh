#!/bin/sh
# tests/box/build.sh -- M3 on the box (m3-box): the daemon, started by
# rc, rolling a real foundation, box, on a pool kept from run to run,
# the box cells of tests/MATRIX.md family R: a create roll from the
# FreeBSD src remote stopped in the build and started again, the create
# roll whole, an update, a patch that conflicts (a stall, the foundation
# at its newest version, zbuild reset), the patch taken out and the roll
# asked again, and an update with nothing new to build. Among the rolls, M4 (m4-box), cells B28 and P24 of families B and P: box
# pulled to the run by hand and a house stand-in's versions S1 - S3
# made on it, beamed to the lake, a stream cut and resumed, and the
# prune at each convergence, the run keeping 1 and the lake 2. After
# them, M5's first container (m5-jail, cells H17, N14, N15 and N17):
# s2web made by shtetl create on box's newest version, its jail run
# from the block the daemon wrote, saved and its own package upgraded
# (m5-save-pkg, V10), the daemon stopped and started again around it,
# the jail removed from its block. Then a container's roll (m5-roll,
# cells H20 and W16): s2app, with a package of its own, made on the
# same version, first with a script that fails (H20, nothing left);
# box rolled and its next version beamed to the run; s2app rolled
# onto it (W16, by the real zfs_rebase, what the container wrote
# carried over); then box
# rolled once more, and s2app rolled by itself (m5-queue, Q19).
# Then M5's box run (m5-box): s2app reverted to its second version,
# the restore's stream first cut by the daemon's stop (O19, O30, O16,
# O22); its etc in conflict with box's next versions, update rolls:
# rolled by the queue, its derive script failing (H20, stalled), then
# its derived files remade (E16), frozen through
# an arrival (Q11), rolled from a terminal, a tmux pane, the daemon
# stopped at the picker (W21), and rolled from it again, the picker
# answered there (E10, W19). s2app's www is its own data (m5-own-line),
# outside every version: a derive script that writes into it is refused
# by the read-only view (Y10), the views go when a roll fails part way
# (Y23), and the revert rolls www back along its one line, the lake's
# copy trimmed after (Y24). s2php (m5-nest), made before the revert,
# requires s2app's www and places its own php in it, which s2app's
# running jail is given at once (NS26); s2app's revert to a snapshot
# from before its directory is refused, then held s2php when asked with
# --stop-nested (NS34). Last, shtetl-tui driven in a tmux window
# (t-box, tests/box/tui.sh): its terminal, its acts, s2app updated
# through the picker from it, and s2tui created from page 2. Its
# rolls but those two and the TUI's are asked from no terminal, so
# none waits on a person. The first build takes hours; nothing here
# asks anything, so start it and leave it.
#
#   make freebsd && sudo sh tests/box/build.sh
#   sudo sh tests/box/build.sh --clean      the pool and its file gone
#
# What a run keeps for the next: the pool's file in IMGDIR, the pool
# exported between runs, holding zbuild's checkout and box's obj cache,
# so later builds are incremental. Each run destroys what the last
# made, box, its copy, the stand-ins, s2web, s2app, s2php and s2tui and
# their own data, and writes zconfig anew. The daemon runs from
# /usr/local/sbin, put there by make install, and by service(8), as rc
# runs it. The jails and their blocks
# in /etc/jail.conf.d are taken away before the pool is exported: the
# daemon's stop leaves a jail running (ruled 2026-11-05), and a jail
# holds the pool busy. A roll runs zfs_rebase, which must be installed
# where rc's PATH and /usr/local's find it, with its picker; the
# attended rolls need tmux, whose server of its own goes with the pool.
#
# Settings, from the environment:
#   BRANCH   the branch to build (releng/15.1)
#   GITURL   the src remote (https://git.freebsd.org/src.git)
#   IMGDIR   where the pool's file goes (/var/tmp)
#   SIZE     the pool's file, sparse (80g)
#   SEND     no: the log is not committed and pushed back
set -u
BD=$(cd "$(dirname "$0")" && pwd) || exit 2
TOP=$(dirname "$(dirname "$BD")")
. "$TOP/probes/lib.sh"
SENDER=box
BRANCH=${BRANCH:-releng/15.1}
GITURL=${GITURL:-https://git.freebsd.org/src.git}
IMGDIR=${IMGDIR:-/var/tmp}
SIZE=${SIZE:-80g}
P=s2box
IMG=$IMGDIR/$P.img
BALT=$IMGDIR/$P
SH=/usr/local/sbin/shtetl
F=box
FD=$P/lake/foundations/$F
RD=$P/run/foundations/$F
LC=$P/lake/containers
RC=$P/run/containers
BEAMLOG=/var/log/shtetl/beam.log
J=s2web
JC=/etc/jail.conf.d/$J.conf
J2=s2app
J3=s2php
J4=s2tui
CARD=lo99
DA=$P/run/data
LDA=$P/lake/data

# the person's terminal for the attended rolls: a tmux server of its own
tm() { tmux -L shtetl-box "$@"; }

daemon_down() {
	service shtetl onestop >/dev/null 2>&1
	return 0
}

# The pool exported: each house's jail removed from its block, or
# without it where that fails, and the block gone; then the mounts that
# are not ZFS under the pool, a jail's devfs among them.
pool_export() {
	tm kill-server >/dev/null 2>&1
	for _j in $J $J2 $J3 $J4; do
		if jls -j $_j >/dev/null 2>&1; then
			jail -f "/etc/jail.conf.d/$_j.conf" -r $_j >/dev/null \
			    2>&1 || jail -R $_j
		fi
		rm -f "/etc/jail.conf.d/$_j.conf"
	done
	if zpool list -H -o name $P >/dev/null 2>&1; then
		mount -p | awk -v a="$BALT/" 'index($2, a) == 1 &&
		    $3 != "zfs" { print $2 }' | sort -r | while read -r _mp; do
			umount -f "$_mp"
		done
		# builds 11 - 13 found s2web's root busy here: what holds
		# it, for the record, the pool's mounts and the jails dying
		# too; then forced, or the next run.sh meets its spaces
		if ! zpool export $P; then
			mount -p | awk -v a="$BALT/" 'index($2, a) == 1 {
			    print $1, $2, $3 }'
			jls -d jid name dying
			zpool export -f $P
		fi
	fi
	return 0
}

pool_down() {
	daemon_down
	pool_export
}

case ${1:-} in
"")
	;;
--clean)
	[ "$(id -u)" = 0 ] || { echo "build.sh: --clean needs root"; exit 2; }
	pool_down
	if zpool import -d "$IMGDIR" $P >/dev/null 2>&1; then
		zpool destroy -f $P
	fi
	rm -f "$IMG"
	exit 0
	;;
*)
	echo "usage: make freebsd && sudo sh tests/box/build.sh"
	echo "       sudo sh tests/box/build.sh --clean"
	exit 2
	;;
esac
[ "$(uname)" = FreeBSD ] || { echo "build.sh: FreeBSD only"; exit 2; }
[ "$(id -u)" = 0 ] || { echo "build.sh: needs root (sudo)"; exit 2; }
[ "$(cat "$TOP/build/.flavor" 2>/dev/null)" = freebsd ] ||
    { echo "build.sh: make freebsd first"; exit 2; }
if service shtetl onestatus >/dev/null 2>&1; then
	echo "build.sh: a shtetl daemon is running: service shtetl onestop"
	exit 2
fi
# a run that was stopped left the pool imported: put away
pool_export
if [ -n "$(zfs get -H -s local -o name shtetl:space 2>/dev/null)" ]; then
	echo "build.sh: this box has shtetl spaces, which the daemon would find"
	exit 2
fi
case $BRANCH in
releng/*)	V=${BRANCH#releng/}-releng ;;
stable/*)	V=${BRANCH#stable/}-stable ;;
*)		echo "build.sh: BRANCH releng/N.M or stable/N"; exit 2 ;;
esac

cell() {	# CELL WHAT GOT WANT
	if [ "$3" = "$4" ]; then
		echo "ok   $1 $2"
	else
		echo "FAIL $1 $2: got [$3], wanted [$4]"
	fi
}

# The pool, made the first time, imported after; what the last run
# left gone: the house stand-ins, s2web and their copies, clones of
# box's versions, the houses' own data in both spaces, then box's copy
# on the run, which a new box shares nothing with and the beam leaves
# standing (plan 8.1), then box, and tui.sh's fill of the pool;
# zconfig written anew, the run keeping 1 version of a house and the
# lake 2; zbuild and the obj caches kept.
pool_up() {
	if [ ! -f "$IMG" ]; then
		x truncate -s "$SIZE" "$IMG" &&
		x zpool create -R "$BALT" -O mountpoint=/ -O atime=off \
		    -O compression=zstd $P "$IMG" &&
		x zfs create -o shtetl:space=lake $P/lake &&
		x zfs create -o shtetl:space=config $P/config &&
		x zfs create -o shtetl:space=build $P/build &&
		x zfs create -o shtetl:space=run $P/run || return 1
	else
		x zpool import -d "$IMGDIR" -R "$BALT" $P || return 1
	fi
	# a run cut short at a picker leaves zfs_rebase's run open, its holds
	# on the version it rolled from: aborted, twice where in applying2
	for _d in $(zfs get -H -r -s local -o name zfs_rebase:tag $RC \
	    2>/dev/null); do
		x zfs_rebase --abort $_d
		if [ -n "$(zfs get -H -s local -o value zfs_rebase:tag $_d \
		    2>/dev/null)" ]; then
			x zfs_rebase --abort $_d
		fi
	done
	# a version a run before m5-own-line made may hold own data that is
	# a clone of another version's (O22, retired), and every one goes:
	# each with what is cloned from it
	for _d in $(for _r in $LC $RC; do
	    zfs list -H -o name -d 1 -t filesystem $_r 2>/dev/null |
	    tail -n +2; done); do
		if zfs list -H -o name $_d >/dev/null 2>&1; then
			x zfs destroy -R $_d || return 1
		fi
	done
	# the houses' own data, outside every version (m5-own-line)
	for _d in $(for _r in $LDA $DA; do
	    zfs list -H -o name -d 1 -t filesystem $_r 2>/dev/null |
	    tail -n +2; done); do
		x zfs destroy -r $_d || return 1
	done
	for _d in $RD $FD $P/tv52; do
		if zfs list -H -o name $_d >/dev/null 2>&1; then
			x zfs destroy -r $_d || return 1
		fi
	done
	CONF=$(dir $P/config)
	SRCD=$(dir $P/build)/src
	PR=$CONF/box-patches
	x rm -rf "$CONF/foundations" "$CONF/containers" "$CONF/patches" \
	    "$CONF/shtetl.conf" "$PR" &&
	    x mkdir -p "$CONF/foundations" "$CONF/containers" &&
	    x git init -q "$PR" && patches &&
	    put "$CONF/shtetl.conf" 'remotes {' "    src: $GITURL" '}' \
	    'run {' '    keep: 1' '}' 'lake {' '    keep: 2' '}' \
	    'jail {' "    interface: $CARD" '}' &&
	    { ifconfig $CARD >/dev/null 2>&1 || x ifconfig $CARD create; }
}

# The file PATH, its directory made, holding LINES.
put() {		# PATH LINES...
	_f=$1
	shift
	mkdir -p "$(dirname "$_f")" && printf '%s\n' "$@" >"$_f"
}

# box's recipe: read once, by its first roll; what box holds of it is
# what every roll after is built from. What changes from one to the
# next is what the patch repository it names holds, $PR.
recipe() {
	_d=$CONF/foundations/$F
	put "$_d/recipe" "branch: $BRANCH" 'kernel: GENERIC' \
	    'datasets: usr/local' 'patches {' "    file://$PR" '}'
	put "$_d/src.conf" 'WITHOUT_TESTS=yes' 'WITHOUT_LIB32=yes' \
	    'WITHOUT_DEBUG_FILES=yes'
}

# What is in $PR committed, for box's next roll to fetch.
patches() {
	git -C "$PR" add -A &&
	    git -C "$PR" -c user.name=box -c user.email=box@localhost \
	    commit -q --allow-empty -m box
}

# The patch NAME of $PR: FILE of the checkout changed by sed's EDITs.
patch() {	# NAME FILE EDITS
	x git -C "$SRCD" checkout -q HEAD -- "$2"
	x sed -i '' "$3" "$SRCD/$2"
	git -C "$SRCD" diff HEAD -- "$2" >"$PR/$1"
	x git -C "$SRCD" checkout -q HEAD -- "$2"
	patches
}

# box's status line, once it neither waits nor rolls.
settled() {
	while :; do
		_l=$("$SH" status 2>&1 | grep "^foundation $F ")
		case $_l in
		*" waiting"|*" rolling "*)
			sleep 30
			;;
		*)
			echo "$_l"
			return 0
			;;
		esac
	done
}

# shtetl VERB box asked, and waited out: its status line, the version
# named with DATE for its date.
ask() {		# VERB
	if ! "$SH" "$1" $F; then
		echo "shtetl $1 $F refused"
		return 1
	fi
	settled | sed -E "s/$DATE/DATE/"
}

DATE='[0-9]{4}-[0-9]{2}-[0-9]{2}T[0-9]{2}_[0-9]{2}_[0-9]{2}Z'

newest() {	# DS: its newest snapshot's name
	zfs list -H -t snapshot -d 1 -o name -s createtxg "$1" | tail -1
}

# The beam's convergence over: its status, once it is not converging.
# A roll tells the beam as it ends, so after ask the beam has begun.
beamed() {
	while "$SH" status 2>&1 | grep -q '^beam converging'; do
		sleep 5
	done
	"$SH" status 2>&1 | grep '^beam '
}

# box's copy on the run made whole at its version SNAP, a parent first,
# as a house's pull will make it (m5-create): the beam makes none.
pull() {	# SNAP
	for _d in $(zfs list -H -o name -r -t filesystem $FD); do
		xs "zfs send $_d@$1 | zfs receive -u -o canmount=noauto \
		    $RD${_d#$FD}@$1" || return 1
	done
}

# The house stand-in's version SN on the run, a clone of box's copy at
# SNAP, shtetl:house standin; with FILL, 8 MiB written in it, so that a
# stream of it can be cut; its snapshot cN taken last, kind create for
# the first, update after, which makes it complete.
standin() {	# N SNAP [FILL]
	_s=$RC/S$1
	x zfs clone -o shtetl:house=standin -o canmount=noauto $RD@$2 $_s ||
	    return 1
	if [ -n "${3:-}" ]; then
		x zfs mount $_s && xs "dd if=/dev/random of=$(dir $_s)/fill \
		    bs=64k count=128 2>/dev/null" && x zfs unmount $_s ||
		    return 1
	fi
	x zfs snapshot -o shtetl:kind=$([ "$1" = 1 ] && echo create ||
	    echo update) $_s@c$1
}

# SN's stream to the lake cut part way, as probe P1 cuts one: a
# mebibyte of it into receive -s, a receive to resume left there.
breakoff() {	# N SNAP
	xs "zfs send -i $RD@$2 $RC/S$1@c$1 | head -c 1048576 |
	    zfs receive -s -u -o origin=$FD@$2 $LC/S$1@c$1 2>/dev/null"
	return 0
}

# The filesystems below ROOT's top, by name, on one line.
tops() {	# ROOT
	zfs list -H -o name -d 1 -t filesystem "$1" | tail -n +2 |
	    tr '\n' ' '
}

# Whether the snapshot NAME is there: yes or no.
has() {		# NAME
	zfs list -H -o name "$1" >/dev/null 2>&1 && echo yes || echo no
}

# box's head mounted, and its usr/local; CMD run in it; unmounted.
inhead() {	# CMD
	zfs mount $FD && zfs mount $FD/usr/local || return 1
	(cd "$(dir $FD)" && sh -c "$1")
	_rc=$?
	zfs unmount $FD/usr/local
	zfs unmount $FD
	return $_rc
}

rolls() {
	recipe
	# R9: a first roll stopped in the build, the head made; started
	# again: nothing of box left
	x "$SH" roll $F
	until "$SH" status 2>&1 | grep -q "^foundation $F rolling build"; do
		if ! "$SH" status 2>&1 | grep -q "^foundation $F "; then
			echo "R9: box no longer rolling: $("$SH" status 2>&1)"
			break
		fi
		sleep 5
	done
	cell R9 "building: the head there" "$(has $FD)" yes
	x service shtetl onestop
	x service shtetl onestart
	sleep 5
	cell R9 "started again: box gone, as if never asked" \
	    "$("$SH" status 2>&1 | grep -c "^foundation $F ") $(has $FD)" \
	    "0 no"

	# R1 - R4: a create roll, by the daemon rc started
	cell R1 "a create roll (F17, GS10)" "$(ask roll)" \
	    "foundation $F idle $V-DATE-create"
	_v=$(newest $FD)
	cell R2 "every dataset snapshotted, kind create" \
	    "$(zfs get -H -r -t snapshot -o value shtetl:kind $FD |
	    sort -u)" create
	cell R2 "shtetl:commit the checkout's" \
	    "$(prop shtetl:commit "$_v")" "$(git -C "$SRCD" rev-parse HEAD)"
	cell R2 "usr a placeholder" "$(prop canmount $FD/usr)" off
	cell R2 "box and usr/local canmount noauto, set there" \
	    "$(zfs get -H -s local -o value canmount $FD $FD/usr/local |
	    tr '\n' ' ')" "noauto noauto "
	cell R2 "its log: the build's step, the version" \
	    "$(grep -c -e '^# build$' -e "^# version ${_v#*@}\$" \
	    "/var/log/shtetl/$F.log")" 2
	cell R3 "a world and a kernel (K19)" \
	    "$(inhead 'ls bin/sh boot/kernel/kernel' 2>&1 | tr '\n' ' ')" \
	    "bin/sh boot/kernel/kernel "
	cell R4 "the stored recipe schg (F18)" \
	    "$(inhead 'ls -lo var/db/shtetl/foundation/recipe' 2>&1 |
	    awk '{ print $1, $5 }')" "-r--r--r-- schg"
	cell R4 "the head unmounted" "$(prop mounted $FD)" no

	# B28, P24 (m4-box): the beam and the prune with a house stand-in.
	# Nothing on the run relies on box: no copy of it there. Pulled by
	# hand at its first version, as a house's pull will, and S1 cloned
	# from it before any convergence could prune the copy.
	cell P24 "no house: no copy of box on the run" \
	    "$(beamed) $(has $RD)" "beam converged no"
	_v1=$(newest $FD)
	pull "${_v1#*@}" && standin 1 "${_v1#*@}"

	# R5: an update
	cell R5 "an update roll" "$(ask roll)" \
	    "foundation $F idle $V-DATE-update"
	cell R5 "kind update" "$(prop shtetl:kind "$(newest $FD)")" update
	_v=$(newest $FD)
	_v2=$_v
	# B28: the update beamed onto the pulled copy; S1 to the lake, a
	# clone of box's first version there, arrived, canmount=noauto
	cell B28 "converged" "$(beamed)" "beam converged"
	cell B28 "box's update beamed onto its copy" \
	    "$(prop guid "$RD@${_v2#*@}")" "$(prop guid "$_v2")"
	cell B28 "S1 on the lake, a clone of box's first version" \
	    "$(prop origin $LC/S1) $(prop guid $LC/S1@c1)" \
	    "$_v1 $(prop guid $RC/S1@c1)"
	cell B28 "arrived: its kind there, canmount=noauto set there" \
	    "$(prop shtetl:kind $LC/S1@c1) $(zfs get -H -s local -o value \
	    canmount $LC/S1)" "create noauto"
	cell P24 "S1 the only version: kept; box's versions all kept" \
	    "$(has $RC/S1) $(has "$_v1") $(has "$RD@${_v1#*@}")" "yes yes yes"
	# S2 on the update, 8 MiB in it, its stream to the lake cut
	standin 2 "${_v2#*@}" fill && breakoff 2 "${_v2#*@}"
	cell B28 "S2's stream cut: a receive to resume on the lake" \
	    "$(prop receive_resume_token $LC/S2 | cut -c1-2)" 1-

	# R6: two patches of one line, the second a conflict
	patch 1-a.patch README.md '1s/.*/shtetl box a/'
	patch 2-b.patch README.md '1s/.*/shtetl box b/'
	_why="file://$PR: 2-b.patch: exited 1"
	cell R6 "a conflict: stalled" "$(ask roll)" \
	    "foundation $F stalled $_why"
	cell R6 "shtetl:stall" "$(prop shtetl:stall $FD)" "$_why"
	cell R6 "at its newest version still" "$(newest $FD)" "$_v"
	cell R6 "zbuild reset" "$(git -C "$SRCD" status --porcelain)" ""

	# R7: the patch taken out, the roll asked again
	x rm "$PR/2-b.patch" && patches
	cell R7 "asked again: the stall cleared, rolled" "$(ask roll)" \
	    "foundation $F idle $V-DATE-update"
	cell R7 "the patch in the checkout" \
	    "$(head -1 "$SRCD/README.md")" "shtetl box a"
	cell R7 "no stall" "$(prop shtetl:stall $FD)" -
	_v3=$(newest $FD)
	# B28: the cut stream resumed by the next convergence, first
	cell B28 "converged" "$(beamed)" "beam converged"
	cell B28 "S2's receive resumed: no token, S2 there whole" \
	    "$(prop receive_resume_token $LC/S2) $(prop guid $LC/S2@c2)" \
	    "- $(prop guid $RC/S2@c2)"
	cell B28 "the resume in beam.log" \
	    "$(tail -n "+$BEAMFROM" $BEAMLOG | grep -c "^# resume $LC/S2\$")" 1
	# P24: the run keeps 1: S1 pruned, its copy having arrived; the
	# lake keeps 2, S1's version with them, and so does box's copy on
	# the run, for S1's copy on the lake (O8, m5-restore)
	cell P24 "the run: S2 alone, S1 pruned" "$(tops $RC)" "$RC/S2 "
	cell O8 "box's first version kept on the run and the lake" \
	    "$(has "$RD@${_v1#*@}") $(has "$_v1")" "yes yes"
	cell P24 "the lake: S1 and S2" "$(tops $LC)" "$LC/S1 $LC/S2 "
	standin 3 "${_v3#*@}"
	# R8: an update with nothing new to build
	cell R8 "nothing new: an update all the same" "$(ask roll)" \
	    "foundation $F idle $V-DATE-update"
	cell R8 "pkg of a foundation: refused" "$("$SH" pkg $F 2>&1)" \
	    "shtetl: $F: no such house"
	_v=$(newest $FD)
	# P24: S3 beamed; the run keeps S3, the lake S2 and S3; box's first
	# version gone from both spaces, its next kept on both for S2's
	# copy on the lake (O8); each pruning said
	cell P24 "converged" "$(beamed)" "beam converged"
	cell P24 "the run: S3 alone; the lake: S2 and S3" \
	    "$(tops $RC)/ $(tops $LC)" "$RC/S3 / $LC/S2 $LC/S3 "
	cell P24 "box's first version gone from both spaces" \
	    "$(has "$_v1") $(has "$RD@${_v1#*@}")" "no no"
	cell O8 "its update: on both, for S2's copy on the lake" \
	    "$(has "$_v2") $(has "$RD@${_v2#*@}")" "yes yes"
	_h="$(has "$_v3") $(has "$RD@${_v3#*@}")"
	cell P24 "S3's version and the last on both" \
	    "$_h $(has "$_v") $(has "$RD@${_v#*@}")" "yes yes yes yes"
	cell P24 "each pruned in beam.log" \
	    "$(tail -n "+$BEAMFROM" $BEAMLOG | grep '^# prune ' | sort |
	    tr '\n' ' ')" "$(printf '# prune %s\n' "$LC/S1" "$RC/S1" \
	    "$RC/S2" "$RD@${_v1#*@}" "$_v1" | sort |
	    tr '\n' ' ')"
	# The stand-ins done with. S3 goes before the daemon is started
	# again: its start would start every house's jail, and a
	# stand-in holds no recipe. Their copies on the lake, S2's and
	# S3's, go with it: the run's copy of box keeps every version a
	# house version in either space is a clone of (O8, ruled
	# 2026-11-29, Q-R2), and the stand-ins are no house. Nothing in
	# either space relies on box then, so the prune of the convergence
	# that the daemon's start begins takes its copy on the run, and
	# s2web pulls it (H17).
	x zfs destroy -r $RC/S3
	x zfs destroy -r $LC/S2
	x zfs destroy -r $LC/S3
	x service shtetl onestop
	x service shtetl onestart
	sleep 5

	# R10: of all the rolls, syslog heard R6's stall and nothing else
	cell R10 "syslog: one line, the stall" \
	    "$(tail -n "+$LOGFROM" /var/log/daemon.log | grep 'shtetl\[' |
	    sed 's/.*shtetl\[[0-9]*\]: //')" \
	    "foundation $F: file://$PR: 2-b.patch: exited 1"
}

# A house's status line, s2web's or NAME's, once it is neither being
# made, started, upgraded, rolled nor restored; "" when it is not there.
house_settled() {	# [NAME]
	while :; do
		_l=$("$SH" status 2>&1 | grep "^house ${1:-$J} " |
		    grep -v "^house ${1:-$J} queued ")
		case $_l in
		*" creating "*|*" starting "*|*" upgrading "*|*" rolling "*|\
		*" restoring "*)
			sleep 5
			;;
		*)
			echo "$_l" | sed -E "s/$DATE/DATE/"
			return 0
			;;
		esac
	done
}

# What is mounted at PATH/dev: its type, or "".
devfs_at() {	# PATH
	mount -p | awk -v d="$1/dev" '$2 == d { print $3 }'
}

# Of the filesystems of ROOT's tree, how many and how many have a
# snapshot of the kind KIND: equal, when every one has.
kinds_of() {	# ROOT KIND
	echo "$(zfs list -H -r -t filesystem -o name "$1" | wc -l |
	    tr -d ' ') $(zfs get -H -r -t snapshot -o value shtetl:kind \
	    "$1" | grep -cx "$2")"
}

# M5's first container (m5-jail), after the rolls: R10 has read syslog.
# Its own package, jq, and the host's resolv.conf, so that pkg -j can
# reach the repository from inside the running jail (m5-save-pkg).
house() {
	_d=$CONF/containers/$J
	put "$_d/recipe" 'pkg: jq' 'quiz {' '    raw {' \
	    '        ask: Raw sockets' '    }' '    pw {' \
	    '        ask: A password' '        nostore' '    }' '}'
	put "$_d/jail.options" 'allow.@raw@;'
	put "$_d/setup/quiz.sh" 'echo "$raw $pw" > /root/quiz'
	put "$_d/setup/motd.sh" "echo $J > /etc/motd.template"
	put "$_d/setup-host/resolv.sh" \
	    'cp /etc/resolv.conf "$SHTETL_ROOT/etc/resolv.conf"'
	_f=$(newest $FD)
	# H17: made on box's newest version, its copy on the run pulled
	# whole, the stand-ins gone from both spaces and the copy pruned
	# with them
	cell H17 "nothing on the run relies on box: no copy of it there" \
	    "$(beamed) $(has $RD)" "beam converged no"
	cell QZ15 "a pipe one answer short: refused, nothing made" \
	    "$(echo raw_sockets | "$SH" create $J --on $F 2>&1; echo $?) $(
	    "$SH" status | grep -c "^house $J ")" \
	    "shtetl: quiz.pw: no answer
1 0"
	# QZ14: its quiz answered at a terminal, a tmux pane
	tm new-session -d -s quiz -x 100 -y 20 \
	    "$SH create $J --on $F; echo shtetl-exit \$?; sleep 3600"
	sleep 2
	tm send-keys -t quiz raw_sockets Enter
	sleep 1
	tm send-keys -t quiz s2-hidden Enter
	sleep 5
	cell QZ14 "both asked, the second's answer not shown" \
	    "$(tm capture-pane -p -t quiz | grep . | tr '\n' '/')" \
	    "Raw sockets: raw_sockets/A password:/shtetl-exit 0/"
	tm kill-server
	cell H17 "s2web made on box, active" "$(house_settled)" \
	    "house $J active $V-DATE-$J"
	_h=$(zfs get -H -o name,value -d 1 -t filesystem shtetl:house $RC |
	    awk -v j=$J '$2 == j { print $1 }')
	cell H17 "its root a clone of box's copy at that version" \
	    "$(prop origin "$_h" 2>&1)" "$RD@${_f#*@}"
	_p=$(dir "$_h")
	cell H17 "placed at the run's containers/s2web" "$_p" "$(dir $RC)/$J"
	cell QZ14 "both given to its script" \
	    "$(cat "$_p/root/quiz" 2>&1)" "raw_sockets s2-hidden"
	cell QZ14 "the first stored, the second nowhere" \
	    "$(grep -c 'answer: raw_sockets$' \
	    "$_p/var/db/shtetl/house/recipe") $(grep -rl s2-hidden \
	    "$_p/var/db/shtetl" /var/log/shtetl /var/log/daemon.log "$JC" |
	    wc -l | tr -d ' ')" "1 0"
	# N17: the jail made from the block the daemon wrote
	cell N17 "the block: the version's path, the recipe's jail.options" \
	    "$(grep -c -x -e "$(printf '\tpath = "%s";' "$_p")" \
	    -e "$(printf '\tallow.raw_sockets;')" "$JC" 2>&1)" 2
	cell N17 "the jail runs at that path" "$(jls -j $J path 2>&1)" "$_p"
	cell N17 "devfs at its dev" "$(devfs_at "$_p")" devfs
	cell N17 "jexec reaches it: what the chroot's script wrote" \
	    "$(jexec $J cat /etc/motd.template 2>&1)" $J
	cell N17 "pkg -j reaches it: its recipe's package (X9)" \
	    "$(pkg -j $J query %n jq 2>&1)" jq
	# V10 (m5-save-pkg): the running container saved, then its own
	# package, jq, upgraded in it; each snapshot beamed to the lake
	_from=$(($(wc -l </var/log/daemon.log) + 1))
	_l=$LC/${_h##*/}
	x "$SH" save $J
	_n=$(zfs list -H -r -t filesystem -o name "$_h" | wc -l | tr -d ' ')
	cell V10 "saved: every filesystem, kind save" \
	    "$(kinds_of "$_h" save)" "$_n $_n"
	cell V10 "the save beamed to the lake" "$(beamed) $(zfs list -H \
	    -t snapshot -o name -d 1 "$_l" 2>&1 | grep -c -- '-save$')" \
	    "beam converged 1"
	x "$SH" pkg $J
	cell V10 "upgraded: active again" "$(house_settled)" \
	    "house $J active $V-DATE-$J"
	cell V10 "every filesystem, kind pkg" "$(kinds_of "$_h" pkg)" \
	    "$_n $_n"
	# only a child's step writes its line in the log, not a call's
	# such as packages: the last, pkg's, where it had one to upgrade;
	# with none of its own, the create's last line would be last
	cell V10 "pkg -j ran, its own package to upgrade" \
	    "$(grep '^# ' "/var/log/shtetl/$J.log" | tail -1)" "# pkg"
	cell V10 "syslog: nothing of the save's or the pkg's" \
	    "$(tail -n "+$_from" /var/log/daemon.log | grep -c 'shtetl\[')" 0
	# N15: the daemon stopped, the jail runs on (ruled 2026-11-05)
	_jid=$(jls -j $J jid 2>&1)
	_from=$(($(wc -l </var/log/daemon.log) + 1))
	x service shtetl onestop
	cell N15 "the daemon stopped: the jail runs on" \
	    "$(jls -j $J name jid 2>&1)" "$J $_jid"
	# N14: started again, the running jail left as it is
	x service shtetl onestart
	sleep 5
	cell N14 "started again: active" "$(house_settled)" \
	    "house $J active $V-DATE-$J"
	cell N14 "the same jail, devfs mounted there once" \
	    "$(jls -j $J jid 2>&1) $(mount -p | awk -v d="$_p/dev" \
	    '$2 == d' | wc -l | tr -d ' ')" "$_jid 1"
	# any line: build run 9's start failed in ZFS, not as the house
	cell N14 "syslog: nothing from the daemon's stop and start" \
	    "$(tail -n "+$_from" /var/log/daemon.log | grep -c 'shtetl\[')" 0
	# N17: removed from its block, devfs with it
	x jail -f "$JC" -r $J
	_rc=$?
	cell N17 "jail -r: the jail gone, and its devfs" \
	    "$_rc $(jls -j $J jid 2>/dev/null)/$(devfs_at "$_p")" "0 /"
	# Q11: frozen, so that the queue never rolls it onto box's rolls
	# to come, which are s2app's
	x "$SH" freeze $J
	cell Q11 "s2web frozen" "$(house_settled)" "house $J stalled frozen"
}

# NAME's status line, once its version DS is there and it is settled:
# no more than 10 minutes, the roll the queue's to begin.
rolled_onto() {	# NAME DS
	_i=0
	while [ $_i -lt 120 ] && ! zfs list -H -o name "$2" >/dev/null 2>&1
	do
		sleep 5
		_i=$((_i + 1))
	done
	house_settled "$1"
}

# The house NAME's version roots on the run, by name, on one line.
versions() {	# NAME
	zfs get -H -o name,value -d 1 -t filesystem shtetl:house $RC |
	    awk -v j="$1" '$2 == j { printf "%s ", $1 }'
}

# The lines shtetl put in syslog since line FROM, its prefix gone.
said() {	# FROM
	tail -n "+$1" /var/log/daemon.log | grep 'shtetl\[' |
	    sed 's/.*shtetl\[[0-9]*\]: //'
}

# What zfs_rebase said in s2app's picker steps since line FROM of its
# log, the step's standard error being the log's (t-said).
picker_said() {	# FROM
	tail -n "+$1" "/var/log/shtetl/$J2.log" |
	    sed -n '/^# picker$/,/^# /p' | grep '^zfs_rebase: '
}

# s2app's recipe: www, its own data (m5-own-line), outside every version
# at /data/s2app/www and seen at /www through a view; scripts of its
# own, run once, at its create, so that its first save holds what they
# wrote and every roll's clone form replays it: its motd, operator's
# line of master.passwd (E16, W21), and 3 GiB no foundation version
# has, which make the first stream of a version of it long enough to
# cut (O19); pwd_mkdb's three files derived; a package. The derive
# script fails where the container holds /root/h20 (H20), and writes in
# www where it holds /root/y10 (Y10). With LINE, one more script.
app_recipe() {	# [LINE]
	_d=$CONF/containers/$J2
	put "$_d/recipe" 'pkg: jq' 'datasets {' '    www: /www' '}' 'derive {' \
	    '    etc/master.passwd: etc/pwd.db etc/spwd.db etc/passwd' '}'
	put "$_d/setup/motd.sh" "echo $J2 > /etc/motd.template"
	put "$_d/setup/op.sh" 'pw usermod operator -c s2app'
	put "$_d/setup/big.sh" \
	    'dd if=/dev/random of=/root/o19 bs=1m count=3072'
	put "$_d/derive/etc/master.passwd" \
	    'if [ -e /root/h20 ]; then exit 1; fi' \
	    'if [ -e /root/y10 ]; then echo y10 > /www/y10; fi' \
	    'pwd_mkdb -p -d /etc /etc/master.passwd'
	rm -f "$_d/setup/z.sh"
	if [ $# -gt 0 ]; then
		put "$_d/setup/z.sh" "$1"
	fi
}

# A container's roll (m5-roll), after house(): s2app made on box's
# newest version, then box rolled, its next version beamed to the run's
# copy, which s2app relies on; no foundation has packages, so s2app's
# replay meets nothing in var/db/pkg. H20's create, then W16.
hroll() {
	# rc's PATH and what etc/rc.d/shtetl adds to it
	_path=/sbin:/bin:/usr/sbin:/usr/bin:/usr/local/sbin:/usr/local/bin
	cell W16 "zfs_rebase where the daemon's PATH finds it" \
	    "$(env PATH=$_path sh -c 'command -v zfs_rebase >/dev/null' &&
	    echo yes || echo no)" yes
	# H20: a create whose last script fails, devfs and www's view (Y23)
	# mounted on the version: all of it released, and nothing left
	_from=$(($(wc -l </var/log/daemon.log) + 1))
	app_recipe 'exit 1'
	x "$SH" create $J2 --on $F
	cell H20 "a create failing at a script: no house, said once" \
	    "$(house_settled $J2)/$(said $_from)" \
	    "/house $J2: setup: z.sh: exited 1"
	cell H20 "nothing of it left, nor mounted" \
	    "$(versions $J2)/$(has $DA/$J2) $(mount -p | awk \
	    -v d="$(dir $RC)/" -v j=$J2 'index($2, d) == 1 &&
	    index($2, j) > 0' | wc -l | tr -d ' ')" "/no 0"
	cell Y23 "www's view was mounted for the scripts" \
	    "$(grep -q '^# view$' "/var/log/shtetl/$J2.log" && echo yes ||
	    echo no)" yes

	app_recipe
	x "$SH" create $J2 --on $F
	cell W16 "s2app made on box, active" "$(house_settled $J2)" \
	    "house $J2 active $V-DATE-$J2"
	# frozen until W16's roll, by hand, lifts it: the queue would roll
	# it at that roll's convergence (Q19 is the queue's roll)
	x "$SH" freeze $J2
	_old=$(versions $J2 | tr -d ' ')
	_ap=$(dir $RC)/$J2
	cell W16 "box rolled" "$(ask roll)" "foundation $F idle $V-DATE-update"
	_n=$(newest $FD)
	_nv=${_n#*@}
	_nv=${_nv%-update}-$J2
	cell W16 "its next version beamed to the run's copy" \
	    "$(beamed) $(has "$RD@${_n#*@}")" "beam converged yes"

	# W16: what the container writes, in its root and in www; rolled by
	# shtetl roll, which lifts the freeze
	x jexec $J2 sh -c 'echo w16 > /root/w16; echo t > /www/t'
	_ns=$(zfs list -H -t snapshot -d 1 -o name "$_old" | wc -l | tr -d ' ')
	_from=$(($(wc -l </var/log/daemon.log) + 1))
	_t=$(date +%s)
	x "$SH" roll $J2 </dev/null
	cell W16 "rolled: active" "$(house_settled $J2)" \
	    "house $J2 active $V-DATE-$J2"
	down W16 $_t
	cell W16 "on a clone of the run's copy at the next version" \
	    "$(prop origin $RC/$_nv 2>&1) $(dir $RC/$_nv 2>&1)" \
	    "$RD@${_n#*@} $_ap"
	cell W16 "what the container wrote, carried over" \
	    "$(jexec $J2 cat /root/w16 2>&1)" w16
	cell Y2 "www no dataset of the version; what was written there kept" \
	    "$(has $RC/$_nv/www) $(cat "$(dir $DA/$J2/www)/t" 2>&1)" "no t"
	cell W16 "its package, carried over" \
	    "$(pkg -j $J2 query %n jq 2>&1)" jq
	cell W16 "what its script wrote, carried over" \
	    "$(jexec $J2 cat /etc/motd.template 2>&1)" $J2
	cell W16 "the jail at its path, devfs there once" \
	    "$(jls -j $J2 path 2>&1) $(mount -p | awk -v d="$_ap/dev" \
	    '$2 == d' | wc -l | tr -d ' ')" "$_ap 1"
	cell W16 "its snapshots: the saves but the last, then the update" \
	    "$(zfs list -H -t snapshot -d 1 -o name $RC/$_nv | wc -l |
	    tr -d ' ') $(prop shtetl:kind "$(newest $RC/$_nv)")" \
	    "$((_ns + 1)) update"
	cell W16 "every filesystem, an update snapshot" \
	    "$(kinds_of $RC/$_nv update 2>/dev/null |
	    awk '{ print ($1 == $2 && $1 > 0) }')" 1
	cell W16 "no stall left, nothing of zfs_rebase's set" \
	    "$(zfs get -H -r -s local -o value shtetl:stall,zfs_rebase:tag \
	    $RC/$_nv "$_old" 2>/dev/null | wc -l | tr -d ' ')" 0
	cell W16 "the run's copy unmounted" "$(prop mounted $RD)" no
	# the run keeps 1: the old version pruned once its copy on the lake
	# has its final save; the new one on the lake
	cell W16 "beamed: the old pruned from the run, the new on the lake" \
	    "$(beamed) $(has "$_old") $(has $LC/$_nv)" \
	    "beam converged no yes"
	cell W16 "syslog: nothing of the roll's or the prune's" \
	    "$(said $_from | wc -l | tr -d ' ')" 0
	# s2app's second version, the lake's alone after Q19 (revert)
	AV2=$_nv
	AF2=${_n#*@}

	# Q19 (m5-queue): box's next version arriving on the run, s2app
	# rolled onto it by itself, asked at the convergence's end
	_from=$(($(wc -l </var/log/daemon.log) + 1))
	cell Q19 "box rolled again" "$(ask roll)" \
	    "foundation $F idle $V-DATE-update"
	_n=$(newest $FD)
	_nv=${_n#*@}
	_nv=${_nv%-update}-$J2
	cell Q19 "s2app rolled onto it by itself" \
	    "$(rolled_onto $J2 $RC/$_nv)" "house $J2 active $V-DATE-$J2"
	cell Q19 "its root a clone of the run's copy at it" \
	    "$(prop origin $RC/$_nv 2>&1)" "$RD@${_n#*@}"
	cell Q19 "what the container wrote, carried over again" \
	    "$(jexec $J2 cat /root/w16 2>&1)" w16
	cell Q19 "syslog: nothing of it" \
	    "$(said $_from | wc -l | tr -d ' ')" 0
	AV3=$_nv
	AF3=${_n#*@}
}

# s2app down for CELL's roll or restore, asked at T until it was active
# again, its jail stopped for all of it (plan 16).
down() {	# CELL T
	echo "time $1: $J2 down $(($(date +%s) - $2)) s"
}

# While s2app's restore of the lake's version V is beamed: 0 once the
# stream that makes its top on the run, the first, is under way; 1 when
# the restore is past the beam before that was seen.
streaming() {	# V
	while :; do
		_l=$("$SH" status 2>&1)
		case $_l in
		*"beam converging send $LC/$1@"*)
			return 0
			;;
		*"house $J2 restoring beam"*)
			sleep 0.1
			;;
		*)
			return 1
			;;
		esac
	done
}

# NAME's status line once it is stalled, no more than 10 minutes: the
# queue's roll the one to stall it.
stalled() {	# NAME
	_i=0
	while [ $_i -lt 120 ] &&
	    ! "$SH" status 2>&1 | grep -q "^house $1 stalled "; do
		sleep 5
		_i=$((_i + 1))
	done
	house_settled "$1"
}

# shtetl roll s2app from a terminal, a tmux pane, which the command's
# exit and status are left on.
attend() {
	tm new-session -d -s roll -x 160 -y 50 \
	    "$SH roll $J2; echo shtetl-exit \$?; sleep 3600"
	sleep 2
}

# The pane's roll: "picker" once the picker is up, its frame drawn in
# the pane, no more than 20 minutes; else s2app's status line. The
# step "picker" begins with zfs_rebase -c's own checks, and a stop that
# lands in them is lost: zfs_rebase takes the SIGTERM as a flag, opens
# the picker all the same and waits on it (m5-box's second run).
at_picker() {
	_i=0
	while [ $_i -lt 240 ]; do
		_l=$("$SH" status 2>&1 | grep "^house $J2 " |
		    grep -v "^house $J2 queued ")
		case $_l in
		*" rolling picker")
			if tm capture-pane -p -t roll |
			    grep -q 'zfs_rebase: conflicts'; then
				echo picker
				return 0
			fi
			;;
		*" rolling "*)
			;;
		*)
			break
			;;
		esac
		sleep 5
		_i=$((_i + 1))
	done
	echo "$_l"
}

# The pane's roll after the picker's keys: s2app's status line once it is
# over, no more than 20 minutes. A picker still up after a minute has
# refused its write: the pane shown, and the picker quit, its answers
# discarded (q asks, with answers unsaved).
attended_end() {
	_i=0
	while [ $_i -lt 240 ]; do
		_l=$("$SH" status 2>&1 | grep "^house $J2 " |
		    grep -v "^house $J2 queued ")
		case $_l in
		*" rolling picker")
			if [ $_i -eq 12 ]; then
				tm capture-pane -p -t roll >&2
				tm send-keys -t roll q
				sleep 1
				tm send-keys -t roll d
			fi
			;;
		*" rolling "*)
			;;
		*)
			break
			;;
		esac
		sleep 5
		_i=$((_i + 1))
	done
	echo "$_l" | sed -E "s/$DATE/DATE/"
}

# The root of s2app's version placed at its path: its active one, while
# the prune has yet to take another.
active() {
	zfs list -H -o name,mountpoint -d 1 -t filesystem $RC |
	    awk -v m="$(dir $RC)/$J2" '$2 == m { print $1 }'
}

# What s2app holds of what was written in it: /root/w16 and /www/t
# (W16's), /root/after and /www/u (after Q19), each there or not.
held() {
	jexec $J2 sh -c 'for f in /root/w16 /www/t /root/after /www/u; do
	    [ -e $f ] && printf "%s " $f; done'
}

# s2php's recipe (m5-nest): s2app's www required, which its jail sees
# read-only, and its own php placed in it, at /www/php; no script, no
# package.
php_recipe() {
	put "$CONF/containers/$J3/recipe" 'requires {' "    $J2 {" \
	    '        www: /www' '    }' '}' 'datasets {' '    php: /www/php' '}'
	# N22: an address of its own, on the card shtetl.conf names
	put "$CONF/containers/$J3/jail.options" 'ip4 = new;' \
	    'ip4.addr = "10.99.0.2/32";'
}

# A restore to a save (sprint 3, step 13, RS19), on s2app as the revert
# leaves it, rolled: a file in its root, in its usr/local and in its www,
# saved, each written over, two saves more, then back to the first.
resave() {
	_from=$(($(wc -l </usr/local/log/daemon.log) + 1))
	x jexec $J2 sh -c 'for d in /root /usr/local /www; do
	    echo a > $d/rs; done'
	x "$SH" save $J2
	_s=$(newest $RC/$AV3)
	_s=${_s#*@}
	sleep 2
	x jexec $J2 sh -c 'for d in /root /usr/local /www; do
	    echo b > $d/rs; done'
	x "$SH" save $J2
	sleep 2
	x "$SH" save $J2
	cell RS19 "three saves, the newest on the lake" \
	    "$(beamed) $(prop guid "$(newest $LC/$AV3)")" \
	    "beam converged $(prop guid "$(newest $RC/$AV3)")"
	x "$SH" restore $J2 "$_s"
	cell RS19 "back to the first: active, not frozen" \
	    "$(house_settled $J2)" "house $J2 active $V-DATE-$J2"
	cell RS19 "the jail up, the files as they were" \
	    "$(jexec $J2 cat /root/rs /usr/local/rs /www/rs 2>&1 |
	    tr '\n' ' ')" "a a a "
	cell RS19 "what came after gone from the run, no mark left" \
	    "$(newest $RC/$AV3) $(newest $RC/$AV3/usr/local) $(newest \
	    $DA/$J2/www) $(prop shtetl:back $RC/$AV3)" \
	    "$RC/$AV3@$_s $RC/$AV3/usr/local@$_s $DA/$J2/www@$_s -"
	cell RS19 "converged: the lake's copies followed" \
	    "$(beamed) $(newest $LC/$AV3) $(newest $LC/$AV3/usr/local) $(newest \
	    $LDA/$J2/www) $(prop shtetl:lakeback $RC/$AV3)" \
	    "beam converged $LC/$AV3@$_s $LC/$AV3/usr/local@$_s $LDA/$J2/www@$_s -"
	x "$SH" save $J2
	cell RS19 "the next save sent onto them" \
	    "$(beamed) $(prop guid "$(newest $LC/$AV3)") $(prop guid \
	    "$(newest $LDA/$J2/www)")" \
	    "beam converged $(prop guid "$(newest $RC/$AV3)") $(prop guid \
	    "$(newest $DA/$J2/www)")"
	cell RS19 "syslog: nothing" "$(said $_from | wc -l | tr -d ' ')" 0
}

# Whether DIR is a directory: yes or no.
isdir() {	# DIR
	[ -d "$1" ] && echo yes || echo no
}

# Whether the jail NAME may write FILE: rw, or ro where it is refused.
rw() {		# NAME FILE
	jexec "$1" sh -c "echo x > $2" 2>/dev/null && echo rw || echo ro
}

# While s2app is restored: "house s2php held s2app" once that is s2php's
# status; else s2php's line once s2app is past the restore unseen.
held_seen() {
	while :; do
		_l=$("$SH" status 2>&1)
		case $_l in
		*"house $J3 held $J2"*)
			echo "house $J3 held $J2"
			return 0
			;;
		*"house $J2 restoring"*)
			sleep 0.5
			;;
		*)
			echo "$_l" | grep "^house $J3 " |
			    grep -v "^house $J3 queued "
			return 1
			;;
		esac
	done
}

# A revert (m5-revert, O30), after Q19: s2app's second version, W16's,
# which the lake alone holds (the run keeps 1), restored over its third,
# Q19's, once something is written in its root and its www and saved.
# First s2php is made, nested in s2app's www (m5-nest), after Q19, so
# that the www the revert goes back to, Q19's final save, has no php
# directory: P7.7's case. s2app's running jail is given the view at
# once, and a stop and start of it by hand after that is clean (NS26).
# Then the restore's first stream, which holds s2app's 3 GiB, cut by the
# daemon's stop: the start takes the partial version away (O19, O12's
# box half). Asked again, without --stop-nested: refused at the check,
# both jails up (NS34). Asked with it: s2php held, frozen on W16's
# version, www rolled back along its line, the third destroyed on the
# run and then the lake at the convergence, the lake's www trimmed (O16,
# O30, Y24, NS34); then shtetl roll, a fresh build onto box's third
# version under the third version's name.
revert() {
	_ap=$(dir $RC)/$J2
	_q19=$(newest $DA/$J2/www)
	_g3=$(prop guid "$RD@$AF3")
	# NS34's pair: s2php made; s2app given the view when next idle,
	# its jail not restarted (NS26); s2php frozen, so that the queue
	# leaves it at box's rolls to come
	php_recipe
	_from=$(($(wc -l </var/log/daemon.log) + 1))
	_jid=$(jls -j $J2 jid 2>&1)
	x "$SH" create $J3 --on $F
	cell NS17 "s2php made on box, its php placed in s2app's www" \
	    "$(house_settled $J3) $(prop shtetl:in $DA/$J3/php) $(prop \
	    shtetl:at $DA/$J3/php)" "house $J3 active $V-DATE-$J3 $J2:www php"
	cell N22 "s2php's address on the card, and in its jail alone" \
	    "$(ifconfig $CARD | grep -c 'inet 10.99.0.2 ') $(jexec $J3 \
	    ifconfig | grep -c 'inet ')" "1 1"
	cell NS26 "s2app given the view by a job of its own, not restarted" \
	    "$(house_settled $J2) $(grep -c '^# views$' \
	    "/var/log/shtetl/$J2.log") $([ "$(jls -j $J2 jid 2>&1)" = \
	    "$_jid" ] && echo same || echo new)" \
	    "house $J2 active $V-DATE-$J2 1 same"
	x jexec $J3 sh -c 'echo a > /www/php/a'
	cell NS5 "what s2php writes in www/php, s2app's jail sees, read-only" \
	    "$(jexec $J2 cat /www/php/a 2>&1) $(rw $J2 /www/php/b)" "a ro"
	cell NS4 "s2php sees s2app's www read-only, its own read-write" \
	    "$(rw $J3 /www/x) $(rw $J3 /www/php/c)" "ro rw"
	_blk=/etc/jail.conf.d/$J2.conf
	cell NS26 "s2app's block names the view" "$(grep -cF \
	    "\"$(dir $DA/$J3/php) $_ap/www/php nullfs ro 0 0\"" "$_blk")" 1
	x jail -f "$_blk" -r $J2
	cell NS26 "s2app stopped by hand: no view or devfs left in its root" \
	    "$(mount -p | awk -v r="$_ap/" 'index($2, r) == 1 &&
	    ($3 == "nullfs" || $3 == "devfs")' | wc -l | tr -d ' ')" 0
	x jail -f "$_blk" -cm $J2
	cell NS26 "started again by hand: the view there" \
	    "$(jexec $J2 cat /www/php/a 2>&1)" a
	x service shtetl onestop
	x jail -f /etc/jail.conf.d/$J3.conf -r $J3
	x jail -f "$_blk" -r $J2
	x service shtetl onestart
	until "$SH" status 2>/dev/null | grep -q "^house $J3 active "; do
		sleep 2
	done
	cell OR2 "started again: s2app's jail, then s2php's, which needs it" \
	    "$([ "$(jls -j $J2 jid)" -lt "$(jls -j $J3 jid)" ] && echo yes)" \
	    yes
	_w=$(dir $DA/$J2/www)
	cell NS34 "the php directory in s2app's www, not in Q19's save" \
	    "$(isdir "$_w/php") $(isdir "$_w/.zfs/snapshot/${_q19#*@}/php")" \
	    "yes no"
	x "$SH" freeze $J3
	cell NS34 "s2php frozen" "$(house_settled $J3)" \
	    "house $J3 stalled frozen"
	cell NS34 "syslog: nothing" "$(said $_from | wc -l | tr -d ' ')" 0
	x jexec $J2 sh -c 'echo after > /root/after; echo u > /www/u'
	x "$SH" save $J2
	cell O30 "saved, beamed: W16's version the lake's alone" \
	    "$(beamed) $(has $RC/$AV2) $(has $LC/$AV2) $(has $LC/$AV3)" \
	    "beam converged no yes yes"
	cell Y24 "the save's www on the lake, on Q19's version's line" \
	    "$(zfs get -H -r -t snapshot -o value shtetl:on $LDA/$J2/www |
	    grep -cx "$_g3")" 1

	# O19: stopped while the stream is under way, as a crash would: once
	# the receive has made the version's top, which the status's send
	# can be ahead of (build run 2026-12-23)
	x "$SH" restore $J2 $AV2
	if streaming $AV2; then
		_i=0
		until zfs list -H -o name $RC/$AV2 >/dev/null 2>&1 ||
		    [ $_i -ge 100 ]; do
			sleep 0.1
			_i=$((_i + 1))
		done
		kill -TERM "$(cat /var/run/shtetl.pid)"
	else
		echo "O19: no stream seen: $("$SH" status 2>&1 | tr '\n' ' ')"
	fi
	daemon_down
	cell O19 "the stream cut: a receive to resume on the version's top" \
	    "$(prop receive_resume_token $RC/$AV2 2>&1 | cut -c1-2)" 1-
	# either way is the box's to show (Z19's note); the marker holds
	echo "O19: the cut top's shtetl:house, its source:" \
	    "$(zfs get -H -o value,source shtetl:house $RC/$AV2 2>&1)"
	cell O19 "the marker names it" "$(prop shtetl:making $RC/$AV3)" \
	    "$RC/$AV2"
	_from=$(($(wc -l </var/log/daemon.log) + 1))
	x service shtetl onestart
	sleep 5
	cell O19 "started again: active on Q19's version" \
	    "$(house_settled $J2)" "house $J2 active $V-DATE-$J2"
	cell O19 "the partial version gone, the marker let go" \
	    "$(has $RC/$AV2) $(prop shtetl:making $RC/$AV3)" "no -"
	cell O19 "no receive to resume on the run" \
	    "$(zfs get -H -r -o value receive_resume_token $RC |
	    grep -cv '^-$')" 0
	cell O19 "the jail on Q19's version, as it was" \
	    "$(jls -j $J2 path 2>&1) $(held)" \
	    "$_ap /root/w16 /www/t /root/after /www/u "
	cell NS34 "s2php untouched by the cut restore" \
	    "$(house_settled $J3)" "house $J3 stalled frozen"
	cell O19 "syslog: nothing" "$(said $_from | wc -l | tr -d ' ')" 0

	# NS34: asked again, without --stop-nested: refused at the check
	_from=$(($(wc -l </var/log/daemon.log) + 1))
	_jid=$(jls -j $J3 jid 2>&1)
	x "$SH" restore $J2 $AV2
	cell NS34 "refused without --stop-nested: s2app as it was" \
	    "$(house_settled $J2)" "house $J2 active $V-DATE-$J2"
	cell NS34 "syslog: the refusal, naming s2php and www/php" \
	    "$(said $_from | grep -cxF "house $J2: nested: $J3 sees www/php, \
which the version predates: restore with --stop-nested")" 1
	cell NS34 "both jails up, s2php's never stopped" \
	    "$(jls -j $J2 name 2>&1) $(jls -j $J3 name 2>&1) $([ "$(jls -j \
	    $J3 jid 2>&1)" = "$_jid" ] && echo same || echo new)" \
	    "$J2 $J3 same"

	# O30: asked again, with --stop-nested
	_from=$(($(wc -l </var/log/daemon.log) + 1))
	_bfrom=$(($(wc -l <$BEAMLOG) + 1))
	x "$SH" restore $J2 $AV2 --stop-nested
	_held=$(held_seen)
	cell O30 "restored: frozen" "$(house_settled $J2)" \
	    "house $J2 stalled frozen"
	cell NS34 "s2php held while s2app was reverted" "$_held" \
	    "house $J3 held $J2"
	cell Y24 "www rolled back along its line to Q19's save, no marker" \
	    "$(newest $DA/$J2/www) $(prop shtetl:trim $DA/$J2/www)" "$_q19 -"
	cell NS34 "s2php's jail stopped and started again, by its own job" \
	    "$(house_settled $J3) $(grep -c '^# restart$' \
	    "/var/log/shtetl/$J3.log") $([ "$(jls -j $J3 jid 2>&1)" != \
	    "$_jid" ] && echo new || echo same)" \
	    "house $J3 stalled frozen 1 new"
	cell NS34 "both jails up, both views there, the php directory again" \
	    "$(jls -j $J2 name 2>&1) $(jls -j $J3 name 2>&1) $(jexec $J2 \
	    cat /www/php/a 2>&1) $(rw $J3 /www/php/d) $(rw $J3 /www/y) $(isdir \
	    "$(dir $DA/$J2/www)/php")" "$J2 $J3 a rw ro yes"
	cell O30 "on W16's version, shtetl:stall frozen there" \
	    "$(active) $(prop shtetl:stall $RC/$AV2)" "$RC/$AV2 frozen"
	cell O16 "a clone of box's copy at W16's foundation version" \
	    "$(prop origin $RC/$AV2)" "$RD@$AF2"
	cell O16 "the jail started on it: what W16's held, not after" \
	    "$(jls -j $J2 path 2>&1) $(devfs_at "$_ap") $(held)" \
	    "$_ap devfs /root/w16 /www/t "
	cell O30 "converged: Q19's version gone from both spaces" \
	    "$(beamed) $(has $RC/$AV3) $(has $LC/$AV3)" \
	    "beam converged no no"
	cell O30 "pruned on the run, then on the lake" \
	    "$(tail -n "+$_bfrom" $BEAMLOG | grep -x -e "# prune $RC/$AV3" \
	    -e "# prune $LC/$AV3" | tr '\n' ' ')" \
	    "# prune $RC/$AV3 # prune $LC/$AV3 "
	cell Y24 "the lake's www trimmed to the run's at the convergence" \
	    "$(prop guid "$(newest $LDA/$J2/www)") $(zfs get -H -r -t snapshot \
	    -o value shtetl:on $LDA/$J2/www | grep -cx "$_g3")" \
	    "$(prop guid "$(newest $DA/$J2/www)") 0"
	cell O30 "the lake's copy given the restore's update snapshot" \
	    "$(prop guid "$(newest $LC/$AV2)") $(prop shtetl:kind \
	    "$(newest $LC/$AV2)")" "$(prop guid "$(newest $RC/$AV2)") update"
	cell O30 "box's second and third versions kept on the run's copy" \
	    "$(has "$RD@$AF2") $(has "$RD@$AF3")" "yes yes"
	cell O30 "syslog: nothing" "$(said $_from | wc -l | tr -d ' ')" 0

	# O30: rolled, by hand, the freeze lifted
	_from=$(($(wc -l </var/log/daemon.log) + 1))
	_t=$(date +%s)
	x "$SH" roll $J2 </dev/null
	cell O30 "shtetl roll: active" "$(house_settled $J2)" \
	    "house $J2 active $V-DATE-$J2"
	down O30 $_t
	cell O30 "a fresh build onto box's third version, under its name" \
	    "$(active) $(prop origin $RC/$AV3 2>&1)" "$RC/$AV3 $RD@$AF3"
	cell O30 "from W16's saves: what came after Q19 gone" "$(held)" \
	    "/root/w16 /www/t "
	cell O30 "beamed: a new copy on the lake, W16's pruned from the run" \
	    "$(beamed) $(prop guid "$(newest $LC/$AV3)") $(has $RC/$AV2)" \
	    "beam converged $(prop guid "$(newest $RC/$AV3)") no"
	cell O30 "syslog: nothing" "$(said $_from | wc -l | tr -d ' ')" 0
}

# The users of s2app's pwd.db, operator, www and e16, with their gecos,
# then master.passwd's: the same where pwd_mkdb made the one of the
# other.
users() {
	echo "$(jexec $J2 getent passwd operator www e16 | cut -d: -f1,5 |
	    tr '\n' ' ')/ $(jexec $J2 awk -F: '$1 == "operator" ||
	    $1 == "www" || $1 == "e16" { printf "%s:%s ", $1, $8 }' \
	    /etc/master.passwd)"
}

# What users() reads when operator's line is s2app's, www's box's and
# e16 is there, in both files.
USERS='operator:s2app www:box-www e16:e16 '
USERS="$USERS/ $USERS"

# box's patch of etc/master.passwd: www's line changed, and with WORD
# operator's to box-WORD.
passwd() {	# [WORD]
	patch 3-passwd.patch etc/master.passwd \
	    "s/World Wide Web Owner/box-www/${1:+;s/System &/box-$1/}"
}

# Conflicts in etc on real ZFS (m5-derivations, m5-owned, m5-quiet),
# after revert. box rolled twice more by update rolls, its patch of
# master.passwd changing a line at each. The first changes www's line.
# s2app, whose create changed operator's line and which adds a user
# after, meets it in the files pwd_mkdb makes, so its derive script is
# run: it fails first, in the queue's roll (H20), then writes in www,
# which it sees read-only (Y10), then does its work, rolled by hand
# (E16): master.passwd merged by -m, its derived files kept and remade.
# Then s2app frozen through box's next version, which changes operator's
# line too (Q11), that version shown queued for it in status (ST6), and
# rolled from a terminal: the picker at the root's conflicts gate, the
# daemon stopped there and started again (W21); the queue's roll stalls
# on the same conflict; rolled from the terminal again, the person
# answering master.passwd from (E10), and what reached the terminal
# (W19).
conflicts() {
	_ap=$(dir $RC)/$J2
	_hl=/var/log/shtetl/$J2.log
	x jexec $J2 pw useradd e16 -c e16 -s /usr/sbin/nologin
	x jexec $J2 touch /root/h20

	# E16
	_from=$(($(wc -l </var/log/daemon.log) + 1))
	_lfrom=$(($(wc -l <"$_hl") + 1))
	passwd
	cell E16 "box rolled, www's line changed" "$(ask roll)" \
	    "foundation $F idle $V-DATE-update"
	_n=$(newest $FD)
	_nv=${_n#*@}
	_nv=${_nv%-update}-$J2
	_old=$(active)

	# H20: the script failing in the chroot, devfs mounted on the new
	# version's dev: the version destroyed all the same, devfs
	# released, the old version's jail started again, stalled
	_why='derive: etc/master.passwd: exited'
	cell H20 "the queue's roll stalled at the derive script" \
	    "$(stalled $J2)" "house $J2 stalled $_why 1"
	cell H20 "the stall on the old version, said once" \
	    "$(prop shtetl:stall "$_old") / $(said $_from)" \
	    "$_why 1 / house $J2: $_why 1"
	cell H20 "the new version destroyed, nothing mounted at its path" \
	    "$(has $RC/$_nv) $(mount -p | awk -v d="$(dir $RC)/$_nv" \
	    '$2 == d || index($2, d "/") == 1' | wc -l | tr -d ' ')" "no 0"
	cell H20 "the old version's jail started again" \
	    "$(jls -j $J2 path 2>&1) $(devfs_at "$_ap")" "$_ap devfs"
	cell H20 "the run's copy unmounted" "$(prop mounted $RD)" no
	# www's view was mounted for the script, read-only, and went with
	# the version, released before ZFS unmounted it
	cell Y23 "www's view mounted for the script, then released" \
	    "$(tail -n "+$_lfrom" "$_hl" | grep -q '^# view$' && echo yes ||
	    echo no) $(mount -p | awk -v d="$(dir $RC)/$_nv/" \
	    '$3 == "nullfs" && index($2, d) == 1' | wc -l | tr -d ' ')" \
	    "yes 0"

	# Y10: the script writes into www, which a roll sees read-only:
	# refused there, the roll stalled as H20's, nothing written in www
	x jexec $J2 sh -c 'rm /root/h20; touch /root/y10'
	_lfrom=$(($(wc -l <"$_hl") + 1))
	x "$SH" roll $J2 </dev/null
	cell Y10 "stalled at the script that writes into www" \
	    "$(house_settled $J2 | sed -E 's/exited [0-9]+/exited N/')" \
	    "house $J2 stalled $_why N"
	cell Y10 "the view refused it: a read-only file system" \
	    "$(tail -n "+$_lfrom" "$_hl" |
	    grep -q 'Read-only file system' && echo yes || echo no)" yes
	cell Y10 "nothing in www, the old version's jail started again" \
	    "$([ -e "$(dir $DA/$J2/www)/y10" ] && echo y10)/$(jls -j $J2 \
	    path 2>&1)" "/$_ap"

	# E16: the script left to its work
	x jexec $J2 rm /root/y10
	_from=$(($(wc -l </var/log/daemon.log) + 1))
	_lfrom=$(($(wc -l <"$_hl") + 1))
	x "$SH" roll $J2 </dev/null
	cell E16 "s2app rolled onto it, the stall cleared" \
	    "$(house_settled $J2) $(active)" \
	    "house $J2 active $V-DATE-$J2 $RC/$_nv"
	cell E16 "pwd_mkdb run once in its chroot" \
	    "$(tail -n "+$_lfrom" "$_hl" | grep '^# derive: ')" \
	    "# derive: etc/master.passwd"
	cell E16 "pwd.db what pwd_mkdb made of the merged master.passwd" \
	    "$(users)" "$USERS"
	cell E16 "syslog: nothing" "$(said $_from | wc -l | tr -d ' ')" 0

	# Q11: frozen, held through box's next version
	x "$SH" freeze $J2
	_old=$(active)
	passwd op
	cell Q11 "box rolled, operator's line changed" "$(ask roll)" \
	    "foundation $F idle $V-DATE-update"
	_n=$(newest $FD)
	_nv=${_n#*@}
	_nv=${_nv%-update}-$J2
	cell Q11 "s2app frozen through its arrival, on its version" \
	    "$(beamed) $(house_settled $J2) $(versions $J2)" \
	    "beam converged house $J2 stalled frozen $_old "
	_st=$("$SH" status $J2 2>&1)
	_rc=$?
	cell ST6 "status s2app: its line, then box's new version queued" \
	    "$(echo $_st) $_rc" \
	    "house $J2 stalled frozen house $J2 queued ${_n#*@} 0"

	# W21: rolled from a terminal, stopped at the root's gate
	_lfrom=$(($(wc -l <"$_hl") + 1))
	attend
	cell W21 "shtetl roll from a terminal: the picker" "$(at_picker)" \
	    picker
	cell W21 "the root a clone at its conflicts gate, no shtetl:house" \
	    "$(prop origin $RC/$_nv) $(prop zfs_rebase:phase $RC/$_nv)" \
	    "$RD@${_n#*@} conflicts"
	cell W21 "... no shtetl:house, the marker naming it" \
	    "$(prop shtetl:house $RC/$_nv) $(prop shtetl:making $_old)" \
	    "- $RC/$_nv"
	echo "W21: the terminal at the picker:"
	tm capture-pane -p -t roll
	x service shtetl onestop
	cell W21 "stopped: the clone and its run left" \
	    "$(prop zfs_rebase:phase $RC/$_nv)" conflicts
	tm kill-session -t roll
	_from=$(($(wc -l </var/log/daemon.log) + 1))
	x service shtetl onestart
	# the start: the jail, the run aborted, the clone destroyed, the
	# marker let go; then the queue's roll onto the same version, from
	# no terminal, which stalls at the same conflict and is undone
	cell W21 "started again; the queue's roll stalled at the conflict" \
	    "$(stalled $J2)" "house $J2 stalled replay: exited 1"
	cell W21 "no clone, no run, the marker let go" \
	    "$(has $RC/$_nv) $(zfs get -H -r -s local -o value \
	    zfs_rebase:tag $RC | wc -l | tr -d ' ') $(prop shtetl:making \
	    $_old)" "no 0 -"
	cell W21 "aborted twice: by the start, then by the undo" \
	    "$(tail -n "+$_lfrom" "$_hl" | grep -c '^# abort$')" 2
	cell W21 "the jail on the old version" \
	    "$(jls -j $J2 path 2>&1) $(versions $J2)" "$_ap $_old "
	cell W21 "syslog: the queue's stall alone" "$(said $_from)" \
	    "house $J2: replay: exited 1"

	# E10, W19: rolled from the terminal again, the picker answered
	_from=$(($(wc -l </var/log/daemon.log) + 1))
	_lfrom=$(($(wc -l <"$_hl") + 1))
	_t=$(date +%s)
	attend
	cell E10 "shtetl roll from a terminal again: the picker" \
	    "$(at_picker)" picker
	echo "E10: the terminal at the picker:"
	tm capture-pane -p -t roll
	cell E10 "master.passwd on its list" "$(tm capture-pane -p -t roll |
	    grep -q 'etc/master\.passwd' && echo yes || echo no)" yes
	# its first row, where the cursor starts: from, then written
	tm send-keys -t roll f
	sleep 1
	tm send-keys -t roll w
	cell E10 "answered from and written: rolled" "$(attended_end)" \
	    "house $J2 active $V-DATE-$J2"
	down E10 $_t
	sleep 2
	echo "E10: the terminal after:"
	tm capture-pane -p -t roll -S -100
	cell W19 "the terminal: exit 0, none of zfs_rebase's lines" \
	    "$(tm capture-pane -p -t roll -S -100 | grep -c zfs_rebase) $(tm \
	    capture-pane -p -t roll -S -100 | grep -o 'shtetl-exit [0-9]*')" \
	    "0 shtetl-exit 0"
	cell W19 "s2app's log: zfs_rebase's words at the picker, no advice" \
	    "$(picker_said $_lfrom | grep -c -e 'zfs_rebase -' \
	    -e 'continue with' -e 'zfs inherit') $(picker_said $_lfrom |
	    grep -c ' is the rebased tree, unmounted$')" "0 1"
	tm kill-server
	cell E10 "the answer placed before pwd_mkdb: operator's from s2app" \
	    "$(users)" "$USERS"
	cell E10 "pwd_mkdb run once, after the picker" \
	    "$(tail -n "+$_lfrom" "$_hl" | grep -e '^# picker$' \
	    -e '^# derive: ' | tr '\n' ' ')" \
	    "# picker # derive: etc/master.passwd "
	cell E10 "on box's newest version" "$(active) $(prop origin \
	    $RC/$_nv)" "$RC/$_nv $RD@${_n#*@}"
	cell E10 "syslog: nothing" "$(said $_from | wc -l | tr -d ' ')" 0
}

. "$BD/tui.sh"

mkdir -p "$BD/results" || exit 2
OUT=$BD/results/build-$(date -u +%Y%m%dT%H%M%SZ).log
LOGFROM=$(($(cat /var/log/daemon.log 2>/dev/null | wc -l) + 1))
BEAMFROM=$(($(cat $BEAMLOG 2>/dev/null | wc -l) + 1))
trap 'pool_down; exit 130' INT TERM
{
	echo "shtetl $(git -C "$TOP" rev-parse --short HEAD 2>/dev/null)" \
	    "build on $(hostname -s) $(date -u +%Y-%m-%dT%H:%M:%SZ)"
	echo "host: $(uname -rm)"
	echo "branch: $BRANCH from $GITURL"
	echo
	if x make -C "$TOP" install && pool_up &&
	    x service shtetl onestart; then
		sleep 5
		rolls
		house
		hroll
		revert
		resave
		conflicts
		tui
	else
		echo "FAIL setup: make install, the pool, the daemon"
	fi
	pool_down
	echo
	# a roll's own output is its log's (m3-logs); syslog has a line
	# for each roll that fails
	echo "syslog, daemon.log from the run's start:"
	tail -n "+$LOGFROM" /var/log/daemon.log | grep 'shtetl\['
	echo
	echo "the last roll's log, /var/log/shtetl/$F.log, its step lines:"
	grep '^# ' "/var/log/shtetl/$F.log"
	echo
	echo "the beam's log, $BEAMLOG, from the run's start:"
	tail -n "+$BEAMFROM" $BEAMLOG
	echo
	echo "s2app's log, /var/log/shtetl/$J2.log, its step lines:"
	grep -e '^# ' -e '^shtetl' -e 'failed' "/var/log/shtetl/$J2.log"
	echo
	echo "s2app's log, its last lines:"
	tail -n 60 "/var/log/shtetl/$J2.log"
	echo
	echo "s2php's log, /var/log/shtetl/$J3.log:"
	cat "/var/log/shtetl/$J3.log"
} >"$OUT" 2>&1
ok=$(grep -c '^ok ' "$OUT")
failed=$(grep -c '^FAIL ' "$OUT")
echo "== $ok ok, $failed failed" >>"$OUT"
cat "$OUT"
send "build: $ok ok, $failed failed" "$OUT"
[ "$failed" = 0 ]
