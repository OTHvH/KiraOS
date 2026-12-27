#!/bin/bash
# puts the new system in and makes h7.snap at the start screen
cd /tmp/b; export SDC=${SDC:-/tmp/v6/card/APPS}
python3 inject.py clean.snap v7.snap && cp /tmp/v6/out/syms v7.syms && cp v7.syms h7.syms && timeout 60 python3 mk.py v7.snap h7.snap side,1 ok,3 end,5 5,1 end,3 end,1 | grep -v poll | tail -1
