#!/bin/bash
# roundtrip.sh: launcher, KICKOFF by the mouse, the game, Escape, the launcher again, KICKOFF, Escape while it loads, QUIT
cd "$(dirname "$0")/.."; L=analysis/round.log; S=analysis/shots
ids() { powershell.exe -NoProfile -Command "Get-Process ncaa06 -ErrorAction SilentlyContinue | ? { \$_.Path -like '*build\\test*' } | % { \$_.Id }" | tr -d '\r'; }
esc() { powershell.exe -NoProfile -ExecutionPolicy Bypass -File analysis/key.ps1 $1 27; }
rm -f analysis/pad.txt; touch analysis/pad.txt
NCAA_SAVES=analysis/test_saves NCAA_PAD_FILE=analysis/pad.txt NCAA_LAUNCHER_TEST=600 NCAA_LAUNCHER_NEXT=8 NCAA_LAUNCHER_MOUSE="1500:move:1080:877,2000:down:1080:877,2100:up:1080:877" nohup ncaa06/build/test/ncaa06.exe --launcher > $L 2>&1 &
sleep 45; echo "wait:100
shot:$S/R1.bmp" >> analysis/pad.txt; sleep 4
a=$(ids); echo "game: $a"; date +%T.%N; esc $a; sleep 4; b=$(ids); date +%T; echo "after Escape: $b"
sleep 9; echo "second run: $(ids)"; esc $(ids); sleep 4; c=$(ids); echo "after Escape while loading: $c"
powershell.exe -NoProfile -Command "(Get-Process -Id $c).CloseMainWindow()"; sleep 2; echo "left: [$(ids)]"
grep -aE "^\[launcher\]|^\[LEAVE\]|FATAL|xception|FAULT" $L
