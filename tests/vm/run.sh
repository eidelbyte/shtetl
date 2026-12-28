#!/bin/sh
# tests/vm/run.sh -- M6 on a machine of its own (m6-vm): shtetl-sys,
# which tests/box/sysvm.sh makes, its zroot holding shtetl's spaces,
# since a system's versions must be on the pool the loader boots. A
# system, s2sys, is made on the foundation box and activated from the
# image's own root, which no house owns, and the machine comes up on it;
# s2sys is rolled through outer space onto box's next version, and the
# machine comes up on that; it is rolled again where its packages cannot
# be had, and the machine comes back up on the version it had. The cells
# of tests/MATRIX.md that name m6-vm: SY1 booted, OS1, OS4, OS8, OS11,
# OS12 and OS14, with SY2, SY12, OS19 and OS20 on a real pool.
#
# Each act that reboots ends the process that asked it, so the run is
# five stages, each found from ZFS (s2vm:stage on the spaces' top),
# and each run of the script does the next one:
#   1. on the image's root, zroot/ROOT/default: the spaces made in
#      zroot, or what the last run made gone but zbuild; zconfig
#      written anew; shtetl installed and started by service(8), as rc
#      starts it; box rolled, which takes hours the first time; s2sys
#      created on it; shtetl activate s2sys
#   2. on s2sys's first version: the cells of the reboots; a file
#      written in it; box rolled; shtetl roll s2sys
#   3. on its second: the cells again, the file carried over; its
#      pkg given a repository it cannot reach; box rolled; shtetl roll s2sys
#   4. on its second again: the failure's cells; bootfs set back to the
#      image's root, as a person would, and a reboot
#   5. on the image's root: the run's end
# A stage that finds the machine on another root than it wants, or an
# act refused, ends the run there; the next begins at stage 1, which
# wants the image's root booted.
#
#   make freebsd && sudo sh tests/vm/run.sh     the next stage, in the
#                                               background
#   sudo sh tests/vm/run.sh --clean             all the runs made gone,
#                                               zbuild too
#
# The log is tests/vm/results/<UTC time of stage 1>.log, each stage's
# lines after the last one's, its last line "== N ok, M failed" where
# the run ends. Outer space has no stage of its own: an rc script the
# run installs, s2vmouter, copied with the root, writes what it finds
# there to /var/log/s2vm-outer.log, which the next stage reads.
# zfs_rebase and its picker must be installed in /usr/local/sbin,
# since each system's version is given a copy of them.
#
# Settings, from the environment, as tests/box/build.sh's:
#   BRANCH   the branch box is built from (releng/15.1)
#   GITURL   the src remote (https://git.freebsd.org/src.git)
set -u
BD=$(cd "$(dirname "$0")" && pwd) || exit 2
TOP=$(dirname "$(dirname "$BD")")
. "$TOP/probes/lib.sh"
BRANCH=${BRANCH:-releng/15.1}
GITURL=${GITURL:-https://git.freebsd.org/src.git}
P=zroot
T=$P/s2vm			# the spaces' top, itself no space
IMAGE=$P/ROOT/default		# the image's own root, no house's
RUN=$T/run
LAKE=$T/lake
SYS=$RUN/systems
LSYS=$LAKE/systems
RF=$RUN/foundations/box
SH=/usr/local/sbin/shtetl
F=box
S=s2sys
HOOK=/usr/local/etc/rc.d/s2vmouter
OUTLOG=/var/log/s2vm-outer.log
NOTLOG=/var/log/shtetl/notify.log
SYSLOG=/var/log/daemon.log
MARK=/etc/s2vm.mark
QUIZ=/etc/s2vm.quiz
REPO=/usr/local/etc/pkg/repos/s2vm.conf

cell() {	# CELL WHAT GOT WANT
	if [ "$3" = "$4" ]; then
		echo "ok   $1 $2"
	else
		echo "FAIL $1 $2: got [$3], wanted [$4]"
	fi
}

# The file PATH, its directory made, holding LINES.
put() {		# PATH LINES...
	_f=$1
	shift
	mkdir -p "$(dirname "$_f")" && printf '%s\n' "$@" >"$_f"
}

# The run's own record on the top: s2vm:NAME.
rec() { prop "s2vm:$1" $T 2>/dev/null; }
bootfs() { zpool get -H -o value bootfs $P; }

newest() {	# DS: its newest snapshot
	zfs list -H -t snapshot -d 1 -o name -s createtxg "$1" | tail -1
}

# The snapshots in DS's tree whose shtetl:kind is KIND, on one line.
kinds() {	# DS KIND
	zfs get -H -r -t snapshot -o name,value shtetl:kind "$1" 2>/dev/null |
	    awk -v k="$2" '$2 == k { printf "%s ", $1 }'
}

# The daemon answering, up to five minutes after a boot.
answering() {
	_i=0
	until "$SH" status >/dev/null 2>&1; do
		if [ $_i -ge 30 ]; then
			echo "FAIL setup: the daemon does not answer"
			return 1
		fi
		sleep 10
		_i=$((_i + 1))
	done
}

# KIND NAME's status line, once it neither waits nor works.
settled() {	# KIND NAME
	while :; do
		# its state, not a version it has queued
		_l=$("$SH" status 2>&1 | grep "^$1 $2 " |
		    grep -v "^$1 $2 queued ")
		case $_l in
		"$1 $2 idle "*|"$1 $2 active "*|"$1 $2 stalled "*|\
		"$1 $2 failed")
			echo "$_l"
			return 0
			;;
		"")
			# a foundation's first roll that failed leaves no
			# version, and no line
			[ "$1" = house ] || return 0
			;;
		esac
		sleep 30
	done
}

