#!/bin/sh
# ctx.sh ADDR [BEFORE] [AFTER]: the firmware's code around an address (stock records; read, keep out of git)
R=../research/meter/rec
A=$(printf "%d" $1); B=${2:-48}; C=${3:-16}
PY=/opt/homebrew/bin/python3.12   # Homebrew's Python 3.12 when it is there, else the python3 on the PATH (as live.sh)
[ -x "$PY" ] || PY=python3
"$PY" -I ../tools/bfin_sweep.py $R $(printf "0x%x 0x%x" $((A-B)) $((A+C))) | grep -v "^=="
