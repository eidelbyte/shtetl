#!/bin/sh
sysrc postgresql_enable=YES
chown postgres:postgres /var/db/postgres

# The data outlives versions: make a new database only where none is.
[ -e /var/db/postgres/data18 ] || service postgresql initdb
