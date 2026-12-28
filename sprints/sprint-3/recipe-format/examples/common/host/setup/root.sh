#!/bin/sh
echo "$root_password" | pw usermod root -h 0

# ssh-keygen refuses what is not a public key, and the making fails.
echo "$ssh_key" | ssh-keygen -l -f -
umask 077
mkdir -p /root/.ssh
echo "$ssh_key" > /root/.ssh/authorized_keys
