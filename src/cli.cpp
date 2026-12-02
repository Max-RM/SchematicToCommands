#include "convert.hpp"
#include "i18n.hpp"
#include "schematic.hpp"
#include "self_test.hpp"

#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

#include <algorithm>
#include <stdexcept>
#include <string>

namespace {

std::wstring utf8ToWide(const std::string& text) {
    if (text.empty()) return std::wstring();
    int n = MultiByteToWideChar(CP_UTF8, 0, text.data(), static_cast<int>(text.size()), nullptr, 0);
    if (n <= 0) return std::wstring();
    std::wstring out(static_cast<size_t>(n), L'\0');
    MultiByteToWideChar(CP_UTF8, 0, text.data(), static_cast<int>(text.size()), &out[0], n);
    return out;
}

void writeHandle(HANDLE handle, const std::string& utf8) {
    if (utf8.empty()) return;
    DWORD mode = 0;
    if (GetConsoleMode(handle, &mode)) {
        std::wstring wide = utf8ToWide(utf8);
        size_t off = 0;
        while (off < wide.size()) {
            DWORD chunk = static_cast<DWORD>(std::min<size_t>(wide.size() - off, 8000));
            DWORD wrote = 0;
            WriteConsoleW(handle, wide.data() + off, chunk, &wrote, nullptr);
            off += chunk;
        }
        return;
    }
    size_t off = 0;
    while (off < utf8.size()) {
        DWORD chunk = static_cast<DWORD>(std::min<size_t>(utf8.size() - off, 1u << 20));
        DWORD wrote = 0;
        if (!WriteFile(handle, utf8.data() + off, chunk, &wrote, nullptr)) break;
        if (wrote == 0) break;
        off += wrote;
    }
}

void writeOut(const std::string& text) { writeHandle(GetStdHandle(STD_OUTPUT_HANDLE), text); }
void writeErr(const std::string& text) { writeHandle(GetStdHandle(STD_ERROR_HANDLE), text); }

std::string windowsNewlines(const std::string& text) {
    std::string out;
    out.reserve(text.size() + 16);
    for (size_t i = 0; i < text.size(); i++) {
        if (text[i] == '\n' && (i == 0 || text[i - 1] != '\r')) out.push_back('\r');
        out.push_back(text[i]);
    }
    return out;
}

bool writeFileUtf8(const std::wstring& path, const std::string& text) {
    HANDLE file = CreateFileW(path.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (file == INVALID_HANDLE_VALUE) return false;
    std::string data = windowsNewlines(text);
    size_t off = 0;
    bool ok = true;
    while (off < data.size()) {
        DWORD chunk = static_cast<DWORD>(std::min<size_t>(data.size() - off, 1u << 20));
        DWORD wrote = 0;
        if (!WriteFile(file, data.data() + off, chunk, &wrote, nullptr) || wrote != chunk) {
            ok = false;
            break;
        }
        off += wrote;
    }
    CloseHandle(file);
    return ok;
}

void printHelp() {
    if (!uiRussian()) {
        writeOut(
            "SchematicToCommands — classic .schematic files to Bedrock /fill and /setblock\n"
            "\n"
            "Usage:\n"
            "  SchematicToCommands_cli_x64.exe [options] <file.schematic>\n"
            "  SchematicToCommands_cli_x64.exe --self-test\n"
            "\n"
            "Coordinates:\n"
            "  --relative [dx dy dz]      shift from the executor. Empty is ~ ~ ~\n"
            "                             --relative 1 -1 1 writes ~1 ~-1 ~1\n"
            "  --absolute X Y Z           absolute origin, the schematic cell (0,0,0)\n"
            "\n"
            "Merge (on unless disabled):\n"
            "  --optimize                 fill the whole box, then carve the inside\n"
            "  --no-optimize              one /setblock per block\n"
            "\n"
            "Which blocks to place:\n"
            "  --air / --no-air           air, skipped by default\n"
            "  --water / --no-water       water (id 8 and 9), placed by default\n"
            "  --dry-waterlogged          place waterlogged blocks dry, on by default\n"
            "                             sea pickle 0 1 2 3 become 4 5 6 7\n"
            "  --no-dry-waterlogged       keep waterlogged data from the schematic\n"
            "  --lava / --no-lava         lava (id 10 and 11), placed by default\n"
            "  --structure-void / --no-structure-void\n"
            "                             structure void (id 217), skipped by default\n"
            "\n"
            "Other:\n"
            "  --materials auto|pocket|alpha\n"
            "  --slash / --no-slash       slash before the command, on by default\n"
            "  -o, --output <file>        write commands to a file instead of stdout\n"
            "  -h, --help                 this help\n"
            "\n"
            "Commands go to stdout. The summary goes to stderr.\n"
            "Data value 0 is omitted.\n");
        return;
    }
    writeOut(
        "SchematicToCommands — classic .schematic в команды Bedrock /fill и /setblock\n"
        "\n"
        "Использование:\n"
        "  SchematicToCommands_cli_x64.exe [параметры] <файл.schematic>\n"
        "  SchematicToCommands_cli_x64.exe --self-test\n"
        "\n"
        "Координаты:\n"
        "  --relative [dx dy dz]      сдвиг от исполнителя. Без чисел это ~ ~ ~\n"
        "                             --relative 1 -1 1 пишет ~1 ~-1 ~1\n"
        "  --absolute X Y Z           абсолютные координаты, X Y Z — угол схемы (0,0,0)\n"
        "\n"
        "Оптимизация (по умолчанию включена):\n"
        "  --optimize                 залить габарит, потом вырезать внутренность\n"
        "  --no-optimize              отдельный /setblock на каждый блок\n"
        "\n"
        "Какие блоки ставить:\n"
        "  --air / --no-air           воздух, по умолчанию не ставить\n"
        "  --water / --no-water       вода (id 8 и 9), по умолчанию ставить\n"
        "  --dry-waterlogged          заболоченные блоки ставить сухими, по умолчанию включено\n"
        "                             морской огурец 0 1 2 3 становится 4 5 6 7\n"
        "  --no-dry-waterlogged       оставить заболоченное data из схемы\n"
        "  --lava / --no-lava         лава (id 10 и 11), по умолчанию ставить\n"
        "  --structure-void / --no-structure-void\n"
        "                             структурная пустота (id 217), по умолчанию не ставить\n"
        "\n"
        "Прочее:\n"
        "  --materials auto|pocket|alpha\n"
        "                             палитра id. auto читает Materials из файла\n"
        "  --slash / --no-slash       слэш перед командой, по умолчанию со слэшем\n"
        "  -o, --output <файл>        записать команды в файл вместо stdout\n"
        "  -h, --help                 эта справка\n"
        "\n"
        "Команды пишутся в stdout (или в -o). Сводка пишется в stderr.\n"
        "Data 0 в конце команды не пишется.\n");
}

bool isOpt(const std::wstring& arg, const wchar_t* name) { return arg == name; }

bool looksLikeInt(const wchar_t* text) {
    if (!text || !text[0]) return false;
    size_t i = (text[0] == L'+' || text[0] == L'-') ? 1 : 0;
    if (!text[i]) return false;
    for (; text[i]; i++) {
        if (text[i] < L'0' || text[i] > L'9') return false;
    }
    return true;
}

bool parseI64(const std::wstring& text, int64_t& out) {
    if (text.empty()) return false;
    size_t i = 0;
    int sign = 1;
    if (text[0] == L'-') {
        sign = -1;
        i++;
    } else if (text[0] == L'+') {
        i++;
    }
    if (i >= text.size()) return false;
    uint64_t value = 0;
    for (; i < text.size(); i++) {
        if (text[i] < L'0' || text[i] > L'9') return false;
        value = value * 10u + static_cast<uint64_t>(text[i] - L'0');
    }
    out = sign < 0 ? -static_cast<int64_t>(value) : static_cast<int64_t>(value);
    return true;
}

}  // namespace

int wmain(int argc, wchar_t** argv) {
    try {
        ConvertOptions options;
        PaletteRequest palette = PaletteRequest::Auto;
        std::wstring input;
        std::wstring output;
        bool selfTest = false;
        for (int i = 1; i < argc; i++) {
            std::wstring arg = argv[i];
            if (isOpt(arg, L"-h") || isOpt(arg, L"--help") || isOpt(arg, L"/?")) {
                printHelp();
                return 0;
            }
            if (isOpt(arg, L"--self-test")) {
                selfTest = true;
                continue;
            }
            if (isOpt(arg, L"--relative")) {
                options.relative = true;
                if (i + 1 < argc && looksLikeInt(argv[i + 1])) {
                    if (i + 3 >= argc || !looksLikeInt(argv[i + 2]) || !looksLikeInt(argv[i + 3])) {
                        throw std::runtime_error(tr("--relative shift needs three integers: dx dy dz", "--relative сдвиг требует три числа: dx dy dz"));
                    }
                    if (!parseI64(argv[++i], options.originX) || !parseI64(argv[++i], options.originY) ||
                        !parseI64(argv[++i], options.originZ)) {
                        throw std::runtime_error(tr("Coordinates must be integers", "Координаты должны быть целыми числами"));
                    }
                }
                continue;
            }
            if (isOpt(arg, L"--absolute")) {
                if (i + 3 >= argc) throw std::runtime_error(tr("--absolute needs X Y Z", "--absolute требует три числа: X Y Z"));
                options.relative = false;
                if (!parseI64(argv[++i], options.originX) || !parseI64(argv[++i], options.originY) ||
                    !parseI64(argv[++i], options.originZ)) {
                    throw std::runtime_error(tr("Coordinates must be integers", "Координаты должны быть целыми числами"));
                }
                continue;
            }
            if (isOpt(arg, L"--optimize")) {
                options.optimize = true;
                continue;
            }
            if (isOpt(arg, L"--no-optimize")) {
                options.optimize = false;
                continue;
            }
            if (isOpt(arg, L"--air")) {
                options.includeAir = true;
                continue;
            }
            if (isOpt(arg, L"--no-air")) {
                options.includeAir = false;
                continue;
            }
            if (isOpt(arg, L"--water")) {
                options.includeWater = true;
                continue;
            }
            if (isOpt(arg, L"--no-water")) {
                options.includeWater = false;
                continue;
            }
            if (isOpt(arg, L"--dry-waterlogged")) {
                options.dryWaterlogged = true;
                continue;
            }
            if (isOpt(arg, L"--no-dry-waterlogged")) {
                options.dryWaterlogged = false;
                continue;
            }
            if (isOpt(arg, L"--lava")) {
                options.includeLava = true;
                continue;
            }
            if (isOpt(arg, L"--no-lava")) {
                options.includeLava = false;
                continue;
            }
            if (isOpt(arg, L"--structure-void")) {
                options.includeStructureVoid = true;
                continue;
            }
            if (isOpt(arg, L"--no-structure-void")) {
                options.includeStructureVoid = false;
                continue;
            }
            if (isOpt(arg, L"--slash")) {
                options.leadingSlash = true;
                continue;
            }
            if (isOpt(arg, L"--no-slash")) {
                options.leadingSlash = false;
                continue;
            }
            if (isOpt(arg, L"--materials")) {
                if (i + 1 >= argc) throw std::runtime_error(tr("--materials needs auto, pocket or alpha", "--materials требует auto, pocket или alpha"));
                std::wstring mode = argv[++i];
                for (wchar_t& ch : mode) {
                    if (ch >= L'A' && ch <= L'Z') ch = static_cast<wchar_t>(ch - L'A' + L'a');
                }
                if (mode == L"auto") palette = PaletteRequest::Auto;
                else if (mode == L"pocket" || mode == L"bedrock" || mode == L"pe") palette = PaletteRequest::Pocket;
                else if (mode == L"alpha" || mode == L"java") palette = PaletteRequest::Alpha;
                else throw std::runtime_error(tr("Unknown --materials value", "Неизвестное значение --materials"));
                continue;
            }
            if (isOpt(arg, L"-o") || isOpt(arg, L"--output")) {
                if (i + 1 >= argc) throw std::runtime_error(tr("--output needs a path", "--output требует путь к файлу"));
                output = argv[++i];
                continue;
            }
            if (!arg.empty() && arg[0] == L'-') throw std::runtime_error(tr("Unknown option", "Неизвестный параметр"));
            if (!input.empty()) throw std::runtime_error(tr("Only one schematic file is accepted", "Можно указать только один файл схемы"));
            input = arg;
        }
        if (selfTest) {
            runSelfTests();
            writeOut("self-test ok\n");
            return 0;
        }
        if (input.empty()) {
            printHelp();
            return 1;
        }
        Schematic schematic = readSchematicFile(input);
        applyPaletteRequest(schematic, palette);
        ConvertResult result = convertSchematic(schematic, options);
        std::string status = formatStatusRu(schematic, result, options);
        status.push_back('\n');
        writeErr(status);
        if (!output.empty()) {
            if (!writeFileUtf8(output, result.text)) throw std::runtime_error(tr("Cannot write the output file", "Не удалось записать файл команд"));
        } else {
            writeOut(result.text);
        }
        return 0;
    } catch (const std::exception& ex) {
        writeErr(std::string(tr("Error: ", "Ошибка: ")) + ex.what() + "\n");
        return 1;
    }
}
