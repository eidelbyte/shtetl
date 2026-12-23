# title: a house's own data, mounted outside every jail and seen through nullfs, rolls back alone
# pools: run
# needs: -
#
# The ruling of Q-R4 (plan 18, 2026-12-22): each house's own datasets
# live outside its versions, one line of snapshots each, and a revert
# rolls them back. They are mounted on the host outside every
# container's root, and each jail sees them through nullfs mounts that
# its jail.conf block names. Two houses here: ng owns www, and ap owns
# www/apache, a dataset of its own named below ap's place in ZFS and
# nested below ng's www only in the jails' views. ng's jail sees www
# read-write and www/apache read-only; ap's jail sees www read-only and
# www/apache read-write.
#
#   P7.1  answer: whether a nullfs view shows a filesystem mounted
#         below its source on the host
#   P7.2  ng's jail sees ng's www at /www and ap's data at /www/apache,
#         through two views; ap's jail sees the same two
#   P7.3  each jail writes where it owns the data and is refused where
#         it does not
#   P7.4  exec.prepare made the directory ap's view is mounted on inside
#         ng's www, on the host, before jail(8) mounted anything
#   P7.5  ap's data rolled back with both jails running and a file of it
#         held open through ng's view: both jails see the older data,
#         and only ap's dataset lost snapshots
#   P7.6  ng's www rolled back with ng's jail stopped and ap's running,
#         to a snapshot that holds the directory ap's view sits on: ap's
#         jail still sees its own data and ng's older data; ng's jail
#         starts again with both views
#   P7.7  answer: the same where ng's www goes back to a snapshot from
#         before that directory existed, ap's jail running
#   P7.8  jail -r removes every view it mounted, and no other jail's

N=s2p7n
A=s2p7a

root() {	# DS: a jail root with sh, cat and sleep from /rescue
	m zfs create -o canmount=noauto $RUN/containers/$1
	m zfs mount $RUN/containers/$1
	_d=$(dir $RUN/containers/$1)
	m mkdir -p "$_d/bin" "$_d/dev"
	for _t in sh cat sleep; do
		m cp /rescue/$_t "$_d/bin/$_t"
	done
}

block() {	# JAIL ROOT OWNVIEW...: a jail.conf block, its views in order
	_j=$1
	_r=$2
	shift 2
	printf '%s {\n\tpath = "%s";\n\tmount.devfs;\n\tpersist;\n' \
	    "$_j" "$C/$_r"
	printf '\texec.prepare = "mkdir -p %s/www %s/apache";\n' "$C/$_r" \
	    "$NW"
	printf '\tmount += "%s %s/www nullfs %s 0 0";\n' "$NW" "$C/$_r" "$1"
	printf '\tmount += "%s %s/www/apache nullfs %s 0 0";\n}\n' "$AW" \
	    "$C/$_r" "$2"
}

inj() { jexec "$1" /bin/sh -c "$2" 2>&1; }

# Whether a write inside jail J to PATH went through.
wrote() {
	if jexec "$1" /bin/sh -c "echo x >$2" 2>/dev/null; then
		echo wrote
	else
		echo refused
	fi
}

views() {	# the nullfs mounts below the containers, sorted
	mount -p | awk -v c="$RC/" '$3 == "nullfs" && index($2, c) == 1 {
	    print $2 }' | sort | tr '\n' ' '
}

snaps() { zfs list -H -t snapshot -o name -s createtxg -d 1 "$1" |
    sed 's/^[^@]*@//' | tr '\n' ' '; }

