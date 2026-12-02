# Палитры блоков

В классической схеме id — это число 0…255 (или до 4095, если есть `Add` / `AddBlocks`). Какое имя писать в команду, зависит от `Materials`.

Таблица зашита в `src/block_tables.inc`. Её собирает `tools/gen_block_tables.ps1` из двух файлов MCCToolChestPE:

- `BlockID.json` — legacy id Bedrock, имя команды при data 0. У части блоков имя верблюжье: `seaLantern`, `concretePowder`, `pistonArmCollision`, `invisibleBedrock`, `tripWire`. Так они и пишутся в команду, регистр сохраняется. Префикс `minecraft:` снимается.
- `blocks.json` — пары Java ↔ Bedrock с data. Имя-заглушка из одних цифр (`"210"`) заменяется настоящим именем, если оно там есть. Если нет, id остаётся неизвестным и пропускается.

Повторить генерацию:

```bat
powershell -ExecutionPolicy Bypass -File tools\gen_block_tables.ps1 ^
  -BlockIdJson C:\path\BlockID.json ^
  -BlocksJson C:\path\blocks.json
```

Без аргументов скрипт ищет файлы в `Documents\GitHub\MCCToolChestPE\Modified\support`.

## Pocket

`Materials` равен `Pocket`, `PE` или `Bedrock`, либо в окне выбрано «Pocket (Bedrock)».

Имя = `pocketBlockName(id)`, data из файла не переводится, кроме двух блоков ниже. Id 0…255 берутся из старой таблицы команд (`wool`, `log`, `stone_slab`). Id 256…4095, которые даёт `AddBlocks`, берутся из числового списка Bedrock 1.16: `425` это `diorite_stairs`, `429` это `polished_andesite_stairs`, `438` это `smooth_stone`. Пять заглушек без имени внутри 0…255: 210, 211, 212, 230, 242.

`sea_pickle` — id 411. Data 0–3 с водой, 4–7 без воды, 8 и выше как 0. В команду 0 и 8–255 пишутся как 4, чтобы `/setblock` не подставил воду сам. При выключенной воде 1, 2 и 3 становятся 5, 6 и 7.

`bubble_column` — id 415, младший байт `0x9F`. В команду пишется `water`. Флажок «Вода» выключает и его.

Опорные id, на которых расходится с Java:

| Id | Pocket, команда | Java на том же числе |
| --- | --- | --- |
| 95 | `invisibleBedrock` | stained glass |
| 125 | `dropper` | двойная деревянная плита |
| 126 | `activator_rail` | деревянная плита |
| 137 | `command_block` | `command_block` |
| 157 | `double_wooden_slab` | activator rail |
| 158 | `wooden_slab` | dropper |
| 188 | `repeating_command_block` | еловый забор |
| 189 | `chain_command_block` | берёзовый забор |
| 217 | `structure_void` | `structure_void` |
| 251 | `observer` | concrete |
| 36 | `element_0` | движущийся поршень |

Id 36 в этой таблице — химический элемент Education Edition, а не технический поршень. В обычной постройке его почти нет. Если схема старее этой таблицы и 36 там означает выдвигающийся поршень, команда `element_0` будет неверной: такие клетки лучше смотреть глазами.

## Alpha

`Materials` равен `Alpha`, `Classic`, `Java`, `PC`, тега нет, либо выбрано «Alpha (Java)».

`mapAlphaBlock(id, data, &name, &outData)`:

1. Если data от 0 до 15 и в таблице есть точная пара Java → Bedrock, берутся имя и data Bedrock. Поэтому `44:7` (кварцевая плита в Java) становится `stone_slab` с data `6`: в Bedrock data 6 и 7 у каменной плиты переставлены.
2. Если точной пары нет, но этот java-id в Bedrock лежит под тем же номером, имя берётся оттуда, а data остаётся как в файле. Так `command_block` 137 с data 5 (направление) не теряется, даже если в таблице нет всех 16 значений.
3. Иначе id неизвестен и пропускается. Список таких id печатается в сводке, в команды они не попадают.

`Classic` в старых схемах — это ранняя игра с коротким набором блоков. Здесь она идёт по таблице Alpha: номера 1…20 у них совпадают с Java, лишних поздних id в таком файле обычно нет.

## Фильтры смотрят на сырой id

До перевода в имя отбрасываются:

| Что | Id | Имя, если флаг включён |
| --- | --- | --- |
| Воздух | 0 | `air` |
| Вода | 8 и 9 | `flowing_water`, `water` |
| Лава | 10 и 11 | `flowing_lava`, `lava` |
| Структурная пустота | 217 | `structure_void` |

Номера одинаковые в обеих палитрах. В схеме старше 1.10 / 1.13 id 217 может просто не встретиться. Флаг всё равно есть: если байт 217 в массиве лежит, по умолчанию он не ставится.

Неизвестный id — не структурная пустота. Он всегда пропускается, флага «ставить неизвестное» нет: Bedrock не примет выдуманное имя.
