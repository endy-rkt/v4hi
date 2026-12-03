#!/bin/bash
# bench.sh <file.cpp> <tag> : fixed seeds x top opponents; prints per game and total diff
SEEDS="370460189 694049100 169295271"
OPPS=$(awk '{print $1}' topn.txt | head -${N:-8})
tot=0; w=0; l=0; d=0
for a in $OPPS; do for sd in $SEEDS; do
  ./cg.sh "$1" C++ $a "{\"game_options\":\"seed=$sd\"}" > logs/b_$2_${a}_$sd.txt
  sc=$(grep -oE 'scores: 0=-?[0-9]+ 1=-?[0-9]+' logs/b_$2_${a}_$sd.txt)
  if [ -z "$sc" ]; then echo "$a $sd: ERR $(grep -o '"detail": "[^"]*' logs/b_$2_${a}_$sd.txt | head -c 100)"; continue; fi
  x=$(echo $sc | sed -E 's/.*0=(-?[0-9]+) 1=(-?[0-9]+)/\1 \2/'); s0=${x% *}; s1=${x#* }
  tot=$((tot + s0 - s1)); [ $s0 -gt $s1 ] && w=$((w+1)); [ $s0 -lt $s1 ] && l=$((l+1)); [ $s0 -eq $s1 ] && d=$((d+1))
  echo "$2 $a seed=$sd: $s0-$s1"
done; done
echo "== $2: W$w L$l D$d totaldiff $tot"
