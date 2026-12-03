#!/bin/bash
# online.sh <file.cpp> <tag> : play vs top-5 agents, append results + maps
for a in $(awk "{print \$1}" topn.txt | head -${N:-8}); do
  ./cg.sh "$1" C++ $a > logs/$2_$a.txt
  sc=$(grep scores logs/$2_$a.txt); mx=$(grep -oE 't[0-9]+ [0-9.]+ms' logs/$2_$a.txt | awk '{print $2}' | sort -n | tail -1)
  echo "$2 vs $a: $sc max=$mx"
  m=$(grep -oE 'MAP [0-9 ]+' logs/$2_$a.txt | head -1); st=$(grep -oE 'START [0-9]+ [0-9]+' logs/$2_$a.txt | head -1)
  if [ -n "$m" ] && [ -n "$st" ]; then set -- "$1" "$2"; python3 -c "
import sys; m=sys.argv[1].split()[1:]; s=sys.argv[2].split()[1:]
line=' '.join([m[0],m[1],s[0],s[1]]+m[2:]); L=open('maps.txt').read().split('\n')
open('maps.txt','a').write(line+'\n') if line not in L else None" "$m" "$st"; fi
done
