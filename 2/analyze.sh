#!/usr/bin/env bash
set -eu
cd "$(dirname "$0")"
mkdir -p logs
{ uname -sm; gcc --version; ld --version; } > logs/environment.txt
size core.o legacy.o hotfix.o main.o > logs/size.txt
stat -c '%n %s bytes' core.o legacy.o hotfix.o main.o > logs/file_sizes.txt
nm core.o legacy.o hotfix.o main.o > logs/nm.txt
nm -S core.o legacy.o hotfix.o main.o > logs/nm_sizes.txt
readelf -sW core.o legacy.o hotfix.o main.o > logs/symbols.txt
readelf -SW core.o legacy.o hotfix.o main.o > logs/sections.txt
strings -a core.o > logs/strings_core.txt
objdump -dr -Mintel core.o legacy.o hotfix.o main.o > logs/disassembly.txt
gcc -fcommon core.o legacy.o hotfix.o main.o -o app > logs/link_common.txt 2>&1
gcc -fno-common main.o hotfix.o legacy.o core.o -o app_better > logs/link_no_common.txt 2>&1
./app > logs/run_app.txt
./app_better > logs/run_app_better.txt
nm -S app | grep system_mode > logs/app_symbol.txt
readelf -sW app > logs/app_symbols.txt
readelf -SW app > logs/app_sections.txt
gcc -fno-common -c hotfix.c -o hotfix_no_common.o
if gcc -fno-common main.o hotfix_no_common.o legacy.o core.o -o app_conflict > logs/link_conflict.txt 2>&1; then
    echo 'Expected duplicate definition error' >&2
    exit 1
fi
gcc -fno-common -c hotfix_fixed.c -o hotfix_fixed.o
gcc -fno-common main.o hotfix_fixed.o legacy.o core.o -o app_fixed > logs/link_fixed.txt 2>&1
./app_fixed > logs/run_fixed.txt
nm hotfix_no_common.o hotfix_fixed.o > logs/fix_symbols.txt
