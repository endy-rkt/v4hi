#!/bin/bash
# usage: cg.sh <file> <language> [opponent] -> prints log
API=https://www.codingame.com/api/v1
CH=odc-2026-qualifications-moj684
cg() { curl -s -H "Authorization: Bearer $(cat ~/.config/codingame/token)" "$@"; }
OPP=${3:-default}
EXTRA=${4:-{\}}
R=$(jq -n --rawfile code "$1" --arg lang "$2" --arg opp "$OPP" --argjson extra "$EXTRA" '{language: $lang, code: $code, opponents: [$opp]} + $extra' \
  | cg -X POST "$API/challenges/$CH/test-games?wait=30" -H 'Content-Type: application/json' --data-binary @-)
while echo "$R" | jq -e '.status=="running" or .status=="pending"' >/dev/null 2>&1 && [ -z "$(echo "$R" | jq -r '.log // empty')" ]; do
  ID=$(echo "$R" | jq -r .test_game_id)
  R=$(cg "$API/test-games/$ID?wait=30&format=json")
done
echo "$R" | jq -r 'if .log then .log else . end'
