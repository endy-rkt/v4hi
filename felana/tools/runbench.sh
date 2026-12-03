#!/bin/bash
for t in "$@"; do N=6 ./bench.sh v$t.cpp $t > bench_$t.txt 2>&1; done
