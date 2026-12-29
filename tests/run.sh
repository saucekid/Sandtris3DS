#!/bin/sh
# Builds the PC tests, then runs every test at the same time. From the 3ds folder: sh tests/run.sh
cd "$(dirname "$0")/.." || exit 1
cmd.exe //c 'tests\build.cmd' > build.log 2>&1 || { cat build.log; rm -f build.log; exit 1; }
grep -i warning build.log; rm -f build.log
bad=0; pids=""
for t in falls bridges wet buckets fine toys toyEdges sameSeed saves clean lossy awful endings ends rooms hanging sinks depthOfTools liar bots middle peak visits swim turns helps favour plugger bulge walls squeezer midway boss1 boss2 boss3 boss4 boss5 boss6 boss7 boss8 boss9 ice loop rewinds learns painter touches unstuck brimful waits levels chains bare buries purse clubs buttons lessons shows notes frames grows reels links puzzles shelf bench; do
    ./build/host/test_core.exe $t > build/host/$t.txt 2>&1 & pids="$pids $!:$t"
done
for p in $pids; do wait "${p%%:*}" || { bad=1; echo "FAILED: ${p#*:}"; }; done
for t in falls bridges wet buckets fine toys toyEdges sameSeed saves clean lossy awful endings ends rooms hanging sinks depthOfTools liar bots middle peak visits swim turns helps favour plugger bulge walls squeezer midway boss1 boss2 boss3 boss4 boss5 boss6 boss7 boss8 boss9 ice loop rewinds learns painter touches unstuck brimful waits levels chains bare buries purse clubs buttons lessons shows notes frames grows reels links puzzles shelf bench; do cat build/host/$t.txt; done
exit $bad
