#!/usr/bin/env bash
# Balance report: AI vs AI (compare with pro tennis) and a simulated human vs each level.
cd "$(dirname "$0")"; S=build/core/sim_matches; N=${1:-12}; T=$(mktemp -d)
nice timeout 45 $S ai 3 1 0 $N 1 1 > $T/1 & nice timeout 45 $S ai 1 1 1 $N 2 0 > $T/2 & nice timeout 45 $S ai 2 1 2 $N 3 3 > $T/3 &
nice timeout 45 $S human 1 0 0 $N 4 > $T/4 & wait
nice timeout 45 $S human 1 1 0 $N 5 > $T/5 & nice timeout 45 $S human 3 2 0 $N 6 > $T/6 &
nice timeout 45 $S human 0 1 0 $N 8 0.025 > $T/7 & nice timeout 45 $S tap 0 0 0 $N 7 > $T/8 & wait
cat $T/*
