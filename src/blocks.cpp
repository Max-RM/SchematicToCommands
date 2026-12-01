#include "blocks.hpp"

#include "block_tables.inc"

const char* pocketBlockName(int blockId) {
    if (blockId < 0 || blockId > 255) return nullptr;
    return kPocketNames[blockId];
}

bool mapAlphaBlock(int blockId, int data, const char** name, int* outData) {
    if (!name || !outData || blockId < 0 || blockId > 255) return false;
    if (data >= 0 && data <= 15) {
        const AlphaSlot& slot = kAlphaExact[blockId * 16 + data];
        if (slot.name != 0xFFFF && slot.name < kNameCount) {
            *name = kNames[slot.name];
            *outData = slot.data;
            return *name != nullptr;
        }
    }
    if (kAlphaFallback[blockId] != 0xFFFF && kAlphaFallback[blockId] < kNameCount) {
        *name = kNames[kAlphaFallback[blockId]];
        *outData = data < 0 ? 0 : data;
        return *name != nullptr;
    }
    if (data > 15) {
        const AlphaSlot& slot = kAlphaExact[blockId * 16 + (data & 15)];
        if (slot.name != 0xFFFF && slot.name < kNameCount) {
            *name = kNames[slot.name];
            *outData = slot.data;
            return *name != nullptr;
        }
    }
    return false;
}

bool isAirBlockId(int blockId) { return blockId == 0; }

bool isWaterBlockId(int blockId) { return blockId == 8 || blockId == 9; }

bool isLavaBlockId(int blockId) { return blockId == 10 || blockId == 11; }

bool isStructureVoidBlockId(int blockId) { return blockId == 217; }
