#!/bin/sh
# tests/box/sysvm.sh -- shtetl-sys, the VM that m6-vm reboots: made and
# run as tests/box/devvm.sh makes and runs shtetl-dev, beside it on this
# host's network under a name, a MAC and an address of its own, through
# the bridge both share. Its zroot becomes a shtetl run, since a
# system's versions must live on the pool the loader boots, and it
# reboots into them many times, through outer space and for real;
# shtetl-dev stays the box. What m6-vm needs of it is what devvm.sh
# gives: FreeBSD's own ZFS VM image under UEFI, whose loader reads
# bootfs and lists the boot environments on the console; bhyve booted
# again after each real reboot; the console here, to boot an older
# version by hand; 16G of memory, since outer space holds a system's
# version in a memory disk (P4 took 7g for a 3.3 GB root); and the user
# claude with the key given.
#
#   sudo sh tests/box/sysvm.sh make KEY     made, KEY the user's ssh
#                                           public key, a .pub file
#   sudo sh tests/box/sysvm.sh run          booted, and booted again
#                                           after each reboot until it
#                                           powers off; its console here
#   sudo sh tests/box/sysvm.sh up           booted as run boots it, in
#                                           the background, waiting for
#                                           its sshd
#   sudo sh tests/box/sysvm.sh console      its console here again
#   sudo sh tests/box/sysvm.sh stop         powered off
#   sudo sh tests/box/sysvm.sh destroy      gone
#
# Its address is 192.168.1.51/24 where DEV_ADDR gives none, one outside
# the network's DHCP range as shtetl-dev's .50 is. Every other setting
# is devvm.sh's (VM_MEM, VMDIR, NIC and the rest), its directory
# /var/tmp/shtetl-sys. To have it come back when this host restarts:
#   @reboot  root  sh /path/to/shtetl/tests/box/sysvm.sh up
set -u
DEV_NAME=shtetl-sys
DEV_MAC=58:9c:fc:00:5e:5f
DEV_ADDR=${DEV_ADDR:-192.168.1.51/24}
# devvm.sh run in this shell: $0, its messages' and its boot loop's, is
# this script
. "$(dirname "$0")/devvm.sh"
