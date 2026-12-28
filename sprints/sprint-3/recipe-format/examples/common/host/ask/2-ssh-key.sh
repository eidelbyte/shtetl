#!/bin/sh
echo "Your SSH public key, one line, for logging in as root."
echo "Leave it empty to add one later."
umask 077
mkdir -p /root/.ssh
while printf "key: " && read -r key && [ -n "$key" ]; do
	if echo "$key" | ssh-keygen -l -f -; then
		echo "$key" >> /root/.ssh/authorized_keys
		break
	fi
	echo "That is not a public key. Try again."
done
