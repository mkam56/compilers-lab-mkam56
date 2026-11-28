#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")"
# Можно переопределить для CPU с другой длиной кэш-линии.
line=${CACHE_LINE_SIZE:-$(getconf LEVEL1_DCACHE_LINESIZE)}
[[ "$line" =~ ^[0-9]+$ ]] && (( line >= 16 ))
g++ -std=c++17 -O3 -g -Wall -Wextra -Wpedantic -pthread -DCACHE_LINE_SIZE="$line" false_sharing.cpp -o false_sharing
lscpu > linux_cpu.txt
# Выберите два разных физических ядра по lscpu -e=CPU,CORE,SOCKET.
# Если CPUS не задан, программа выбирает два первых разрешённых логических CPU.
if [[ -n "${CPUS:-}" ]]; then
    taskset -c "$CPUS" ./false_sharing both | tee results_b_linux.txt
    perf c2c record -o perf.data -- taskset -c "$CPUS" ./false_sharing adjacent 500000000
else
    ./false_sharing both | tee results_b_linux.txt
    perf c2c record -o perf.data -- ./false_sharing adjacent 500000000
fi
perf c2c report -i perf.data --stdio > perf_c2c.txt
