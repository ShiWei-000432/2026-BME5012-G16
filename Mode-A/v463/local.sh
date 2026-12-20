#!/bin/bash
set -eu
cd "$(dirname "$0")"
out=$(mktemp -d)
for t in test sim safety;do
 cc -fsanitize=address,undefined -O2 stm32/$t.c -o "$out/$t"
 "$out/$t"
done
c++ -std=c++17 -fsanitize=address,undefined lease.cpp -o "$out/lease"
"$out/lease"
cc -fsanitize=address,undefined -O2 -c board.c -o "$out/board.o"
c++ -std=c++17 -fsanitize=address,undefined integration.cpp "$out/board.o" -o "$out/both"
"$out/both"
