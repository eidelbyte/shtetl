#!/bin/sh
# tests/box/devvm.sh -- shtetl-dev, a VM on this FreeBSD host for
# driving the box tests over ssh: FreeBSD's own ZFS VM image of this
# host's release under bhyve, made as probes/vm.sh makes its scratch
# VM, but bridged to this host's network, with sshd and one user, whose
# ssh key is given and who has sudo without a password. Inside it root
# is its own, its pools, memory disks and jails; this host's are out of
# its reach.
#
#   sudo sh tests/box/devvm.sh make KEY     made, KEY the user's ssh
#                                           public key, a .pub file
#   sudo sh tests/box/devvm.sh run          booted, and booted again
#                                           after each reboot until it
#                                           powers off; its console here
#   sudo sh tests/box/devvm.sh up           booted as run boots it, in
#                                           the background, waiting for
#                                           its sshd, as after this host
#                                           restarts
#   sudo sh tests/box/devvm.sh console      its console here again
#   sudo sh tests/box/devvm.sh stop         powered off, as its power
#                                           button would
#   sudo sh tests/box/devvm.sh destroy      gone
#
# The console is left with ~. (~~. through ssh); root logs in there with
# no password. Settings, from the environment: DEV_NAME, its name
# (shtetl-dev), and DEV_MAC, its MAC (58:9c:fc:00:5e:5e), which a second
# VM on this host's network gives another of (tests/box/sysvm.sh); read
# by make:
#   DEV_USER  the user (claude)
#   DEV_ADDR  its address with a prefix, 192.168.1.50/24; unset, DHCP
#   DEV_GW    its gateway, with DEV_ADDR (this host's default router)
# and by run and up: NIC, this host's interface it is bridged to (the
# default route's); by up, DEV_ADDR, the address to wait on
# (192.168.1.50 where unset). VMDIR (/var/tmp/NAME), VM_MEM (16G),
# VM_CPUS (4), VM_SIZE (160G) and VM_REL (this host's release) as
# probes/vm.sh's.
#
# The VM does not come back by itself when this host restarts. One line
# in /etc/crontab, this script by its whole path, brings it back:
#   @reboot  root  sh /path/to/shtetl/tests/box/devvm.sh up
set -u
# daemon(8) runs the boot loop from /: this script by its whole path
SELF=$(cd "$(dirname "$0")" && pwd)/$(basename "$0") || exit 2
NAME=${DEV_NAME:-shtetl-dev}
VMDIR=${VMDIR:-/var/tmp/$NAME}
DISK=$VMDIR/disk.raw
MEM=${VM_MEM:-16G}
CPUS=${VM_CPUS:-4}
SIZE=${VM_SIZE:-160G}
REL=${VM_REL:-$(freebsd-version -u | sed 's/-p[0-9]*$//')}
ARCH=$(uname -m)
USR=${DEV_USER:-claude}
FW=/usr/local/share/uefi-firmware/BHYVE_UEFI_CODE.fd
# its firmware's variables, kept over its reboots (t-loader)
VARS=$VMDIR/vars.fd
# the image's pool, zroot, as this host imports it: s2dev for shtetl-dev
VPOOL=s2${NAME#shtetl-}
VALT=$VMDIR/root	# where this host mounts it
CONS=/dev/nmdm-$NAME.1	# its console: bhyve on A, cu on B
LOOP=$VMDIR/boot.pid	# the boot loop's
NET=$VMDIR/net		# the tap run made, for the loop's end
# the bridge to NIC that every VM here shares, since an interface is a
# member of one bridge at most: made by the first VM run, and left made
BR=shtetl0
# bhyve's prefix: one lease, boot after boot
MAC=${DEV_MAC:-58:9c:fc:00:5e:5e}
MD=

say() { echo "${0##*/}: $*"; }
fail() { say "$*"; exit 1; }

# Its bhyve there, or its boot loop: the process boot.pid names, and
# this script's boot. After this host restarts, boot.pid names a
# process that is gone or, its number given out again, another's.
running() {
	[ -e "/dev/vmm/$NAME" ] && return 0
	[ -f "$LOOP" ] && pgrep -qF "$LOOP" 2>/dev/null &&
	    ps -o args= -p "$(cat "$LOOP")" | grep -qF "$SELF boot"
}

# The image's pool imported by its own disk only, under a name of this
# host's (-t: the disk keeps zroot), its root and /home mounted under
# VALT; vm_close puts it back.
vm_open() {
	running && fail "$NAME is running: sudo sh $0 stop"
	MD=$(mdconfig -a -t vnode -f "$DISK") || fail "mdconfig $DISK"
	_part=$(gpart show -p "$MD" |
	    awk '$4 == "freebsd-zfs" { print $3; exit }')
	if [ -z "$_part" ] || ! zpool import -f -N -t -R "$VALT" \
	    -d "/dev/$_part" zroot "$VPOOL"; then
		mdconfig -d -u "$MD"
		fail "$DISK: its pool zroot not imported"
	fi
	if ! zfs mount "$VPOOL/ROOT/default" || ! zfs mount "$VPOOL/home"; then
		vm_close
		fail "$DISK: its root and /home not mounted"
	fi
}

vm_close() {
	zpool export "$VPOOL" || say "$VPOOL not exported"
	mdconfig -d -u "$MD" || say "$MD not detached"
}

# The user, KEY its key, sudo without a password; sshd by keys only;
# the network; the packages the box tests want.
vm_setup() {	# KEY
	_rc=$VALT/etc/rc.conf
	# its clock its own, by ntp, whatever the host's says
	sysrc -f "$_rc" hostname=$NAME sshd_enable=YES ntpd_enable=YES \
	    ntpd_sync_on_start=YES >/dev/null
	if [ -n "${DEV_ADDR:-}" ]; then
		_gw=${DEV_GW:-$(route -n get default |
		    awk '$1 == "gateway:" { print $2 }')}
		sysrc -f "$_rc" ifconfig_vtnet0="inet $DEV_ADDR" \
		    defaultrouter="$_gw" >/dev/null
		cp /etc/resolv.conf "$VALT/etc/resolv.conf"
	else
		sysrc -f "$_rc" ifconfig_vtnet0=DHCP >/dev/null
	fi
	echo 'console="comconsole"' >>"$VALT/boot/loader.conf"
	printf '%s\n' 'PasswordAuthentication no' \
	    'KbdInteractiveAuthentication no' 'PermitRootLogin no' \
	    >>"$VALT/etc/ssh/sshd_config"
	pw -R "$VALT" useradd -n "$USR" -m -G wheel -s /bin/sh \
	    -c "shtetl's box tests" || return 1
	_ids=$(pw -R "$VALT" usershow -n "$USR" | awk -F: '{ print $3 ":" $4 }')
	mkdir -p "$VALT/home/$USR/.ssh" &&
	    cp "$1" "$VALT/home/$USR/.ssh/authorized_keys" &&
	    chmod 700 "$VALT/home/$USR/.ssh" &&
	    chmod 600 "$VALT/home/$USR/.ssh/authorized_keys" &&
	    chown -R "$_ids" "$VALT/home/$USR/.ssh" || return 1
	# the host's ABI is the image's: its packages are the image's
	ASSUME_ALWAYS_YES=yes pkg -r "$VALT" install -q sudo git tmux \
	    libucl >/dev/null || return 1
	mkdir -p "$VALT/usr/local/etc/sudoers.d" &&
	    echo "$USR ALL=(ALL) NOPASSWD: ALL" \
	    >"$VALT/usr/local/etc/sudoers.d/$USR" &&
	    chmod 440 "$VALT/usr/local/etc/sudoers.d/$USR"
}

vm_make() {	# KEY
	_img=FreeBSD-$REL-$ARCH-zfs.raw
	_url=https://download.freebsd.org/releases/VM-IMAGES/$REL/$ARCH/Latest
	[ -n "${1:-}" ] && head -1 "$1" | grep -Eq '^(ssh|ecdsa)-' ||
	    fail "KEY: an ssh public key, a .pub file"
	[ -e "$DISK" ] && fail "$DISK is there: sudo sh $0 destroy"
	[ -e "$FW" ] || fail "no UEFI firmware: pkg install bhyve-firmware"
	mkdir -p "$VMDIR" || exit 2
	fetch -m -o "$VMDIR/$_img.xz" "$_url/$_img.xz" ||
	    fail "$_url/$_img.xz not fetched"
	fetch -o "$VMDIR/CHECKSUM" "$_url/CHECKSUM.SHA256" ||
	    fail "its checksum not fetched"
	_want=$(awk -v f="($_img.xz)" '$2 == f { print $4 }' "$VMDIR/CHECKSUM")
	[ -n "$_want" ] && [ "$(sha256 -q "$VMDIR/$_img.xz")" = "$_want" ] ||
	    fail "$_img.xz: not the image its checksum names"
	say "unpacking $_img"
	unxz -c "$VMDIR/$_img.xz" >"$DISK" || fail "$_img.xz not unpacked"
	rm -f "$VMDIR/$_img.xz" "$VMDIR/CHECKSUM"
	# the image grows its partition and pool to this at its first boot
	truncate -s "$SIZE" "$DISK" || fail "$DISK not grown"
	vm_open
	if ! vm_setup "$1"; then
		vm_close
		fail "not set up: sudo sh $0 destroy, and make again"
	fi
	vm_close
	say "made: sudo sh $0 run"
}

# The boot loop, which run starts under daemon(8): bhyve, and bhyve
# again after each reboot, until the VM powers off; then the tap run
# made, gone.
vm_boot() {
	read -r _tap <"$NET"
	while :; do
		# -u: its RTC in UTC, as FreeBSD reads it, not local time
		bhyve -c "$CPUS" -m "$MEM" -u -H -A -P -s 0,hostbridge \
		    -s 3,virtio-blk,"$DISK" -s 4,virtio-net,"$_tap",mac=$MAC \
		    -s 31,lpc -l com1,"${CONS}A" -l bootrom,"$FW","$VARS" \
		    "$NAME"
		_rc=$?
		bhyvectl --destroy --vm="$NAME" >/dev/null 2>&1
		# bhyve's status: 0 a reboot, 1 off, 2 halted, 3, 4 failed
		[ "$_rc" -eq 0 ] || break
		say "$(date): rebooted: booting it again"
	done
	ifconfig "$_tap" destroy
	rm -f "$NET"
	say "$(date): the VM ended, bhyve's status $_rc"
}

# The boot loop begun under daemon(8), in the background: run's and
# up's. What a restart of this host left of the last loop, its pid file
# and the name of a tap that is gone, cleared first.
vm_start() {
	running && fail "$NAME is running already: sudo sh $0 console"
	[ -e "$DISK" ] || fail "no VM: sudo sh $0 make KEY"
	[ -e "$FW" ] || fail "no UEFI firmware: pkg install bhyve-firmware"
	[ -e "$VARS" ] || cp "${FW%CODE.fd}VARS.fd" "$VARS" ||
	    fail "$VARS not made"
	# its disk must not be open on this host as well
	zpool list -H -o name "$VPOOL" >/dev/null 2>&1 &&
	    fail "its pool is imported here as $VPOOL: zpool export $VPOOL"
	mdconfig -l -v | awk -F '\t' -v f="$DISK" '$4 == f { found = 1 }
	    END { exit !found }' &&
	    fail "$DISK is attached here as a memory disk: mdconfig -d it"
	rm -f "$LOOP" "$NET"
	_nic=${NIC:-$(route -n get default |
	    awk '$1 == "interface:" { print $2 }')}
	[ -n "$_nic" ] || fail "no NIC: set NIC to the interface to bridge to"
	for _m in vmm nmdm if_bridge; do
		kldstat -q -m "$_m" || kldload "$_m" || fail "$_m not loaded"
	done
	sysctl -q net.link.tap.up_on_open=1 >/dev/null
	if ! ifconfig "$BR" >/dev/null 2>&1; then
		ifconfig bridge create name "$BR" >/dev/null ||
		    fail "no bridge made"
		if ! ifconfig "$BR" addm "$_nic" up; then
			ifconfig "$BR" destroy
			fail "$_nic: not bridged"
		fi
	fi
	_tap=$(ifconfig tap create) || fail "no tap made"
	if ! ifconfig "$BR" addm "$_tap"; then
		ifconfig "$_tap" destroy
		fail "$_tap: not bridged"
	fi
	echo "$_tap" >"$NET"
	daemon -o "$VMDIR/boot.log" -p "$LOOP" sh "$SELF" boot ||
	    fail "its boot loop not begun"
	say "booting: $_tap bridged to $_nic through $BR, $MEM, $CPUS CPUs"
}

vm_run() {
	vm_start
	vm_console
}

# Booted, as run boots it, and up when its sshd answers; three minutes
# is plenty for a boot. Running already is no failure, as at a second
# @reboot.
vm_up() {
	if running; then
		say "$NAME is running already"
		return 0
	fi
	vm_start
	_addr=${DEV_ADDR:-192.168.1.50}
	_addr=${_addr%/*}
	say "waiting for its sshd on $_addr, up to three minutes"
	_i=0
	while [ "$_i" -lt 36 ]; do
		if nc -z -w 2 "$_addr" 22 >/dev/null 2>&1; then
			say "up: its sshd answers on $_addr"
			return 0
		fi
		if [ "$_i" -gt 2 ] && ! running; then
			say "bhyve stopped; the end of $VMDIR/boot.log:"
			tail -20 "$VMDIR/boot.log"
			exit 1
		fi
		sleep 5
		_i=$((_i + 1))
	done
	say "booted, but nothing answers on $_addr:22 after three minutes"
	fail "its console: sudo sh $0 console (ifconfig vtnet0 there)"
}

vm_console() {
	running || fail "$NAME is not running: sudo sh $0 run"
	say "its console: root, no password; ~. leaves it (~~. through" \
	    "ssh) and the VM runs on"
	cu -l "${CONS}B" -s 115200
}

# ACPI's power button: the VM shuts itself down, and the loop ends.
vm_stop() {
	running || fail "$NAME is not running"
	pkill -TERM -f "bhyve: $NAME" || fail "no bhyve of $NAME"
	say "powering off; the loop ends when it has"
}

vm_destroy() {
	running && fail "$NAME is running: sudo sh $0 stop"
	if zpool list -H -o name "$VPOOL" >/dev/null 2>&1; then
		zpool export "$VPOOL" || fail "$VPOOL not exported"
	fi
	mdconfig -l -v | awk -F '\t' -v f="$DISK" '$4 == f { print $1 }' |
	    while read -r _md; do
		mdconfig -d -u "$_md"
	done
	rm -rf "$VMDIR" && say "$VMDIR gone"
}

[ "$(uname)" = FreeBSD ] || fail "FreeBSD only"
[ "$(id -u)" = 0 ] || fail "needs root (sudo)"
case ${1:-} in
make) vm_make "${2:-}" ;;
run) vm_run ;;
up) vm_up ;;
boot) vm_boot ;;
console) vm_console ;;
stop) vm_stop ;;
destroy) vm_destroy ;;
*) sed -n '/^#   sudo/,/^#$/p' "$0" | sed -e '/^#$/d' -e 's/^# //'; exit 2 ;;
esac