# The beam's line, once it is not converging.
beamed() {
	while "$SH" status 2>&1 | grep -q '^beam converging'; do
		sleep 10
	done
	"$SH" status 2>&1 | grep '^beam '
}

# s2sys's active version, its root below run/systems.
active() {
	settled house $S | awk -v s=$SYS '$3 == "active" { print s "/" $4 }'
}

# The version of s2sys a roll onto the foundation snapshot SNAP makes:
# SNAP's name, its kind left off, then s2sys.
made_on() {	# SNAP
	_k=$(prop shtetl:kind "$1")
	_b=${1#*@}
	echo "$SYS/${_b%-$_k}-$S"
}

# What s2vmouter wrote of the last outer space: its lines of KIND.
outer() {	# KIND
	awk -v k="$1" '/^== outer space/ { n = 0; next }
	    $1 == k { l[n++] = $0 }
	    END { for (i = 0; i < n; i++) print l[i] }' "$OUTLOG" 2>/dev/null
}

# What the machine reroots onto, as s2vmouter found it there: the
# copy's root at /, its children where rc.d/zfsbe mounts them, a
# placeholder not mounted, the disk pool's /home by zfs mount -a.
copy_cells() {	# CELL CHILDREN...
	_c=$1
	shift
	cell "$_c" "vfs.root.mountfrom the copy's" "$(outer mountfrom)" \
	    "mountfrom zfs:shtetl-outer/root"
	cell "$_c" "the copy's root at /, /home the disk pool's" \
	    "$(outer mount | grep -c -x -e 'mount shtetl-outer/root /' \
	    -e "mount $P/home /home")" 2
	for _ch; do
		cell OS11 "the copy's $_ch at /$_ch, by rc.d/zfsbe" \
		    "$(outer mount | grep -c -x \
		    "mount shtetl-outer/root/$_ch /$_ch")" 1
	done
	cell OS11 "no placeholder mounted" \
	    "$(outer mount | grep -c '^mount shtetl-outer/root/usr /')" 0
}

# The machine up on VERSION, as bootfs says, with outer space gone.
up_on() {	# CELL VERSION
	cell "$1" "booted from bootfs, $2" "$(booted) $(bootfs)" "$2 $2"
	cell OS12 "shtetl-outer gone with its disk" \
	    "$(zpool list -H -o name shtetl-outer 2>/dev/null)$(mdconfig -l)" ""
	[ "$(booted)" = "$2" ]
}

# The record s2vmouter found on the copy, its Nth outer space.
record_cells() {	# CELL N ACT FROM
	cell "$1" "outer spaces seen so far" \
	    "$(grep -c '^== outer space' "$OUTLOG")" "$2"
	_r="record shtetl:act $3 record shtetl:act-house $S"
	cell "$1" "the record: $3 $S, from $4" "$(outer record | tr '\n' ' ')" \
	    "$_r record shtetl:act-from $4 "
}

# box rolled again, beamed to the run, and queued for s2sys.
next_box() {
	_was=$(newest $RF)
	x "$SH" roll $F || return 1
	_l=$(settled foundation $F)
	echo "$_l"
	beamed
	_i=0
	until "$SH" status 2>&1 | grep -q "^house $S queued "; do
		if [ $_i -ge 60 ]; then
			echo "FAIL setup: box's next version not queued for $S"
			return 1
		fi
		sleep 10
		_i=$((_i + 1))
	done
	cell SY12 "box's next version queued for s2sys, not taken" \
	    "$(newest $RF | grep -cvx "$_was") $(active)" "1 $(rec from)"
}

# shtetl VERB s2sys asked, NEXT the stage it leads to: outer space's
# entry, and with it the reroot, which ends this process. Still here
# five minutes after the entry, the entry failed.
enter() {	# CELL NEXT VERB
	x zfs set s2vm:stage="$2" $T
	"$SH" "$3" $S
	cell "$1" "shtetl $3 $S: exit 0 at once" $? 0
	echo "the machine reroots: once it is up, run tests/vm/run.sh again"
	settled house $S
	sleep 300
	cell "$1" "the reroot" "none" "one"
	return 1
}

# Since the last stage: syslog's lines of shtetl, s2sys's steps.
since() {
	echo "syslog since the last stage:"
	tail -n "+$(rec syslog)" $SYSLOG | grep 'shtetl\['
	x zfs set s2vm:syslog=$(($(wc -l <$SYSLOG) + 1)) $T
	echo "s2sys's log, its last steps:"
	grep '^# ' /var/log/shtetl/$S.log 2>/dev/null | tail -20
	echo
}

ended() {
	echo
	echo "== $(grep -c '^ok ' "$LOG") ok, $(grep -c '^FAIL ' "$LOG") failed"
	zfs set s2vm:stage=done $T
}

# The rc script outer space runs from its copy of the root.
hook() {
	cat <<'EOF'
#!/bin/sh
# PROVIDE: s2vmouter
# REQUIRE: zfs
# BEFORE: shtetl
# KEYWORD: nojail
#
# tests/vm/run.sh's: where / is shtetl-outer's, what outer space holds,
# written to /var/log/s2vm-outer.log for the run's next stage.

. /etc/rc.subr

name=s2vmouter
rcvar=s2vmouter_enable
start_cmd=s2vmouter_start
stop_cmd=:

s2vmouter_start()
{
	case $(mount -p | awk '$2 == "/" { print $1; exit }') in
	shtetl-outer/*) ;;
	*) return 0 ;;
	esac
	{
		echo "== outer space $(date -u +%Y-%m-%dT%H:%M:%SZ)"
		mount -p | awk '{ print "mount", $1, $2 }'
		zfs get -H -s local -o property,value \
		    shtetl:act,shtetl:act-house,shtetl:act-from \
		    shtetl-outer/root | awk '{ print "record", $1, $2 }'
		echo "mountfrom $(kenv vfs.root.mountfrom)"
		for _md in $(mdconfig -l); do
			echo "md $_md"
		done
	} >>/var/log/s2vm-outer.log
}

load_rc_config $name
: ${s2vmouter_enable:=YES}
run_rc_command "$1"
EOF
}

# The spaces in zroot, made the first time; after, what the last run
# made gone, the systems, their data and box in both spaces, zbuild
# kept for its checkout and obj cache, as tests/box/build.sh keeps its
# own.
spaces() {
	if ! zfs list -H -o name $T >/dev/null 2>&1; then
		x zfs create -o mountpoint=/s2vm -o canmount=off $T &&
		    x zfs create -o shtetl:space=config $T/config &&
		    x zfs create -o shtetl:space=lake $LAKE &&
		    x zfs create -o shtetl:space=build $T/build &&
		    x zfs create -o shtetl:space=run $RUN
		return
	fi
	# a roll cut short leaves zfs_rebase's run open on its version
	for _d in $(zfs get -H -r -s local -o name zfs_rebase:tag $SYS \
	    2>/dev/null); do
		x zfs_rebase --abort "$_d"
	done
	for _d in $(zfs list -H -o name -d 1 -t filesystem $SYS $LSYS \
	    2>/dev/null | grep -vx -e $SYS -e $LSYS) $RUN/data/$S \
	    $LAKE/data/$S $RF $LAKE/foundations/$F; do
		if zfs list -H -o name "$_d" >/dev/null 2>&1; then
			x zfs destroy -R "$_d" || return 1
		fi
	done
	# what a failed entry kept of the image's root
	for _s in $(kinds $IMAGE outerspace); do
		x zfs destroy "$_s"
	done
}

# zconfig written anew: shtetl.conf and its notifier, box's recipe and
# s2sys's.
conf() {
	_c=$(dir $T/config)
	x rm -rf "$_c/foundations" "$_c/systems" "$_c/shtetl.conf" \
	    "$_c/s2vm-notify" || return 1
	# ten minutes to look around where shtetl cannot start in outer
	# space, before the machine reboots
	put "$_c/shtetl.conf" 'remotes {' "    src: $GITURL" '}' \
	    'outer {' '    wait: 600' '}' 'notify {' \
	    '    program: s2vm-notify' '}' &&
	    put "$_c/s2vm-notify" '#!/bin/sh' \
	    '# the stalled line, into notify.log' 'exec cat' &&
	    chmod 0555 "$_c/s2vm-notify" || return 1
	_d=$_c/foundations/$F
	put "$_d/recipe" "branch: $BRANCH" 'kernel: GENERIC' 'datasets {' \
	    '    usr/local' '}' &&
	    put "$_d/src.conf" WITHOUT_TESTS=yes WITHOUT_LIB32=yes \
	    WITHOUT_DEBUG_FILES=yes || return 1
	# the packages this machine needs: pkg itself; libucl, which
	# shtetl links; git, which fetches src; the user's sudo. Then
	# what it needs to boot as
	# itself and to run shtetl, taken from the root it runs (Q-Y4)
	_d=$_c/systems/$S
	put "$_d/recipe" 'pkg: pkg libucl git sudo' 'quiz {' '    mark {' \
	    "        ask: A word for s2sys's $QUIZ" '    }' '}' &&
	    put "$_d/files$QUIZ" '@mark@' &&
	    put "$_d/setup-host/machine.sh" \
	    'cd /' \
	    'for f in etc/rc.conf boot/loader.conf etc/fstab etc/hostid \' \
	    '    etc/resolv.conf etc/group etc/master.passwd \' \
	    '    etc/ssh/sshd_config etc/ssh/ssh_host_*; do' \
	    '	cp -p "/$f" "$SHTETL_ROOT/$f"' \
	    'done' \
	    'pwd_mkdb -p -d "$SHTETL_ROOT/etc" "$SHTETL_ROOT/etc/master.passwd"' \
	    'mkdir -p "$SHTETL_ROOT/usr/local/etc"' \
	    'cp -Rp /usr/local/etc/sudoers.d "$SHTETL_ROOT/usr/local/etc/"' &&
	    put "$_d/setup-host/shtetl.sh" \
	    "make -C $TOP install DESTDIR=\"\$SHTETL_ROOT\"" \
	    'cp -p /usr/local/sbin/zfs_rebase /usr/local/sbin/zfs_rebase-picker \' \
	    '    "$SHTETL_ROOT/usr/local/sbin/"' \
	    "cp -p $HOOK \"\$SHTETL_ROOT$HOOK\""
}

stage1() {
	echo "shtetl $(git -C "$TOP" rev-parse --short HEAD 2>/dev/null)" \
	    "vm on $(hostname -s) $(date -u +%Y-%m-%dT%H:%M:%SZ)"
	echo "host: $(uname -rm); box from $BRANCH of $GITURL"
	echo
	if service shtetl onestatus >/dev/null 2>&1; then
		x service shtetl onestop
	fi
	spaces && x zfs set s2vm:log="$LOG" \
	    s2vm:syslog=$(($(wc -l <$SYSLOG) + 1)) $T && conf || return 1
	hook >$HOOK && chmod 0555 $HOOK && rm -f "$OUTLOG" "$NOTLOG" &&
	    x sysrc shtetl_enable=YES && x make -C "$TOP" install &&
	    x service shtetl start && answering || return 1
	cell SY1 "run/systems canmount=off, at its own name" \
	    "$(prop canmount $SYS) $(prop mountpoint $SYS)" "off /$SYS"
	# the recipes as shtetl reads them, before the hours of box's build
	x "$SH" show foundations/$F && x "$SH" show systems/$S || return 1
	x "$SH" roll $F || return 1
	_l=$(settled foundation $F)
	echo "$_l"
	case $_l in
	"foundation $F idle "*)
		;;
	*)
		echo "FAIL setup: box not rolled"
		return 1
		;;
	esac
	x "$SH" create $S --on $F mark=s2vm || return 1
	_l=$(settled house $S)
	_v=$(active)
	cell SY2 "made and active" "$(echo "$_l" | cut -d' ' -f1-3)" \
	    "house $S active"
	cell SY2 "on box's newest version" "$(prop origin "$_v")" \
	    "$(newest $RF)"
	cell SY2 "its root s2sys's, noauto, unmounted" \
	    "$(prop shtetl:house "$_v") $(prop canmount "$_v") $(prop \
	    mounted "$_v")" "$S noauto no"
	cell SY2 "bootfs left alone" "$(bootfs)" $IMAGE
	cell SY2 "beamed: the version on the lake" \
	    "$(beamed) $(prop shtetl:house "$LSYS/${_v##*/}")" \
	    "beam converged $S"
	x zfs set s2vm:from=$IMAGE $T
	since
	enter OS4 2 activate
}

stage2() {
	_v=$(active)
	up_on OS14 "$_v" || return 1
	beamed
	cell SY1 "its usr/local mounted by rc.d/zfsbe" \
	    "$(mount -p | awk '$2 == "/usr/local" { print $1 }')" \
	    "$_v/usr/local"
	cell OS14 "s2sys's version left mounted at / by the start (SY6)" \
	    "$(prop mounted "$_v")" yes
	record_cells OS4 1 activate $IMAGE
	copy_cells OS4
	cell OS20 "the image's root keeps no outerspace snapshot" \
	    "$(kinds $IMAGE outerspace)" ""
	cell OS8 "the activation's end: bootfs s2sys's version" "$(bootfs)" \
	    "$_v"
	cell QZ12 "its quiz's answer, given with the create" \
	    "$(cat $QUIZ 2>&1) $(grep -c 'answer: s2vm$' \
	    /var/db/shtetl/house/recipe)" "s2vm 1"
	# a file of the person's, for the roll to carry over
	echo "$(basename "$LOG" .log)" >$MARK
	x zfs set s2vm:from="$_v" $T
	next_box || return 1
	x zfs set s2vm:onto="$(newest $RF)" $T
	since
	enter OS1 3 roll
}

stage3() {
	_v=$(active)
	_from=$(rec from)
	_on=$(made_on "$(rec onto)")
	up_on OS14 "$_v" || return 1
	cell OS14 "the version made on box's next version" "$_v" "$_on"
	# a roll that failed leaves the old version active: no new roll
	[ "$_v" = "$_on" ] || return 1
	cell OS14 "status: s2sys active on it" "$(settled house $S)" \
	    "house $S active ${_v##*/}"
	record_cells OS1 2 roll "$_from"
	copy_cells OS1 usr/local
	cell OS1 "the first version's last snapshot a save, in outer space" \
	    "$(prop shtetl:kind "$(newest "$_from")")" save
	cell OS1 "the person's file carried over" "$(cat $MARK 2>&1)" \
	    "$(basename "$LOG" .log)"
	cell OS1 "what its create set up carried over" "$(cat $QUIZ 2>&1)" s2vm
	cell OS8 "the roll's end: bootfs the new version" "$(bootfs)" "$_v"
	cell OS19 "the outerspace snapshot gone from both spaces" \
	    "$(beamed) $(kinds "$_from" outerspace)$(kinds \
	    "$LSYS/${_from##*/}" outerspace)" "beam converged "
	cell OS14 "the new version on the lake" \
	    "$(prop shtetl:house "$LSYS/${_v##*/}")" $S
	# the next roll's packages fail: a repository of the person's,
	# which the roll carries over, cannot be reached. With none at all
	# pkg install finds what is there up to date, and exits 0
	put $REPO 's2vm: { url: "file:///nonexistent", enabled: yes }'
	x zfs set s2vm:from="$_v" $T
	next_box || return 1
	x zfs set s2vm:onto="$(newest $RF)" $T
	since
	enter OS8 4 roll
}

stage4() {
	_from=$(rec from)
	up_on OS8 "$_from" || return 1
	beamed
	record_cells OS8 3 roll "$_from"
	copy_cells OS8 usr/local
	cell OS8 "s2sys stalled at its packages" \
	    "$(settled house $S | sed -E 's/exited [0-9]+/exited N/')" \
	    "house $S stalled pkg: exited N"
	cell OS8 "the new version gone" "$(zfs list -H -o name \
	    "$(made_on "$(rec onto)")" 2>/dev/null)" ""
	cell OS8 "the notifier told the stall" \
	    "$(grep -c "^house $S stalled " $NOTLOG 2>/dev/null)" 1
	since
	echo "back to the image's root, as a person would"
	# shutdown's own words left out: its wall message rings the bell
	x zfs set s2vm:stage=5 $T &&
	    x zpool set bootfs=$IMAGE $P && echo "# shutdown -r now" &&
	    shutdown -r now >/dev/null 2>&1
	sleep 300
	echo "FAIL setup: no reboot"
	return 1
}

stage5() {
	cell OS12 "back on the image's root, bootfs set by hand" \
	    "$(booted) $(bootfs)" "$IMAGE $IMAGE"
	cell SY5 "s2sys's versions unmounted, the host not running it" \
	    "$(zfs get -H -r -t filesystem -o value mounted $SYS | sort -u)" no
	since
	return 1
}

stage() {
	case $(rec stage) in
	2|3|4|5)	echo "$(rec stage)" ;;
	*)		echo 1 ;;
	esac
}

case ${1:-} in
"")
	;;
