#include "self_test.hpp"

#include "blocks.hpp"
#include "convert.hpp"
#include "inflate.hpp"
#include "schematic.hpp"

#include <cstring>
#include <stdexcept>
#include <string>

namespace {

void check(bool ok, const char* message) {
    if (!ok) throw std::runtime_error(message);
}

struct Buf {
    std::vector<uint8_t> b;
    void u8(uint8_t v) { b.push_back(v); }
    void u16(uint16_t v) {
        b.push_back(static_cast<uint8_t>(v >> 8));
        b.push_back(static_cast<uint8_t>(v));
    }
    void i16(int v) { u16(static_cast<uint16_t>(v)); }
    void i32(int v) {
        uint32_t u = static_cast<uint32_t>(v);
        b.push_back(static_cast<uint8_t>(u >> 24));
        b.push_back(static_cast<uint8_t>(u >> 16));
        b.push_back(static_cast<uint8_t>(u >> 8));
        b.push_back(static_cast<uint8_t>(u));
    }
    void str(const char* s) {
        u16(static_cast<uint16_t>(std::strlen(s)));
        b.insert(b.end(), s, s + std::strlen(s));
    }
    void tagShort(const char* name, int v) {
        u8(2);
        str(name);
        i16(v);
    }
    void tagString(const char* name, const char* value) {
        u8(8);
        str(name);
        str(value);
    }
    void tagBytes(const char* name, const uint8_t* data, int n) {
        u8(7);
        str(name);
        i32(n);
        b.insert(b.end(), data, data + n);
    }
};

std::vector<uint8_t> makeSchematic(int w, int h, int l, const char* materials, const uint8_t* blocks,
                                  const uint8_t* data, const uint8_t* add, int addCount) {
    Buf buf;
    buf.u8(10);
    buf.str("Schematic");
    buf.tagShort("Width", w);
    buf.tagShort("Height", h);
    buf.tagShort("Length", l);
    buf.tagString("Materials", materials);
    int n = w * h * l;
    buf.tagBytes("Blocks", blocks, n);
    buf.tagBytes("Data", data, n);
    if (add) buf.tagBytes("AddBlocks", add, addCount);
    buf.u8(0);
    return buf.b;
}

std::vector<uint8_t> gzipStored(const std::vector<uint8_t>& raw) {
    std::vector<uint8_t> out;
    out.push_back(0x1F);
    out.push_back(0x8B);
    out.push_back(8);
    out.push_back(0);
    for (int i = 0; i < 4; i++) out.push_back(0);
    out.push_back(0);
    out.push_back(255);
    size_t off = 0;
    do {
        size_t n = raw.size() - off;
        if (n > 65535) n = 65535;
        bool last = off + n >= raw.size();
        out.push_back(last ? 1 : 0);
        uint16_t len = static_cast<uint16_t>(n);
        uint16_t nlen = static_cast<uint16_t>(~len);
        out.push_back(static_cast<uint8_t>(len));
        out.push_back(static_cast<uint8_t>(len >> 8));
        out.push_back(static_cast<uint8_t>(nlen));
        out.push_back(static_cast<uint8_t>(nlen >> 8));
        out.insert(out.end(), raw.begin() + static_cast<std::ptrdiff_t>(off),
                   raw.begin() + static_cast<std::ptrdiff_t>(off + n));
        off += n;
        if (raw.empty()) break;
    } while (off < raw.size());
    uint32_t crc = crc32IEEE(raw.data(), raw.size());
    uint32_t size = static_cast<uint32_t>(raw.size());
    for (int i = 0; i < 4; i++) out.push_back(static_cast<uint8_t>(crc >> (8 * i)));
    for (int i = 0; i < 4; i++) out.push_back(static_cast<uint8_t>(size >> (8 * i)));
    return out;
}

void expectText(const char* title, const Schematic& sch, const ConvertOptions& opt, const char* expected) {
    ConvertResult result = convertSchematic(sch, opt);
    if (result.text != expected) {
        throw std::runtime_error(std::string(title) + "\n--- got ---\n" + result.text + "--- expected ---\n" + expected);
    }
}

void testTables() {
    check(std::string(pocketBlockName(137)) == "command_block", "pocket 137");
    check(std::string(pocketBlockName(95)) == "invisibleBedrock", "pocket 95");
    check(std::string(pocketBlockName(217)) == "structure_void", "pocket 217");
    check(std::string(pocketBlockName(188)) == "repeating_command_block", "pocket 188");
    check(pocketBlockName(210) == nullptr, "pocket 210 unmapped");
    const char* name = nullptr;
    int data = -1;
    check(mapAlphaBlock(137, 0, &name, &data) && std::string(name) == "command_block" && data == 0, "alpha 137:0");
    check(mapAlphaBlock(137, 5, &name, &data) && std::string(name) == "command_block" && data == 5, "alpha 137:5");
    check(mapAlphaBlock(126, 0, &name, &data) && std::string(name) == "wooden_slab" && data == 0, "alpha 126:0");
    check(mapAlphaBlock(44, 7, &name, &data) && std::string(name) == "stone_slab" && data == 6, "alpha 44:7");
    check(mapAlphaBlock(95, 0, &name, &data) && std::string(name) == "stained_glass" && data == 0, "alpha 95:0");
    check(mapAlphaBlock(35, 14, &name, &data) && std::string(name) == "wool" && data == 14, "alpha wool 14");
}

void testSchematicCommands() {
    uint8_t blocks[8] = {};
    uint8_t data[8] = {};
    for (int i = 0; i < 4; i++) blocks[i] = 137;
    auto raw = makeSchematic(4, 1, 1, "Pocket", blocks, data, nullptr, 0);
    auto gz = gzipStored(raw);
    std::vector<uint8_t> back = decompressContainer(gz.data(), gz.size());
    check(back == raw, "gzip stored roundtrip");

    Schematic sch = readSchematicBytes(gz.data(), gz.size());
    check(sch.width == 4 && sch.height == 1 && sch.length == 1, "dimensions");
    check(sch.palette == BlockPalette::Pocket, "pocket palette");

    ConvertOptions opt;
    expectText("fill relative", sch, opt, "/fill ~ ~ ~ ~3 ~ ~ command_block\n");

    opt.originX = 1;
    opt.originY = -1;
    opt.originZ = 1;
    expectText("relative shift", sch, opt, "/fill ~1 ~-1 ~1 ~4 ~-1 ~1 command_block\n");

    opt.relative = false;
    opt.originX = 1214;
    opt.originY = 78;
    opt.originZ = -242;
    expectText("fill absolute", sch, opt, "/fill 1214 78 -242 1217 78 -242 command_block\n");

    opt = ConvertOptions{};
    opt.optimize = false;
    expectText("setblock", sch, opt,
               "/setblock ~ ~ ~ command_block\n"
               "/setblock ~1 ~ ~ command_block\n"
               "/setblock ~2 ~ ~ command_block\n"
               "/setblock ~3 ~ ~ command_block\n");

    opt.leadingSlash = false;
    opt.optimize = true;
    expectText("no slash", sch, opt, "fill ~ ~ ~ ~3 ~ ~ command_block\n");

    data[1] = 1;
    auto mixed = makeSchematic(2, 1, 1, "Pocket", blocks, data, nullptr, 0);
    sch = readSchematicBytes(mixed.data(), mixed.size());
    opt = ConvertOptions{};
    expectText("different data", sch, opt,
               "/setblock ~ ~ ~ command_block\n"
               "/setblock ~1 ~ ~ command_block 1\n");

    uint8_t stone[4] = {1, 1, 1, 1};
    uint8_t zeros[4] = {};
    auto cube = makeSchematic(2, 2, 1, "Pocket", stone, zeros, nullptr, 0);
    sch = readSchematicBytes(cube.data(), cube.size());
    expectText("rectangle", sch, opt, "/fill ~ ~ ~ ~1 ~1 ~ stone\n");

    uint8_t hole[3] = {1, 0, 1};
    uint8_t z3[3] = {};
    auto gapped = makeSchematic(3, 1, 1, "Pocket", hole, z3, nullptr, 0);
    sch = readSchematicBytes(gapped.data(), gapped.size());
    expectText("gap", sch, opt,
               "/fill ~ ~ ~ ~2 ~ ~ stone\n"
               "/setblock ~1 ~ ~ air\n");

    uint8_t alongZ[3] = {1, 2, 3};
    auto zline = makeSchematic(1, 1, 3, "Pocket", alongZ, z3, nullptr, 0);
    sch = readSchematicBytes(zline.data(), zline.size());
    expectText("z axis", sch, opt,
               "/setblock ~ ~ ~ stone\n"
               "/setblock ~ ~ ~1 grass\n"
               "/setblock ~ ~ ~2 dirt\n");

    uint8_t alongY[3] = {1, 3, 4};
    auto yline = makeSchematic(1, 3, 1, "Pocket", alongY, z3, nullptr, 0);
    sch = readSchematicBytes(yline.data(), yline.size());
    expectText("y axis", sch, opt,
               "/setblock ~ ~ ~ stone\n"
               "/setblock ~ ~1 ~ dirt\n"
               "/setblock ~ ~2 ~ cobblestone\n");

    uint8_t fluids[4] = {0, 9, 11, 217};
    auto fluid = makeSchematic(4, 1, 1, "Pocket", fluids, zeros, nullptr, 0);
    sch = readSchematicBytes(fluid.data(), fluid.size());
    opt = ConvertOptions{};
    expectText("filters default", sch, opt,
               "/setblock ~1 ~ ~ water\n"
               "/setblock ~2 ~ ~ lava\n");
    opt.includeAir = true;
    opt.includeWater = false;
    opt.includeLava = false;
    opt.includeStructureVoid = true;
    expectText("filters flipped", sch, opt,
               "/setblock ~ ~ ~ air\n"
               "/setblock ~3 ~ ~ structure_void\n");

    uint8_t glass = 95;
    uint8_t d0 = 0;
    auto alpha = makeSchematic(1, 1, 1, "Alpha", &glass, &d0, nullptr, 0);
    sch = readSchematicBytes(alpha.data(), alpha.size());
    check(sch.palette == BlockPalette::Alpha, "alpha palette");
    opt = ConvertOptions{};
    expectText("alpha glass", sch, opt, "/setblock ~ ~ ~ stained_glass\n");
    auto pocket = makeSchematic(1, 1, 1, "Pocket", &glass, &d0, nullptr, 0);
    sch = readSchematicBytes(pocket.data(), pocket.size());
    expectText("pocket invisible", sch, opt, "/setblock ~ ~ ~ invisibleBedrock\n");

    uint8_t pairBlocks[2] = {1, 1};
    uint8_t pairData[2] = {0, 0};
    uint8_t pairAdd = 0x10;  // even index reads the high nibble
    auto nibbled = makeSchematic(2, 1, 1, "Pocket", pairBlocks, pairData, &pairAdd, 1);
    sch = readSchematicBytes(nibbled.data(), nibbled.size());
    check(sch.blocks[0] == 257 && sch.blocks[1] == 1, "nibble AddBlocks order");
    opt = ConvertOptions{};
    expectText("nibble keeps low id", sch, opt,
               "/setblock ~ ~ ~ prismarine_stairs\n"
               "/setblock ~1 ~ ~ stone\n");

    uint8_t emptyAddBlock = 137;
    uint8_t emptyAddByte = 0;
    auto emptyAdd = makeSchematic(1, 1, 1, "Pocket", &emptyAddBlock, &d0, &emptyAddByte, 0);
    sch = readSchematicBytes(emptyAdd.data(), emptyAdd.size());
    check(sch.blocks[0] == 137, "empty AddBlocks keeps the low id");
    expectText("empty AddBlocks", sch, opt, "/setblock ~ ~ ~ command_block\n");

    uint8_t dioBlocks[2] = {169, 1};
    uint8_t dioData[2] = {2, 0};
    uint8_t dioAdd = 0x10;
    auto dio = makeSchematic(2, 1, 1, "Pocket", dioBlocks, dioData, &dioAdd, 1);
    sch = readSchematicBytes(dio.data(), dio.size());
    check(sch.blocks[0] == 425, "diorite stairs id");
    expectText("diorite stairs", sch, opt,
               "/setblock ~ ~ ~ diorite_stairs 2\n"
               "/setblock ~1 ~ ~ stone\n");

    uint8_t late[3] = {9, 12, 1};
    uint8_t lateData[3] = {};
    auto lateFile = makeSchematic(3, 1, 1, "Pocket", late, lateData, nullptr, 0);
    sch = readSchematicBytes(lateFile.data(), lateFile.size());
    expectText("fluids last", sch, opt,
               "/setblock ~2 ~ ~ stone\n"
               "/setblock ~1 ~ ~ sand\n"
               "/setblock ~ ~ ~ water\n");

    uint8_t orderBlocks[8] = {1, 55, 50, 152, 76, 33, 12, 9};
    uint8_t orderData[8] = {};
    auto orderFile = makeSchematic(8, 1, 1, "Pocket", orderBlocks, orderData, nullptr, 0);
    sch = readSchematicBytes(orderFile.data(), orderFile.size());
    expectText("piston and redstone after the shell", sch, opt,
               "/setblock ~ ~ ~ stone\n"
               "/setblock ~1 ~ ~ redstone_wire\n"
               "/setblock ~2 ~ ~ torch\n"
               "/setblock ~3 ~ ~ redstone_block\n"
               "/setblock ~4 ~ ~ redstone_torch\n"
               "/setblock ~5 ~ ~ piston\n"
               "/setblock ~6 ~ ~ sand\n"
               "/setblock ~7 ~ ~ water\n");

    uint8_t obsBlocks[4] = {251, 251, 251, 251};
    uint8_t obsData[4] = {0, 1, 2, 5};
    auto obsFile = makeSchematic(4, 1, 1, "Pocket", obsBlocks, obsData, nullptr, 0);
    sch = readSchematicBytes(obsFile.data(), obsFile.size());
    expectText("observer up and down swapped", sch, opt,
               "/setblock ~ ~ ~ observer 1\n"
               "/setblock ~1 ~ ~ observer\n"
               "/setblock ~2 ~ ~ observer 2\n"
               "/setblock ~3 ~ ~ observer 5\n");

    // 411 sea pickle and 415 bubble column: low byte plus high nibble 1.
    // even index = high nibble, odd index = low nibble.
    uint8_t pickleBlocks[6] = {155, 155, 155, 155, 159, 1};
    uint8_t pickleData[6] = {0, 1, 4, 8, 0, 0};
    uint8_t pickleAdd[3] = {0x11, 0x11, 0x10};
    auto pickleFile = makeSchematic(6, 1, 1, "Pocket", pickleBlocks, pickleData, pickleAdd, 3);
    sch = readSchematicBytes(pickleFile.data(), pickleFile.size());
    check(sch.blocks[0] == 411 && sch.blocks[4] == 415, "sea pickle and bubble ids");
    opt.optimize = false;
    expectText("sea pickle dry and bubble as water", sch, opt,
               "/setblock ~ ~ ~ sea_pickle 4\n"
               "/setblock ~1 ~ ~ sea_pickle 5\n"
               "/setblock ~2 ~ ~ sea_pickle 4\n"
               "/setblock ~3 ~ ~ sea_pickle 4\n"
               "/setblock ~5 ~ ~ stone\n"
               "/setblock ~4 ~ ~ water\n");
    opt.dryWaterlogged = false;
    expectText("waterlogged pickles kept", sch, opt,
               "/setblock ~2 ~ ~ sea_pickle 4\n"
               "/setblock ~5 ~ ~ stone\n"
               "/setblock ~ ~ ~ sea_pickle 0\n"
               "/setblock ~1 ~ ~ sea_pickle 1\n"
               "/setblock ~3 ~ ~ sea_pickle 0\n"
               "/setblock ~4 ~ ~ water\n");
    opt.includeWater = false;
    expectText("water off dries pickles and drops the column", sch, opt,
               "/setblock ~ ~ ~ sea_pickle 4\n"
               "/setblock ~1 ~ ~ sea_pickle 5\n"
               "/setblock ~2 ~ ~ sea_pickle 4\n"
               "/setblock ~3 ~ ~ sea_pickle 4\n"
               "/setblock ~5 ~ ~ stone\n");
    opt = ConvertOptions{};

    uint8_t low = 137;
    uint8_t hi = 15;
    auto added = makeSchematic(1, 1, 1, "Pocket", &low, &d0, &hi, 1);
    sch = readSchematicBytes(added.data(), added.size());
    ConvertResult unmapped = convertSchematic(sch, ConvertOptions{});
    check(unmapped.commands == 0 && unmapped.skippedUnmapped == 1, "high id unmapped");

    uint8_t plate[49];
    uint8_t plateData[49] = {};
    for (int z = 0; z < 7; z++) {
        for (int x = 0; x < 7; x++) {
            int id = 57;
            if (x >= 1 && x <= 5 && z >= 1 && z <= 5) id = 133;
            if (x >= 2 && x <= 4 && z >= 2 && z <= 4) id = 41;
            if (x == 3 && z == 3) id = 42;
            plate[x + z * 7] = static_cast<uint8_t>(id);
        }
    }
    auto plateFile = makeSchematic(7, 1, 7, "Pocket", plate, plateData, nullptr, 0);
    sch = readSchematicBytes(plateFile.data(), plateFile.size());
    opt = ConvertOptions{};
    expectText("nested plate", sch, opt,
               "/fill ~ ~ ~ ~6 ~ ~6 diamond_block\n"
               "/fill ~1 ~ ~1 ~5 ~ ~5 emerald_block\n"
               "/fill ~2 ~ ~2 ~4 ~ ~4 gold_block\n"
               "/setblock ~3 ~ ~3 iron_block\n");

    uint8_t ring[25];
    uint8_t ringData[25] = {};
    for (int z = 0; z < 5; z++) {
        for (int x = 0; x < 5; x++) {
            bool border = x == 0 || x == 4 || z == 0 || z == 4;
            ring[x + z * 5] = border ? 1 : 0;
        }
    }
    auto ringFile = makeSchematic(5, 1, 5, "Pocket", ring, ringData, nullptr, 0);
    sch = readSchematicBytes(ringFile.data(), ringFile.size());
    opt = ConvertOptions{};
    ConvertResult ringResult = convertSchematic(sch, opt);
    check(ringResult.placed == 16, "ring places the border only");
    expectText("ring carves air", sch, opt,
               "/fill ~ ~ ~ ~4 ~ ~4 stone\n"
               "/fill ~1 ~ ~1 ~3 ~ ~3 air\n");
    opt.includeAir = true;
    expectText("ring with air", sch, opt,
               "/fill ~ ~ ~ ~4 ~ ~4 stone\n"
               "/fill ~1 ~ ~1 ~3 ~ ~3 air\n");

    bool threw = false;
    gz[gz.size() - 8] ^= 0xFF;
    try {
        decompressContainer(gz.data(), gz.size());
    } catch (const std::runtime_error&) {
        threw = true;
    }
    check(threw, "bad crc rejected");
}

}  // namespace

int runSelfTests() {
    testTables();
    testSchematicCommands();
    return 0;
}
