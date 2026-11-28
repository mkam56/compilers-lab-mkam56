# Домашняя работа №3

### Этап 1. Статическая библиотека

```bash
gcc -c vector_math.c -o vector_math.o
ar rcs libmath_static.a vector_math.o
g++ -c main.cpp -o main.o
g++ main.o -L. -lmath_static -o app_static
./app_static
```

```text
Library version: v2.4.1-release
Dot product result: 32
```

1. Флаги `ar`: `r` добавляет файлы или заменяет одноимённые, `c` создаёт архив без предупреждения, `s` записывает индекс символов. Если выполнить команду второй раз, `vector_math.o` обновится, второй копии не будет.

2. В выводе `nm main.o` есть строки:

```text
                 U dot_product
                 U get_lib_version
0000000000000000 T main
```

`main` — специальная функция входа в программу, в используемом ABI её имя не меняется. Код запуска ищет её по имени `main`. Две функции библиотеки имеют простые имена из-за `extern "C"` в заголовке.

### Этап 2. Динамическая библиотека

1. Проверены команды:

```bash
gcc -c vector_math.c -o vector_math_nopic.o
gcc -shared -o libmath_broken.so vector_math_nopic.o
```

Ошибок и предупреждений нет, библиотека собралась и без `-fPIC`. В этом примере используется локальная переменная `static LIB_VERSION`, и полученных относительных обращений достаточно для сборки `.so` на x86_64. Для другого кода без `-fPIC` сборка может закончиться ошибкой.

Рабочая сборка с PIC:

```bash
gcc -c -fPIC vector_math.c -o vector_math_pic.o
gcc -shared -o libmath_dynamic.so vector_math_pic.o
g++ main.o -L. -lmath_dynamic -o app_dynamic
LD_LIBRARY_PATH=. ./app_dynamic
```

```text
Library version: v2.4.1-release
Dot product result: 32
```

`-L.` задаёт путь поиска при линковке. Для запуска также нужен путь поиска загрузчика: здесь используется `LD_LIBRARY_PATH=.`.

2. Команда `size app_static app_dynamic`:

```text
text	   data	    bss	    dec	    hex	filename
   2548	    656	    280	   3484	    d9c	app_static
   2517	    680	    280	   3477	    d95	app_dynamic
```

`text` уменьшился с 2548 до 2517 байт, на 31 байт. Код функций теперь находится в `libmath_dynamic.so` и загружается отдельно. В программе остаются обращения к этим функциям и служебный код динамической линковки, поэтому разница в размере небольшая.

### Этап 3. Порядок компоновки

Неправильный порядок:

```bash
g++ -L. -lmath_dynamic main.o -o app_wrong_order
```

```text
/usr/bin/ld: main.o: in function `main':
main.cpp:(.text+0x63): undefined reference to `get_lib_version'
/usr/bin/ld: main.cpp:(.text+0xb4): undefined reference to `dot_product'
collect2: error: ld returned 1 exit status
```

1. `U` — неразрешённые ссылки, `D` — известные определения, `E` — включённые объектные файлы. Когда компоновщик читает `main.o`, он добавляет его в `E`, `main` — в `D`, а `get_lib_version` и `dot_product` — в `U`.

В этой сборке включён `--as-needed`. Если `.so` стоит первой, ссылок на её функции ещё нет и компоновщик не сохраняет её как нужную зависимость. Затем появляется `main.o`, но ссылки из `U` уже нечем разрешить. Поэтому библиотеку нужно указать после объектного файла. Для статического архива похожая ситуация: из него извлекаются только файлы, нужные для текущих ссылок из `U`.

Правильный порядок сначала создаёт ссылки, затем разрешает их библиотекой:

```bash
g++ main.o -L. -lmath_dynamic -o app_correct
LD_LIBRARY_PATH=. ./app_correct
```

```text
Library version: v2.4.1-release
Dot product result: 32
```

### Этап 4. Name mangling и extern "C"

В варианте `no_extern/` убран блок `extern "C"`:

```bash
g++ -c no_extern/main.cpp -o no_extern/main.o
g++ no_extern/main.o -L. -lmath_dynamic -o no_extern/app
```

```text
/usr/bin/ld: no_extern/main.o: in function `main':
main.cpp:(.text+0x63): undefined reference to `get_lib_version()'
/usr/bin/ld: main.cpp:(.text+0xb4): undefined reference to `dot_product(int const*, int const*, int)'
collect2: error: ld returned 1 exit status
```

1. Сравнение имён:

```bash
nm no_extern/main.o | grep -E 'dot_product|get_lib_version'
nm libmath_dynamic.so | grep -E 'dot_product|get_lib_version'
```

```text
U _Z11dot_productPKiS0_i
                 U _Z15get_lib_versionv
000000000000110a T dot_product
00000000000010f9 T get_lib_version
```

В C++ имена стали `_Z11dot_productPKiS0_i` и `_Z15get_lib_versionv`: в них закодированы имена функций и типы параметров. В библиотеке, собранной из C, остались `dot_product` и `get_lib_version`. Имена не совпадают, поэтому возникает ошибка. Чтобы исправить её, нужно вернуть `extern "C"` в заголовок.
