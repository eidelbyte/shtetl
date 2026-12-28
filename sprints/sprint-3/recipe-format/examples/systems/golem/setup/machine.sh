#!/bin/sh
sysrc hostname=golem.shtetl

# The RTL8125 network card. FreeBSD has the driver since 15.2.
sysrc ifconfig_rge0=DHCP

# The disk is encrypted, so the kernel needs both before it has a root.
sysrc -f /boot/loader.conf geom_eli_load=YES
sysrc -f /boot/loader.conf zfs_load=YES
