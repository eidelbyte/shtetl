#!/bin/sh
# shtetl and zfs_rebase, from the machine that builds this.
make -C /root/shtetl install DESTDIR="$SHTETL_ROOT" &&
    cp -p /usr/local/sbin/zfs_rebase /usr/local/sbin/zfs_rebase-picker \
    "$SHTETL_ROOT/usr/local/sbin/"
