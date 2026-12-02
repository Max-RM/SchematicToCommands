# SchematicToCommands

Английское описание — в [README.md](README.md). Этот файл его не заменяет.

Экспериментальный конвертер классических файлов `.schematic` (MCEdit / WorldEdit, NBT) в команды Bedrock Edition: `/setblock` и `/fill`.

Программа не ставит NBT блока. В Bedrock у `/setblock` и `/fill` есть только имя и числовое data-значение, поэтому командные блоки, сундуки и другая механика получают сам блок, но не текст команды и не содержимое.

Сборка даёт два файла на каждую архитектуру:

- `SchematicToCommands_x64.exe` — окно WinAPI (так же `_x86`, `_ARM64`, `_ARM32`)
- `SchematicToCommands_cli_x64.exe` — консоль, с тем же суффиксом архитектуры

Архитектуры: x64, x86, ARM64, ARM32. Сборки x86 и x64 линкуются с `msvcrt.dll` и помечаются как Windows 7 (subsystem 6.01).

## Быстрый старт

Собрать всё:

```bat
scripts\Build_All.bat
```

Готовые файлы лежат в `dist\x64`, `dist\x86`, `dist\ARM64`, `dist\ARM32`.

Консоль, относительные координаты, оптимизация включена:

```bat
dist\x64\SchematicToCommands_cli_x64.exe "C:\path\house.schematic"
```

Абсолютный угол схемы:

```bat
dist\x64\SchematicToCommands_cli_x64.exe --absolute 1214 78 -242 house.schematic
```

Сдвиг от исполнителя, клетка `(0,0,0)` схемы станет `~1 ~-1 ~1`:

```bat
dist\x64\SchematicToCommands_cli_x64.exe --relative 1 -1 1 house.schematic
```

Оптимизация включена, пока не передан `--no-optimize`. В окне это флажок «Optimization algorithm (deletes blocks inside)» / «Алгоритм оптимизации (удалит блоки внутри)»: габарит заливается целиком, внутренний воздух вырезается следом, и это стирает блоки, которые уже стояли в мире внутри. «Leading slash» / «Слэш перед командой» только решает, писать ли `/` в начале строки.

Проверка самого конвертера, без файла:

```bat
dist\x64\SchematicToCommands_cli_x64.exe --self-test
```

Ожидаемый вывод `self-test ok`.

## Документация

- [Сборка, Windows 7, очистка кэша](docs/sborka.md)
- [Окно и командная строка](docs/rukovodstvo.md)
- [Формат .schematic и разбор NBT](docs/format.md)
- [Команды, координаты, оптимизация](docs/komandy.md)
- [Палитры блоков Alpha и Pocket](docs/bloki.md)
- [Библиотека на C++ для других проектов](docs/biblioteka.md)
