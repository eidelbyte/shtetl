#!/bin/sh
printf "Your user name: "
read -r name
pw useradd "$name" -m -G wheel -s /usr/local/bin/zsh || exit 1
until passwd "$name"; do
	echo "Try again."
done

echo "Your SSH public key, one line."
printf "key: "
read -r key
umask 077
mkdir -p "/home/$name/.ssh"
echo "$key" > "/home/$name/.ssh/authorized_keys"
chown -R "$name:$name" "/home/$name/.ssh"
