#!/bin/bash
# play.sh start [VAR=value ..] | do <line>.. (pad-file lines: A, START:200, wait:500, shot:<file.bmp>, quit) | see <name> | alive | stop
cd "$(dirname "$0")/.."; PF=analysis/pad.txt
case $1 in
start) shift; [ -s analysis/play.pid ] && kill $(cat analysis/play.pid) 2>/dev/null; rm -f $PF; touch $PF; env NCAA_SAVES=analysis/test_saves NCAA_PAD_FILE=$PF NCAA_ICALL_STACK=1 RECOMP_MUTE=1 "$@" nohup ncaa06/build/test/ncaa06.exe > analysis/play.log 2>&1 & echo $! > analysis/play.pid;;
do) shift; for l in "$@"; do echo "$l" >> $PF; done;;
see) shift; for n in "$@"; do rm -f analysis/shots/$n.bmp; echo "shot:analysis/shots/$n.bmp" >> $PF; for i in $(seq 40); do [ -s analysis/shots/$n.bmp ] && break; sleep 0.5; done; done; sleep 0.5; py -3 analysis/png.py analysis/shots/$n.bmp;;
alive) kill -0 $(cat analysis/play.pid) 2>/dev/null && echo alive || echo DEAD;;
stop) kill $(cat analysis/play.pid); : > analysis/play.pid;;
esac
