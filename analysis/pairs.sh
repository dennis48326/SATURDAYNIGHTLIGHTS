#!/bin/bash
# pairs.sh <prefix> <count> [VAR=value ..]: <count> pairs of back-to-back frames (<prefix><nn>x / y) through a drive
cd "$(dirname "$0")/.."; P=analysis/play.sh; N=$1; C=$2; shift 2
bash analysis/to_game.sh "$@"
for i in $(seq -w $C); do bash $P do A; sleep 2.6; printf 'shot:analysis/shots/%s%sx.bmp\nshot:analysis/shots/%s%sy.bmp\n' $N $i $N $i >> analysis/pad.txt; sleep 1.4; done
bash $P alive; bash $P stop
