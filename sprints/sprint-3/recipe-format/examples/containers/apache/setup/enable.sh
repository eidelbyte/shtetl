#!/bin/sh
sysrc apache24_enable=YES
sed -i '' 's/^Listen 80$/Listen 8080/' /usr/local/etc/apache24/httpd.conf
