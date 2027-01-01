#!/bin/sh
# Simülatörü derler ve çalıştırır. Sıfırdan başlamak için: rm -rf sim/.build
set -e
cd "$(dirname "$0")"
mkdir -p .build
c++ -std=c++17 -O1 -Wall -pthread -DSIM_DATA="\"$PWD/.build/data\"" -Ishim main.cpp -o .build/sim
exec "$PWD/.build/sim"
