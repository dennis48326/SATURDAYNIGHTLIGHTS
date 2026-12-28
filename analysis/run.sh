#!/bin/bash
# run.sh <seconds> [VAR=value ..]: an unattended run; log = analysis/run.log
cd "$(dirname "$0")/.."; T=$1; shift
env NCAA_SAVES=saves "$@" timeout -k 2 $T ncaa06/build/RelWithDebInfo/ncaa06.exe > analysis/run.log 2>&1; echo "exit $?"; wc -l analysis/run.log
