#!/bin/sh
# Root may log in with a key, never with a password.
echo "PermitRootLogin prohibit-password" >> /etc/ssh/sshd_config
