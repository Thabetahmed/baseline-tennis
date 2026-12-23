#!/bin/bash
# Downloads the motion capture clips the players' movement is built from (CMU database, free for commercial use).
D="$(cd "$(dirname "$0")/.." && pwd)/assets_src/mocap/bvh"; mkdir -p "$D" && cd "$D" || exit 1
export B=https://raw.githubusercontent.com/una-dinosauria/cmu-mocap/master/data
for c in 102_{05,06,07,08,09,10,22,23,24,25,26,27,28,30} 127_{03,04,05,06,07,08,09,10,11,12,13,14,15,16,17,18,19,20} 16_{08,15,16,21,22,35,36,45,46,49,50,55,56,57} 104_{04,06,08,09,10,53,54,55,56,57} 35_{01,17,18,20,22,24} 09_{01,02,05,07} 69_{34,36,38,40,42,46,60,64,66} 40_{02,04} 41_{02,04} 76_{09,11} 83_{02,20,24,33,45,55} 113_{17,18}; do
	[ -s $c.bvh ] || echo $c
done | xargs -P 8 -I{} sh -c 's=$(echo {} | cut -d_ -f1); curl -sfL --retry 3 -o {}.bvh $B/$(printf %03d $(expr $s + 0))/{}.bvh || echo "missing {}"'
ls | wc -l; du -sh .
