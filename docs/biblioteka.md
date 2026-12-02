# Библиотека

Код без `WinMain` и `wmain` можно собрать в другой проект. Зависимостей, кроме стандартной библиотеки C++17 и WinAPI для чтения файла, нет. Разбор байтов файла WinAPI не требует.

Файлы, которые нужны вместе:

| Файл | Зачем |
| --- | --- |
| `src/inflate.hpp`, `src/inflate.cpp` | gzip, zlib, сырой NBT, CRC32 |
| `src/nbt.hpp`, `src/nbt.cpp` | дерево NBT |
| `src/schematic.hpp`, `src/schematic.cpp` | схема: оси, палитра, массивы |
| `src/blocks.hpp`, `src/blocks.cpp`, `src/block_tables.inc` | имена блоков |
| `src/i18n.hpp`, `src/i18n.cpp` | язык текстов ошибок: русский интерфейс Windows или английский |
| `src/convert.hpp`, `src/convert.cpp` | команды, заливка с перекрытием и дорезка прямоугольников |

`schematic.cpp` включает `windows.h`, потому что `readSchematicFile` открывает путь через `CreateFileW` (русские и длинные пути, Windows 7). Если файл уже в памяти, вызывайте `readSchematicBytes` и при желании вырежьте WinAPI из этого cpp.

Ошибки — `std::runtime_error` с коротким текстом. Неизвестный блок исключением не является.

Сборка в составе этого репозитория описана в [sborka.md](sborka.md). Чужой проект может просто добавить перечисленные cpp к своему `clang++ -std=c++17`. Для x86/x64 под Windows 7 смотрите ту же заметку про `msvcrt` и `src/win7_crt.cpp`: без подмены CRT exe потянет Universal CRT.

## Схема в команды

```cpp
#include "convert.hpp"
#include "schematic.hpp"

Schematic schematic = readSchematicFile(L"house.schematic");

ConvertOptions options;          // относительные, оптимизация, вода и лава, без воздуха
options.relative = false;
options.originX = 1214;
options.originY = 78;
options.originZ = -242;

ConvertResult result = convertSchematic(schematic, options);
// result.text — команды, разделитель '\n', в конце тоже '\n', если список не пуст
// result.commands, result.placed
// result.skippedAir / skippedWater / skippedLava / skippedVoid / skippedUnmapped
// result.unmappedIds — уникальные id без повторов, в порядке появления

std::string status = formatStatusRu(schematic, result, options);
```

`ConvertOptions`:

| Поле | По умолчанию |
| --- | --- |
| `relative` | `true` |
| `originX`, `originY`, `originZ` | 0. При `relative == true` это сдвиг (`1 -1 1` → `~1 ~-1 ~1`). При `relative == false` это абсолютный угол схемы |
| `optimize` | `true` |
| `includeAir` | `false` |
| `includeWater` | `true` |
| `dryWaterlogged` | `true`. Морской огурец 0–3 становится 4–7. При `includeWater == false` сухой перевод делается и если флаг снят |
| `includeLava` | `true` |
| `includeStructureVoid` | `false` |
| `leadingSlash` | `true` |

Палитра живёт в схеме, не в опциях. `readSchematic*` выставляет её по `Materials`. Принудительно:

```cpp
applyPaletteRequest(schematic, PaletteRequest::Pocket); // или Alpha, или Auto
```

`Auto` ничего не меняет.

`Schematic` после чтения:

- `width`, `height`, `length` — X, Y, Z;
- `blocks[i]` — id, `uint16_t`, уже с учётом `Add` / `AddBlocks`;
- `data[i]` — сырой байт data;
- `index(x, y, z)` = `x + z * width + y * width * length`;
- `materials` — строка из файла, может быть пустой;
- `materialsMissing`, `materialsUnknown` — почему выбрана Alpha;
- `palette` — `BlockPalette::Alpha` или `BlockPalette::Pocket`.

## Имена без генерации команд

```cpp
const char* pocket = pocketBlockName(137); // "command_block" или nullptr

const char* name = nullptr;
int bedrockData = 0;
if (mapAlphaBlock(44, 7, &name, &bedrockData)) {
    // name == "stone_slab", bedrockData == 6
}
```

Фильтры по сырому id, общие для обеих палитр: `isAirBlockId`, `isWaterBlockId`, `isLavaBlockId`, `isStructureVoidBlockId`.

## NBT отдельно

```cpp
#include "nbt.hpp"

NbtTag root = readNbt(bytes.data(), bytes.size()); // уже распакованные байты
const NbtTag* blocks = nbtFind(root, "Blocks");
int64_t width = nbtInt(root, "Width", true);
const std::vector<uint8_t>* data = nbtBytes(root, "Data", false);
const std::string* materials = nbtString(root, "Materials");
```

`NbtTag` — узел дерева.

| Поле | Когда заполнено |
| --- | --- |
| `type` | всегда |
| `name` | у детей compound; у элементов list пустое |
| `number` | byte, short, int, long. Байт знаковый, как в Java |
| `real` | float, double |
| `text` | string |
| `bytes` | byte array |
| `ints`, `longs` | int array, long array |
| `children` | compound и list |
| `listType` | тип элементов list |

`nbtInt` принимает byte/short/int/long. `required == true` бросает «Нет тега NBT: …».

Распаковать оболочку, не разбирая теги:

```cpp
#include "inflate.hpp"

std::vector<uint8_t> nbt = decompressContainer(file.data(), file.size());
uint32_t crc = crc32IEEE(nbt.data(), nbt.size());
```

## Что не вынесено в API

Запись NBT и запись gzip наружу не отдаются. Сжатие stored-блоками для проверки живёт только в `src/self_test.cpp`. Окно и разбор argv тоже не библиотека: `src/gui.cpp`, `src/cli.cpp`.

Порядок команд и правило склейки, если их нужно повторить в другом языке, описаны в [komandy.md](komandy.md) без привязки к C++.