probe() {
	m zfs create -o mountpoint=/containers $RUN/containers
	m zfs create -o mountpoint=/data -o canmount=off $RUN/data
	m zfs create -o canmount=off $RUN/data/ng
	m zfs create -o canmount=noauto $RUN/data/ng/www
	m zfs create -o canmount=off $RUN/data/ap
	m zfs create -o canmount=off $RUN/data/ap/www
	m zfs create -o canmount=noauto $RUN/data/ap/www/apache
	m zfs mount $RUN/data/ng/www
	m zfs mount $RUN/data/ap/www/apache
	C=$(dir $RUN/containers)
	RC=$(realpath "$C")
	NW=$(dir $RUN/data/ng/www)
	AW=$(dir $RUN/data/ap/www/apache)
	echo ng0 >"$NW/f"
	echo ap0 >"$AW/f"
	m zfs snapshot $RUN/data/ng/www@n0

	# P7.1: ap's data mounted for a moment below ng's www on the host,
	# and ng's www seen through one nullfs mount
	m zfs create -o canmount=noauto -o mountpoint=/data/ng/www/sub \
	    $RUN/data/ap/sub
	m zfs mount $RUN/data/ap/sub
	echo sub >"$NW/sub/f"
	m mkdir -p "$ALT/p7view"
	m mount -t nullfs -o ro "$NW" "$ALT/p7view"
	answer P7.1 "through one view, sub/f" \
	    "$(cat "$ALT/p7view/sub/f" 2>&1 || true)"
	m umount "$ALT/p7view"
	m zfs destroy $RUN/data/ap/sub
	m rmdir "$NW/sub"

	root ng
	root ap
	m zfs create -o mountpoint=/w $RUN/w
	JC=$(dir $RUN/w)/jails.conf
	{ block $N ng rw ro; block $A ap ro rw; } >"$JC"
	cat "$JC"
	m jail -f "$JC" -c $N
	m jail -f "$JC" -c $A
	check P7.2 "ng's jail reads" "$(inj $N 'cat /www/f /www/apache/f' |
	    tr '\n' ' ')" "ng0 ap0 "
	check P7.2 "ap's jail reads" "$(inj $A 'cat /www/f /www/apache/f' |
	    tr '\n' ' ')" "ng0 ap0 "
	check P7.2 "the views" "$(views)" "$RC/ap/www $RC/ap/www/apache \
$RC/ng/www $RC/ng/www/apache "
	check P7.3 "ng writes /www/x" "$(wrote $N /www/x)" wrote
	check P7.3 "ng writes /www/apache/x" "$(wrote $N /www/apache/x)" \
	    refused
	check P7.3 "ap writes /www/apache/y" "$(wrote $A /www/apache/y)" \
	    wrote
	check P7.3 "ap writes /www/y" "$(wrote $A /www/y)" refused
	m zfs snapshot $RUN/data/ng/www@n1
	check P7.4 "the directory in ng's www@n1" \
	    "$(ls -d "$NW/.zfs/snapshot/n1/apache" 2>&1)" \
	    "$NW/.zfs/snapshot/n1/apache"

	# P7.5: ap's revert
	m zfs snapshot $RUN/data/ap/www/apache@a1
	echo ap2 >"$AW/f"
	m zfs snapshot $RUN/data/ap/www/apache@a2
	jexec $N /bin/sh -c 'exec 3</www/apache/f; sleep 20' &
	held=$!
	sleep 1
	m zfs rollback -r $RUN/data/ap/www/apache@a1
	check P7.5 "ng's jail reads" "$(inj $N 'cat /www/apache/f')" ap0
	check P7.5 "ap's jail reads" "$(inj $A 'cat /www/apache/f')" ap0
	check P7.5 "ap's snapshots" "$(snaps $RUN/data/ap/www/apache)" "a1 "
	check P7.5 "ng's snapshots" "$(snaps $RUN/data/ng/www)" "n0 n1 "
	kill $held 2>/dev/null
	wait $held 2>/dev/null

	# P7.6: ng's revert, ap running
	echo ng2 >"$NW/f"
	m zfs snapshot $RUN/data/ng/www@n2
	m jail -f "$JC" -r $N
	check P7.8 "the views after ng's jail -r" "$(views)" \
	    "$RC/ap/www $RC/ap/www/apache "
	m zfs rollback -r $RUN/data/ng/www@n1
	check P7.6 "ap's jail reads" "$(inj $A 'cat /www/f /www/apache/f' |
	    tr '\n' ' ')" "ng0 ap0 "
	check P7.6 "ap's snapshots" "$(snaps $RUN/data/ap/www/apache)" "a1 "
	m jail -f "$JC" -c $N
	check P7.6 "ng's jail reads" "$(inj $N 'cat /www/f /www/apache/f' |
	    tr '\n' ' ')" "ng0 ap0 "

	# P7.7: ng's www back to before the directory, ap running
	m jail -f "$JC" -r $N
	x zfs rollback -r $RUN/data/ng/www@n0
	answer P7.7 "rollback to n0, exit" "$?"
	answer P7.7 "ap's jail: ls /www" "$(inj $A 'echo /www/*' )"
	answer P7.7 "ap's jail: cat /www/apache/f" \
	    "$(inj $A 'cat /www/apache/f')"
	answer P7.7 "the views" "$(views)"
	x jail -f "$JC" -r $A
	answer P7.7 "jail -r of ap's jail, exit" "$?"
	answer P7.7 "the views after it" "$(views)"
	x jail -f "$JC" -c $N
	answer P7.7 "ng's jail started again, exit" "$?"
	answer P7.7 "ng's jail reads" "$(inj $N 'cat /www/f /www/apache/f' |
	    tr '\n' ' ')"
	x jail -f "$JC" -c $A
	answer P7.7 "ap's jail started again, exit" "$?"
	answer P7.7 "ap's jail reads" "$(inj $A 'cat /www/f /www/apache/f' |
	    tr '\n' ' ')"

	x jail -f "$JC" -r $N
	x jail -f "$JC" -r $A
	answer P7.7 "the views after both jail -r" "$(views)"
}
