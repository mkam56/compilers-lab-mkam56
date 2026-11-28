# Домашняя работа №2

### Этап 0. Размеры файлов и секций

1. Команда `size core.o legacy.o hotfix.o main.o`:

```text
   text	   data	    bss	    dec	    hex	filename
    266	   4040	  50000	  54306	   d422	core.o
    172	      0	      4	    176	     b0	legacy.o
    127	      0	      0	    127	     7f	hotfix.o
    118	      0	      0	    118	     76	main.o

```

2. Аномально большая `.bss` находится в `core.o`: 50000 байт занимает локальный `large_buffer` (`nm -S`). Сам файл занимает только 6200 байт. Секция `.bss` имеет тип `NOBITS`: её содержимое не хранится на диске, в ELF записаны размер и параметры секции. При загрузке программы для неё выделяется память с нулевым содержимым.

`dec` — сумма `text + data + bss`, а не размер файла на диске, поэтому здесь он тоже большой.

### Этап 1. Строки

Команды:

```bash
readelf -SW core.o legacy.o hotfix.o main.o
strings -a core.o
```

3. Секция называется `.rodata`, её индекс в `core.o` — 5, размер — `0x4c` (76 байт). В `legacy.o` и `hotfix.o` её нет. Она содержит данные только для чтения, в том числе строки.

4. Секретный токен:

```text
FLAG{b1nary_4rch4eology_2026}
```

### Этап 2. Символы

5. Команда `nm core.o legacy.o hotfix.o main.o`:

```text

core.o:
0000000000000020 D config_table
0000000000000000 t internal_cleanup
0000000000000000 b large_buffer
0000000000000012 T print_status
                 U printf
0000000000000020 R secret_token
0000000000000000 D system_mode
0000000000000000 D welcome_msg

legacy.o:
000000000000001a T apply_legacy_patch
0000000000000000 b legacy_counter
0000000000000000 t legacy_helper
0000000000000004 C system_mode

hotfix.o:
0000000000000000 T apply_hotfix
0000000000000004 C system_mode

main.o:
                 U apply_hotfix
0000000000000000 T main
                 U print_status

```

Повторяются `system_mode`, `apply_hotfix`, `print_status`. Для последних двух это обычная пара: определение функции в одном модуле и ссылка на неё в `main.o`.

6. Секции определены командой `readelf -sW core.o legacy.o hotfix.o main.o`:

| Имя | Файл | Тип nm | Ndx | Секция |
| --- | --- | --- | --- | --- |
| system_mode | core.o | D | 3 | .data |
| system_mode | legacy.o | C | COM | COMMON, секция ещё не выделена |
| system_mode | hotfix.o | C | COM | COMMON, секция ещё не выделена |
| apply_hotfix | hotfix.o | T | 1 | .text |
| apply_hotfix | main.o | U | UND | Не определён в этом файле |
| print_status | core.o | T | 1 | .text |
| print_status | main.o | U | UND | Не определён в этом файле |

7. В `hotfix.c` переменная — массив из четырёх `char`. В `core.o` она занимает 4 байта в `.data`, в `legacy.o` — 4 байта в COMMON. По одной таблице символов точный тип узнать нельзя.

```bash
objdump -dr -Mintel core.o legacy.o
```

В `core.o` переменная читается как 32-битное число и выводится через `%d`, а `legacy.o` записывает в неё число 42. Судя по этому, в этих модулях она используется как `int`.

Получается, одна переменная используется и как число, и как массив символов. После записи `ABC\0` вместо режима получается число 4407873.

### Этап 3. Компоновка

8. Команда:

```bash
gcc -fcommon core.o legacy.o hotfix.o main.o -o app
```

Ошибок и предупреждений нет. Компоновщик выбрал определение из `core.o` вместо COMMON из других модулей. Он не проверяет совместимость исходных C-типов; все три символа имеют размер 4 байта.

Проверка `./app`:

```text
System Initialized v1.0, Mode: 1
System Initialized v1.0, Mode: 4407873

```

### Этап 4. Исполняемый файл и исправление

9. Команда `nm -S app | grep system_mode`:

```text
0000000000004020 0000000000000004 D system_mode

```

Буква `D` означает `.data`: выбрано инициализированное определение из `core.o`, которое имеет приоритет над COMMON.

10. Команда из задания:

```bash
gcc -fno-common main.o hotfix.o legacy.o core.o -o app_better
```

Ошибок снова нет, вывод программы такой же. Флаг `-fno-common` действует при компиляции исходников и не преобразует COMMON-символы в уже готовых объектных файлах.

Чтобы действительно обнаружить конфликт, нужно пересобрать доступный исходник:

```bash
gcc -fno-common -c hotfix.c -o hotfix_no_common.o
gcc -fno-common main.o hotfix_no_common.o legacy.o core.o -o app_conflict
```

Теперь `system_mode` из hotfix имеет тип `B` (обычное определение в `.bss`). Два обычных определения вызывают ошибку. Дословный вывод:

```text
/usr/bin/ld: warning: alignment 1 of normal symbol `system_mode' in hotfix_no_common.o is smaller than 4 used by the common definition in legacy.o
/usr/bin/ld: warning: NOTE: alignment discrepancies can cause real problems.  Investigation is advised.
/usr/bin/ld: core.o:(.data+0x0): multiple definition of `system_mode'; hotfix_no_common.o:(.bss+0x0): first defined here
collect2: error: ld returned 1 exit status

```

Исправление без переименования переменной: оставить единственное определение в `core.o`, а в hotfix использовать `extern` с согласованным типом. В `hotfix_fixed.c` патч устанавливает числовой режим 42, как `apply_legacy_patch`:

```c
extern int system_mode;

void apply_hotfix(void) {
    system_mode = 42;
}

```

Просто заменить объявление на `extern char system_mode[4]` недостаточно: линковка пройдёт, но конфликт интерпретации данных останется.

Проверка исправления:

```bash
gcc -fno-common -c hotfix_fixed.c -o hotfix_fixed.o
gcc -fno-common main.o hotfix_fixed.o legacy.o core.o -o app_fixed
./app_fixed
```

```text
System Initialized v1.0, Mode: 1
System Initialized v1.0, Mode: 42

```

В `hotfix_fixed.o` символ `system_mode` имеет тип `U`, память для него здесь не выделяется. В готовом `legacy.o` COMMON остаётся, без исходника пересобрать его нельзя.
