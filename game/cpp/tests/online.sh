#!/bin/bash
# Two copies of the game (set GUEST to test a packaged one as the guest) on this computer find each other and play. Usage: online.sh [code|address|live|crash|leave|wrong]
#   code     by invitation code, two matches, both must agree on every call        address  the same, by typed address
#   live     by code through the real ntfy.sh (only this computer's own 127.0.0.1 address is sent)
#   lan      by code as real players do (asks the STUN servers, uses the real local addresses), but with the local meeting point
#   crash    the guest's game dies during the match      leave  the guest quits      wrong  a code nobody uses
cd "$(dirname "$0")/../.." || exit 1
W=${1:-code}; T=$(mktemp -d); PORT=$((28100 + RANDOM % 800))
python3 -I cpp/tests/meeting_point.py $PORT & S=$!
trap 'kill $S $A $B 2>/dev/null; rm -rf "$T"' EXIT
MEET=http://127.0.0.1:$PORT; [ $W = live ] && MEET=https://ntfy.sh
Q=--quiet; [ $W = lan ] && Q=
G="--headless --path . -- $Q --meet=$MEET --speed=${SPEED:-8} --bot --log --format=0"
XDG_DATA_HOME=$T/a timeout 80 ../tools/godot $G --name=Ana --online=host > $T/a.txt 2>&1 & A=$!
for i in $(seq 80); do CODE=$(sed -n 's/^CODE \(.\+\) AT .*/\1/p' $T/a.txt); [ -n "$CODE" ] && break; sleep .1; done
[ $W = address ] && CODE=127.0.0.1:$(sed -n 's/^CODE .* AT \(.\+\)/\1/p' $T/a.txt)
[ $W = wrong ] && CODE=ABCDE-FGH23
XDG_DATA_HOME=$T/b timeout 80 ${GUEST:-../tools/godot} ${GUEST:+--headless} $([ -z "$GUEST" ] && echo $G || echo -- ${G#*-- }) --name=Ben --online="$CODE" $([ $W = leave ] && echo --quit-at=60) > $T/b.txt 2>&1 & B=$!
[ $W = crash ] && { until [ $(grep -c ^CALL $T/a.txt) -ge 2 ] || ! kill -0 $A 2>/dev/null; do sleep .2; done; pkill -9 -P $B; }
[ $W = wrong ] && { wait $B; kill $A; }
wait $A 2>/dev/null; EA=$?; wait $B 2>/dev/null; EB=$?
grep ^CALL $T/a.txt > $T/ca; grep ^CALL $T/b.txt > $T/cb
echo "== $W: host $EA guest $EB, joined with $CODE, $(wc -l < $T/ca) and $(wc -l < $T/cb) calls"
grep -hE '^CALL.*over|^LINK|^STATUS|^FAILED|^ENDED|^ERROR|SCRIPT' $T/a.txt $T/b.txt | uniq -c | head -24
diff $T/ca $T/cb > $T/d; SAME=$?
case $W in
	crash) grep -q '^ENDED The connection to Ben was lost' $T/a.txt ;;
	leave) grep -q '^ENDED Ben left' $T/a.txt ;;
	wrong) grep -q '^FAILED No match was found' $T/b.txt ;;
	*) [ $EA = 0 ] && [ $EB = 0 ] && [ $SAME = 0 ] && [ $(grep -c over $T/ca) = 2 ] ;;
esac && echo "RESULT $W: PASS" || { echo "RESULT $W: FAIL"; head -n 5 $T/d; tail -n 5 $T/a.txt; tail -n 5 $T/b.txt; exit 1; }
