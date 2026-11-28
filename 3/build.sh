#!/usr/bin/env bash
set -eu
cd "$(dirname "$0")"
mkdir -p logs
{ uname -sm; gcc --version; g++ --version; ld --version; } > logs/environment.txt
gcc -c vector_math.c -o vector_math.o
ar rcs libmath_static.a vector_math.o
ar rcs libmath_static.a vector_math.o
ar t libmath_static.a > logs/archive.txt
g++ -c main.cpp -o main.o
nm main.o > logs/nm_main.txt
g++ main.o -L. -lmath_static -o app_static
./app_static > logs/run_static.txt
gcc -c vector_math.c -o vector_math_nopic.o
set +e
gcc -shared -o libmath_broken.so vector_math_nopic.o > logs/link_nopic.txt 2>&1
printf '%s\n' "$?" > logs/link_nopic.status
set -e
readelf -rW vector_math_nopic.o > logs/relocations_nopic.txt
gcc -c -fPIC vector_math.c -o vector_math_pic.o
gcc -shared -o libmath_dynamic.so vector_math_pic.o
g++ main.o -L. -lmath_dynamic -o app_dynamic
size app_static app_dynamic > logs/size.txt
nm -D libmath_dynamic.so > logs/nm_library.txt
readelf -dW app_dynamic > logs/dynamic.txt
LD_LIBRARY_PATH=. ./app_dynamic > logs/run_dynamic.txt
set +e
g++ -L. -lmath_dynamic main.o -o app_wrong_order > logs/link_wrong_order.txt 2>&1
printf '%s\n' "$?" > logs/link_wrong_order.status
set -e
g++ main.o -L. -lmath_dynamic -o app_correct
LD_LIBRARY_PATH=. ./app_correct > logs/run_correct.txt
g++ -Wl,--no-as-needed -L. -lmath_dynamic main.o -o app_no_as_needed
LD_LIBRARY_PATH=. ./app_no_as_needed > logs/run_no_as_needed.txt
g++ -c no_extern/main.cpp -o no_extern/main.o
set +e
g++ no_extern/main.o -L. -lmath_dynamic -o no_extern/app > logs/link_no_extern.txt 2>&1
printf '%s\n' "$?" > logs/link_no_extern.status
set -e
nm no_extern/main.o > logs/nm_no_extern.txt
nm libmath_dynamic.so > logs/nm_shared.txt
{ nm no_extern/main.o | grep -E 'dot_product|get_lib_version'; nm libmath_dynamic.so | grep -E 'dot_product|get_lib_version'; } > logs/mangling.txt
g++ -### main.o -L. -lmath_dynamic -o app_dynamic 2> logs/linker_options.txt
