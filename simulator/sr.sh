#!/bin/sh
cd /tmp/b; SDC=${SDC:-/tmp/v6/card/APPS} timeout ${T:-118} python3 sysrun.py "$@" | grep -v "poll\|^KEY\|^patch" | tail -${N:-6} | cut -c1-2600
