#!/bin/sh
# So that service jail and jail(8) find the containers. shtetl itself
# does not need it: it starts each one from its own file.
echo '.include "/etc/jail.conf.d/*.conf";' >> /etc/jail.conf