--stage)
	LOG=$2
	_n=$(stage)
	exec >>"$LOG" 2>&1
	echo
	echo "== stage $_n on $(booted), $(date -u +%Y-%m-%dT%H:%M:%SZ)"
	if [ "$_n" != 1 ] && ! answering; then
		ended
		exit 0
	fi
	[ "$_n" = 1 ] || since
	"stage$_n" || ended
	exit 0
	;;
--clean)
	[ "$(id -u)" = 0 ] || { echo "run.sh: --clean needs root"; exit 2; }
	[ "$(booted)" = $IMAGE ] ||
	    { echo "run.sh: --clean wants $IMAGE booted"; exit 2; }
	service shtetl onestop >/dev/null 2>&1
	if zfs list -H -o name $T >/dev/null 2>&1; then
		x zfs destroy -r $T || exit 1
	fi
	rm -f $HOOK "$OUTLOG" "$NOTLOG"
	exit 0
	;;
*)
	echo "usage: make freebsd && sudo sh tests/vm/run.sh"
	echo "       sudo sh tests/vm/run.sh --clean"
	exit 2
	;;
esac
[ "$(uname)" = FreeBSD ] || { echo "run.sh: FreeBSD only"; exit 2; }
[ "$(id -u)" = 0 ] || { echo "run.sh: needs root (sudo)"; exit 2; }
[ "$(cat "$TOP/build/.flavor" 2>/dev/null)" = freebsd ] ||
    { echo "run.sh: make freebsd first"; exit 2; }
[ -x /usr/local/sbin/zfs_rebase ] && [ -x /usr/local/sbin/zfs_rebase-picker ] ||
    { echo "run.sh: zfs_rebase or its picker not in /usr/local/sbin"; exit 2; }
# the log outlives the roots the run boots
[ "$(df "$TOP" | awk 'NR == 2 { print $1 }')" != "$(booted)" ] ||
    { echo "run.sh: the checkout is in the root: clone it in /home"; exit 2; }
if [ "$(stage)" = 1 ]; then
	[ "$(booted) $(bootfs)" = "$IMAGE $IMAGE" ] ||
	    { echo "run.sh: stage 1 wants $IMAGE booted, and bootfs"; exit 2; }
	mkdir -p "$BD/results" || exit 2
	LOG=$BD/results/$(date -u +%Y%m%dT%H%M%SZ).log
else
	LOG=$(rec log)
fi
echo "run.sh: stage $(stage) in the background, its log $LOG"
exec daemon -f sh "$BD/run.sh" --stage "$LOG"
