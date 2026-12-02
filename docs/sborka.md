# Сборка

Нужен [llvm-mingw](https://github.com/mstorsjo/llvm-mingw). На этой машине он стоит в `C:\llvm-mingw`. Если путь другой, первая сборка спросит его не интерактивно: запишите путь одной строкой в `scripts\llvm-path.txt`. Скрипт создаёт этот файл сам, если нашёл `C:\llvm-mingw`.

Из каталога проекта:

| Скрипт | Что делает |
| --- | --- |
| `scripts\build_llvm_x64.bat` | GUI и CLI для x64 |
| `scripts\build_llvm_x86.bat` | GUI и CLI для x86 |
| `scripts\build_llvm_ARM64.bat` | GUI и CLI для ARM64 |
| `scripts\build_llvm_ARM32.bat` | GUI и CLI для ARM32 |
| `scripts\Build_All.bat` | все четыре, останавливается на первой ошибке |
| `scripts\Clean-BuildOutput.bat` | удаляет `build\` (объектники, ресурсы, подменённый CRT). Каталог `dist\` не трогает |

Каждый скрипт архитектуры можно запускать двойным щелчком: в конце будет пауза. `Build_All.bat` передаёт `nopause`, чтобы пауза была только одна, в конце.

Компилятор: `clang++` из llvm-mingw, C++17, `-O2`, статическая libc++, `-municode`, `-D_WIN32_WINNT=0x0601`. Ресурсы собирает `llvm-rc` (если его нет — `windres`). В exe вшиты манифест общих элементов управления 6.0 и версия файла и продукта 1.0.0.3.

Исходники перечислены в `scripts\build_common.bat`. Отдельного CMake нет.

## Куда кладётся результат

```
dist\x64\SchematicToCommands_x64.exe
dist\x64\SchematicToCommands_cli_x64.exe
dist\x86\...
dist\ARM64\...
dist\ARM32\...
```

Промежуточные файлы:

```
build\obj\<arch>\app.res
build\crt\<arch>\libmsvcrt.a    только x86 и x64
```

## Windows 7

x86 и x64 не должны требовать Universal CRT. Обычный `libmsvcrt.a` этого llvm-mingw на самом деле тянет `api-ms-win-crt-*.dll`, которых на чистой Windows 7 нет. Скрипт подставляет в начало пути библиотек копию `libmsvcrt-os.a` под именем `libmsvcrt.a`, поэтому `-lmsvcrt` резолвится в настоящий `msvcrt.dll`.

Дополнительно:

- подсистема PE `6.01` (`console` у CLI, `windows` у GUI);
- `_WIN32_WINNT=0x0601`, из кода не вызываются функции новее Windows 7;
- `src\win7_crt.cpp` (только при `-DSTC_WIN7_CRT`) даёт `__stdio_common_vswprintf`, на который ссылается libc++, через `_vsnwprintf` из `msvcrt.dll`.

Проверка после сборки:

```bat
C:\llvm-mingw\bin\llvm-objdump.exe -p dist\x64\SchematicToCommands_cli_x64.exe
```

В импорте должны быть `msvcrt.dll` и `KERNEL32.dll`, без `api-ms-win-crt-*`. `MajorSubsystemVersion` / `MinorSubsystemVersion` — 6 и 1.

ARM32 и ARM64 собираются обычным UCRT этого тулчейна. Windows 7 на этих архитектурах нет, подсистема всё равно помечается 6.01, чтобы файл не требовал более новую версию ОС, чем та, где он реально запускается.

x86-код компилируется целью `i686` этого clang (по умолчанию у тулчейна это Pentium 4 / SSE2). Для MCBE на Windows 7 этого достаточно.

## Что чистит кэш

`scripts\Clean-BuildOutput.bat` удаляет только `build\`. Готовые exe в `dist\` остаются. Чтобы пересобрать с нуля, после очистки просто снова запустите скрипт сборки.
