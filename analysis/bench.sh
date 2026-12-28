#!/bin/bash
# bench.sh <name> <scale> [VAR=value ..]: BSEC (90) seconds of plays; analysis/bench-<name>.log and its summary (benchsum.py)
cd "$(dirname "$0")/.."; n=$1; s=$2; shift 2; P=analysis/play.sh
bash analysis/to_game.sh NCAA_RENDER_SCALE=$s NCAA_FRAME_LOG=1 "$@"
F=$(grep -a '^\[FRAMEF\]' analysis/play.log | tail -1 | cut -d' ' -f2)
nvidia-smi --query-gpu=clocks.gr,utilization.gpu,power.draw --format=csv,noheader,nounits -lms 500 > analysis/smi-$n.csv & SM=$!
E=$((SECONDS+${BSEC:-90})); while [ $SECONDS -lt $E ]; do bash $P do A; sleep 1.3; done
kill $SM; bash $P stop; sleep 1; cp analysis/play.log analysis/bench-$n.log; echo "[BENCH] start $F" >> analysis/bench-$n.log
py -3 analysis/benchsum.py analysis/bench-$n.log
