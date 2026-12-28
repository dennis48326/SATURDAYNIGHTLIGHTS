#!/bin/bash
# to_game.sh [VAR=value ..]: starts the game and goes to the kickoff of a Play Now game.
# Needs a saved profile (without one the game asks for a favourite team first).
cd "$(dirname "$0")/.."; P=analysis/play.sh
bash $P start "$@"; sleep 38
bash $P do START; sleep 7; bash $P do A; sleep 8            # title, PLAY NOW
bash $P do A; sleep 6; bash $P do A; sleep 7; bash $P do START; sleep 9   # teams, controller, studio intro
bash $P do A; sleep 9; bash $P do A; sleep 9; bash $P do A; sleep 6   # toss (one or two choices), kickoff play
