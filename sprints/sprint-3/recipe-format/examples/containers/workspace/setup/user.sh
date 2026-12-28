#!/bin/sh
echo "$password" | pw useradd "$user" -m -G wheel \
    -s /usr/local/bin/zsh -h 0

echo "$ssh_key" | ssh-keygen -l -f -
umask 077
mkdir -p "/home/$user/.ssh"
echo "$ssh_key" > "/home/$user/.ssh/authorized_keys"
chown -R "$user:$user" "/home/$user/.ssh"
