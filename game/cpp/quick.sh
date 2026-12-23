#!/usr/bin/env bash
# Builds and runs just the simulation and network tests: no engine needed, takes a few seconds.
cd "$(dirname "$0")" && out=build/core && mkdir -p $out
C="nice g++ -std=c++17 -O2 -Wall -Wextra -Icore"
for f in physics score sim human ai net; do $C -c core/$f.cpp -o $out/$f.o & done; wait
for t in core_tests net_tests sim_matches; do $C tests/$t.cpp $out/{physics,score,sim,human,ai,net}.o -o $out/$t & done; wait
[ "$1" = build ] && exit
$out/core_tests > $out/core.txt & a=$!; $out/net_tests > $out/net.txt & b=$!
wait $a; x=$?; wait $b; y=$?; cat $out/core.txt $out/net.txt; exit $((x + y))
