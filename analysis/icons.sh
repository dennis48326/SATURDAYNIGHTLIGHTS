#!/bin/bash
# icons.sh <name> [VAR=value ..]: plays on, holding the black button (play art, receiver icons) between
# presses of A; <name>1..9.bmp are taken during the holds. Some of them land before a snap.
cd "$(dirname "$0")/.."; P=analysis/play.sh; N=$1; shift
bash analysis/to_game.sh "$@"; bash $P do A wait:1200 A wait:900 A; sleep 15
for i in 1 2 3 4 5 6 7 8 9; do echo A >> analysis/pad.txt; echo "wait:3000" >> analysis/pad.txt; echo "BLACK:1800:analysis/shots/$N$i.bmp" >> analysis/pad.txt; echo "wait:600" >> analysis/pad.txt; done
sleep 58; bash $P alive; bash $P stop
