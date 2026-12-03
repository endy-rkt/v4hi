#!/bin/bash
# cmp.sh tagA tagB : matched games diff
join <(grep -E "seed=" bench_$1.txt | grep -v ERR | awk '{split($4,a,"-"); print $2"_"$3, a[1]-a[2]}' | sort) <(grep -E "seed=" bench_$2.txt | grep -v ERR | awk '{split($4,a,"-"); print $2"_"$3, a[1]-a[2]}' | sort) | awk '{print; sa+=$2; sb+=$3; n++} END {print "matched",n," '$1'",sa," '$2'",sb}'
