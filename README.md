# SchematicToCommands

Experimental converter from classic `.schematic` files (MCEdit / WorldEdit NBT) to Bedrock Edition `/setblock` and `/fill` commands.

The program does not write block NBT. Bedrock `/setblock` and `/fill` only take a name and a numeric data value, so command blocks, chests, and similar blocks are placed as blocks, without command text or contents.

Russian overview: [README.ru.md](README.ru.md). The longer notes in `docs/` are in Russian.

Each architecture produces two programs:

- `SchematicToCommands_x64.exe` — WinAPI window (also `_x86`, `_ARM64`, `_ARM32`)
- `SchematicToCommands_cli_x64.exe` — console, with the same architecture suffix

Architectures: x64, x86, ARM64, ARM32. The x86 and x64 builds link `msvcrt.dll` and are marked for Windows 7 (subsystem 6.01).

## Quick start

Build everything:

```bat
scripts\Build_All.bat
```

Binaries land in `dist\x64`, `dist\x86`, `dist\ARM64`, and `dist\ARM32`.

Console, relative coordinates, optimization on:

```bat
dist\x64\SchematicToCommands_cli_x64.exe "C:\path\house.schematic"
```

Absolute schematic origin:

```bat
dist\x64\SchematicToCommands_cli_x64.exe --absolute 1214 78 -242 house.schematic
```

Shift from the executor, so schematic cell `(0,0,0)` becomes `~1 ~-1 ~1`:

```bat
dist\x64\SchematicToCommands_cli_x64.exe --relative 1 -1 1 house.schematic
```

Optimization stays on until `--no-optimize`. In the window that checkbox is "Optimization algorithm (deletes blocks inside)" / «Алгоритм оптимизации (удалит блоки внутри)»: the bounding box is filled solid, interior air is carved back, and that erases blocks that already stood in the world. "Leading slash" / «Слэш перед командой» only decides whether each line starts with `/`.

Placement order, with or without optimization: ordinary blocks, then blocks that break without support (redstone dust, torches, rails, carpets, and the same kind), then redstone torches and redstone blocks, then pistons, then falling blocks, then water and lava. Waterlogged sea pickles are placed dry by default: data 0, 1, 2, 3 become 4, 5, 6, 7, and 8 or above becomes 4. The checkbox is "Place waterlogged blocks dry" / «Заболоченные блоки ставить сухими», and the CLI flags are `--dry-waterlogged` and `--no-dry-waterlogged`. With Water off, those pickles are still dried. A bubble column (id 415, low byte `0x9F`) is written as `water`, and the Water checkbox skips it together with water. Observer data 0 and 1 are swapped, so up and down match the build; facing 2–5 stays.

Check the converter without a schematic:

```bat
dist\x64\SchematicToCommands_cli_x64.exe --self-test
```

Expected output is `self-test ok`.

## Documentation

- [Build, Windows 7, cleaning the cache](docs/sborka.md)
- [Window and command line](docs/rukovodstvo.md)
- [`.schematic` format and NBT](docs/format.md)
- [Commands, coordinates, optimization](docs/komandy.md)
- [Alpha and Pocket block palettes](docs/bloki.md)
- [C++ library for other projects](docs/biblioteka.md)
