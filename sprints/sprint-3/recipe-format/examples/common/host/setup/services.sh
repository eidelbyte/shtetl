#!/bin/sh
sysrc zfs_enable=YES
sysrc sshd_enable=YES
sysrc shtetl_enable=YES
sysrc clear_tmp_enable=YES

# The clock is set once at start, however far off, then kept.
sysrc ntpd_enable=YES
sysrc ntpd_sync_on_start=YES

# No mouse daemon for a USB mouse, such as a KVM's.
sysrc moused_nondefault_enable=NO
