#!/bin/bash
set -eu
cd "$(dirname "$0")/.."
tmp=$(mktemp -d)
echo "Temporary build: $tmp"
shasum -a 256 -c SHA256SUMS
for src in stm32/test.c stm32/wire.cpp esp32/{test,block,pixels,callback}.cpp tests/policy.cpp; do
  echo "$src"
  case "$src" in
   *.c) cc -O2 -fsanitize=address,undefined "$src" -o "$tmp/check";;
   *) c++ -std=c++17 -fsanitize=address,undefined "$src" -o "$tmp/check";;
  esac
  "$tmp/check"
done
python3 -m compileall -q desktop
cp -R stm32 "$tmp/"
bash "$tmp/stm32/build.sh"
cmp images/preview.bin "$tmp/stm32/preview.bin"
echo PASS
