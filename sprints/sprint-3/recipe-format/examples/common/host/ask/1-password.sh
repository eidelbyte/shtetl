#!/bin/sh
echo "Root's password, for logging in at the machine itself."
until passwd root; do
	echo "Try again."
done
