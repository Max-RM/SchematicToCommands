#include "convert.hpp"
#include "i18n.hpp"
#include "schematic.hpp"

#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <commctrl.h>
#include <commdlg.h>
#include <shellapi.h>

#include <cstring>
#include <stdexcept>
#include <string>

namespace {

enum {
    IDC_PATH = 1001,
    IDC_BROWSE,
    IDC_REL,
    IDC_ABS,
    IDC_X,
    IDC_Y,
    IDC_Z,
    IDC_OPT,
    IDC_DRY,
    IDC_AIR,
    IDC_WATER,
    IDC_LAVA,
    IDC_VOID,
    IDC_SLASH,
    IDC_PALETTE,
    IDC_CONVERT,
    IDC_OUTPUT,
    IDC_COPY,
    IDC_CLEAR,
    IDC_SAVE,
    IDC_STATUS
};

struct App {
    HWND hwnd = nullptr;
    HWND path = nullptr;
    HWND rel = nullptr;
    HWND abs = nullptr;
    HWND x = nullptr;
    HWND y = nullptr;
    HWND z = nullptr;
    HWND output = nullptr;
    HWND status = nullptr;
    HFONT ui = nullptr;
    HFONT mono = nullptr;
    int dpi = 96;
};

App* appFrom(HWND hwnd) { return reinterpret_cast<App*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA)); }

int scale(const App* app, int px) { return MulDiv(px, app->dpi, 96); }

std::wstring windowText(HWND hwnd) {
    int n = GetWindowTextLengthW(hwnd);
    std::wstring text(static_cast<size_t>(n), L'\0');
    if (n > 0) GetWindowTextW(hwnd, &text[0], n + 1);
    return text;
}

std::wstring trim(std::wstring text) {
    size_t begin = 0;
    while (begin < text.size() && (text[begin] == L' ' || text[begin] == L'"')) begin++;
    size_t end = text.size();
    while (end > begin && (text[end - 1] == L' ' || text[end - 1] == L'"')) end--;
    return text.substr(begin, end - begin);
}

bool parseI64(const std::wstring& text, int64_t& out) {
    size_t i = 0;
    while (i < text.size() && text[i] == L' ') i++;
    if (i == text.size()) {
        out = 0;
        return true;
    }
    int sign = 1;
    if (text[i] == L'-') {
        sign = -1;
        i++;
    } else if (text[i] == L'+') {
        i++;
    }
    if (i >= text.size()) return false;
    uint64_t value = 0;
    for (; i < text.size(); i++) {
        if (text[i] == L' ') continue;
        if (text[i] < L'0' || text[i] > L'9') return false;
        value = value * 10u + static_cast<uint64_t>(text[i] - L'0');
    }
    out = sign < 0 ? -static_cast<int64_t>(value) : static_cast<int64_t>(value);
    return true;
}

std::wstring utf8ToWide(const std::string& text) {
    if (text.empty()) return std::wstring();
    int n = MultiByteToWideChar(CP_UTF8, 0, text.data(), static_cast<int>(text.size()), nullptr, 0);
    if (n <= 0) return std::wstring();
    std::wstring out(static_cast<size_t>(n), L'\0');
    MultiByteToWideChar(CP_UTF8, 0, text.data(), static_cast<int>(text.size()), &out[0], n);
    return out;
}

std::wstring toCrlf(const std::wstring& text) {
    std::wstring out;
    out.reserve(text.size() + 8);
    for (size_t i = 0; i < text.size(); i++) {
        if (text[i] == L'\n' && (i == 0 || text[i - 1] != L'\r')) out.push_back(L'\r');
        out.push_back(text[i]);
    }
    return out;
}

void setStatus(App* app, const std::wstring& text) { SetWindowTextW(app->status, text.c_str()); }

void showAxis(HWND edit, bool relative) {
    std::wstring text = trim(windowText(edit));
    if (relative) {
        int64_t value = 0;
        if (text.empty() || (parseI64(text, value) && value == 0)) SetWindowTextW(edit, L"");
        return;
    }
    if (text.empty()) SetWindowTextW(edit, L"0");
}

void enableCoords(App* app) {
    bool absolute = SendMessageW(app->abs, BM_GETCHECK, 0, 0) == BST_CHECKED;
    SetWindowTextW(GetDlgItem(app->hwnd, 2002), absolute ? L"X" : L"~");
    SetWindowTextW(GetDlgItem(app->hwnd, 2003), absolute ? L"Y" : L"~");
    SetWindowTextW(GetDlgItem(app->hwnd, 2004), absolute ? L"Z" : L"~");
    EnableWindow(app->x, TRUE);
    EnableWindow(app->y, TRUE);
    EnableWindow(app->z, TRUE);
    showAxis(app->x, !absolute);
    showAxis(app->y, !absolute);
    showAxis(app->z, !absolute);
}

HWND make(HWND parent, const wchar_t* cls, const wchar_t* text, DWORD style, int id, HFONT font) {
    HWND hwnd = CreateWindowExW(0, cls, text, WS_CHILD | WS_VISIBLE | WS_CLIPSIBLINGS | style, 0, 0, 10, 10, parent,
                                reinterpret_cast<HMENU>(static_cast<INT_PTR>(id)), GetModuleHandleW(nullptr), nullptr);
    SendMessageW(hwnd, WM_SETFONT, reinterpret_cast<WPARAM>(font), TRUE);
    return hwnd;
}

LRESULT CALLBACK editSubclass(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp, UINT_PTR, DWORD_PTR) {
    if (msg == WM_KEYDOWN && (wp == 'A' || wp == 'a') && (GetKeyState(VK_CONTROL) & 0x8000)) {
        SendMessageW(hwnd, EM_SETSEL, 0, -1);
        return 0;
    }
    if (msg == WM_KEYDOWN && wp == VK_RETURN && (GetKeyState(VK_CONTROL) & 0x8000)) {
        SendMessageW(GetParent(hwnd), WM_COMMAND, MAKEWPARAM(IDC_CONVERT, BN_CLICKED), 0);
        return 0;
    }
    return DefSubclassProc(hwnd, msg, wp, lp);
}

void layout(App* app) {
    RECT rc{};
    GetClientRect(app->hwnd, &rc);
    int w = rc.right;
    int h = rc.bottom;
    int m = scale(app, 10);
    int row = scale(app, 24);
    int y = m;
    int label = scale(app, 36);
    int browse = scale(app, 84);
    HWND fileLabel = GetDlgItem(app->hwnd, 2000);
    MoveWindow(fileLabel, m, y + scale(app, 3), label, row, TRUE);
    MoveWindow(app->path, m + label, y, w - m * 2 - label - browse - scale(app, 6), row, TRUE);
    MoveWindow(GetDlgItem(app->hwnd, IDC_BROWSE), w - m - browse, y, browse, row, TRUE);
    y += row + scale(app, 8);

    // A themed group box fills its whole rectangle and hides the radios and edits.
    int cap = scale(app, 92);
    MoveWindow(GetDlgItem(app->hwnd, 2001), m, y + scale(app, 3), cap, row, TRUE);
    MoveWindow(app->rel, m + cap, y, scale(app, 240), row, TRUE);
    MoveWindow(app->abs, m + cap + scale(app, 248), y, scale(app, 150), row, TRUE);
    y += row + scale(app, 6);
    int field = scale(app, 88);
    int lab = scale(app, 18);
    int gap = scale(app, 10);
    int x0 = m;
    MoveWindow(GetDlgItem(app->hwnd, 2002), x0, y + scale(app, 3), lab, row, TRUE);
    x0 += lab;
    MoveWindow(app->x, x0, y, field, row, TRUE);
    x0 += field + gap;
    MoveWindow(GetDlgItem(app->hwnd, 2003), x0, y + scale(app, 3), lab, row, TRUE);
    x0 += lab;
    MoveWindow(app->y, x0, y, field, row, TRUE);
    x0 += field + gap;
    MoveWindow(GetDlgItem(app->hwnd, 2004), x0, y + scale(app, 3), lab, row, TRUE);
    x0 += lab;
    MoveWindow(app->z, x0, y, field, row, TRUE);
    y += row + scale(app, 8);

    MoveWindow(GetDlgItem(app->hwnd, IDC_OPT), m, y, w - m * 2, row, TRUE);
    y += row + scale(app, 4);
    int checkY = y;
    int x = m;
    auto placeCheck = [&](int id, int width) {
        MoveWindow(GetDlgItem(app->hwnd, id), x, checkY, scale(app, width), row, TRUE);
        x += scale(app, width + 8);
    };
    placeCheck(IDC_SLASH, 150);
    placeCheck(IDC_AIR, 70);
    placeCheck(IDC_WATER, 60);
    placeCheck(IDC_LAVA, 60);
    placeCheck(IDC_VOID, 180);
    y += row + scale(app, 4);
    MoveWindow(GetDlgItem(app->hwnd, IDC_DRY), m, y, w - m * 2, row, TRUE);
    y += row + scale(app, 6);
    MoveWindow(GetDlgItem(app->hwnd, 2005), m, y + scale(app, 3), scale(app, 70), row, TRUE);
    MoveWindow(GetDlgItem(app->hwnd, IDC_PALETTE), m + scale(app, 74), y, scale(app, 180), scale(app, 200), TRUE);
    MoveWindow(GetDlgItem(app->hwnd, IDC_CONVERT), m + scale(app, 266), y, scale(app, 160), row, TRUE);
    y += row + scale(app, 8);
    MoveWindow(app->status, m, y, w - m * 2, scale(app, 36), TRUE);
    y += scale(app, 40);
    int buttons = scale(app, 34);
    int outputH = h - y - buttons - m;
    if (outputH < scale(app, 80)) outputH = scale(app, 80);
    MoveWindow(app->output, m, y, w - m * 2, outputH, TRUE);
    y += outputH + scale(app, 8);
    MoveWindow(GetDlgItem(app->hwnd, IDC_COPY), m, y, scale(app, 150), row, TRUE);
    MoveWindow(GetDlgItem(app->hwnd, IDC_CLEAR), m + scale(app, 158), y, scale(app, 120), row, TRUE);
    MoveWindow(GetDlgItem(app->hwnd, IDC_SAVE), m + scale(app, 286), y, scale(app, 140), row, TRUE);
}

void browseFile(App* app) {
    wchar_t file[32768];
    GetWindowTextW(app->path, file, 32768);
    OPENFILENAMEW ofn{};
    ofn.lStructSize = sizeof(ofn);
    ofn.hwndOwner = app->hwnd;
    ofn.lpstrFilter = trw(L"Schematic (*.schematic)\0*.schematic\0All files\0*.*\0",
                          L"Schematic (*.schematic)\0*.schematic\0Все файлы\0*.*\0");
    ofn.lpstrFile = file;
    ofn.nMaxFile = 32768;
    ofn.Flags = OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST | OFN_EXPLORER | OFN_HIDEREADONLY;
    ofn.lpstrDefExt = L"schematic";
    ofn.lpstrTitle = trw(L"Open schematic", L"Открыть schematic");
    if (GetOpenFileNameW(&ofn)) SetWindowTextW(app->path, file);
}

bool copyAll(App* app) {
    std::wstring text = windowText(app->output);
    if (text.empty()) {
        setStatus(app, trw(L"Nothing to copy.", L"Нечего копировать."));
        return false;
    }
    if (!OpenClipboard(app->hwnd)) {
        setStatus(app, trw(L"Clipboard is busy.", L"Буфер обмена занят."));
        return false;
    }
    EmptyClipboard();
    size_t bytes = (text.size() + 1) * sizeof(wchar_t);
    HGLOBAL mem = GlobalAlloc(GMEM_MOVEABLE, bytes);
    if (!mem) {
        CloseClipboard();
        return false;
    }
    std::memcpy(GlobalLock(mem), text.c_str(), bytes);
    GlobalUnlock(mem);
    SetClipboardData(CF_UNICODETEXT, mem);
    CloseClipboard();
    setStatus(app, trw(L"Copied to the clipboard.", L"Скопировано в буфер обмена."));
    return true;
}

void saveText(App* app) {
    std::wstring text = windowText(app->output);
    wchar_t file[32768] = L"";
    OPENFILENAMEW ofn{};
    ofn.lStructSize = sizeof(ofn);
    ofn.hwndOwner = app->hwnd;
    ofn.lpstrFilter = trw(L"Text (*.txt)\0*.txt\0Function (*.mcfunction)\0*.mcfunction\0All files\0*.*\0",
                          L"Текст (*.txt)\0*.txt\0Функция (*.mcfunction)\0*.mcfunction\0Все файлы\0*.*\0");
    ofn.lpstrFile = file;
    ofn.nMaxFile = 32768;
    ofn.Flags = OFN_OVERWRITEPROMPT | OFN_EXPLORER | OFN_PATHMUSTEXIST;
    ofn.lpstrDefExt = L"txt";
    ofn.lpstrTitle = trw(L"Save commands", L"Сохранить команды");
    if (!GetSaveFileNameW(&ofn)) return;
    HANDLE out = CreateFileW(file, GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (out == INVALID_HANDLE_VALUE) {
        MessageBoxW(app->hwnd, trw(L"Could not create the file.", L"Не удалось создать файл."), L"SchematicToCommands", MB_ICONERROR);
        return;
    }
    int bytes = WideCharToMultiByte(CP_UTF8, 0, text.c_str(), static_cast<int>(text.size()), nullptr, 0, nullptr, nullptr);
    std::string utf8(static_cast<size_t>(bytes), '\0');
    if (bytes > 0) WideCharToMultiByte(CP_UTF8, 0, text.c_str(), static_cast<int>(text.size()), &utf8[0], bytes, nullptr, nullptr);
    DWORD wrote = 0;
    BOOL ok = TRUE;
    if (!utf8.empty()) ok = WriteFile(out, utf8.data(), static_cast<DWORD>(utf8.size()), &wrote, nullptr);
    CloseHandle(out);
    if (!ok) MessageBoxW(app->hwnd, trw(L"Could not write the file.", L"Не удалось записать файл."), L"SchematicToCommands", MB_ICONERROR);
    else setStatus(app, trw(L"File saved.", L"Файл сохранён."));
}

void convertNow(App* app) {
    try {
        std::wstring path = trim(windowText(app->path));
        if (path.empty()) throw std::runtime_error(tr("Choose a .schematic file", "Укажите файл .schematic"));
        ConvertOptions opt;
        opt.relative = SendMessageW(app->rel, BM_GETCHECK, 0, 0) == BST_CHECKED;
        opt.optimize = SendMessageW(GetDlgItem(app->hwnd, IDC_OPT), BM_GETCHECK, 0, 0) == BST_CHECKED;
        opt.includeAir = SendMessageW(GetDlgItem(app->hwnd, IDC_AIR), BM_GETCHECK, 0, 0) == BST_CHECKED;
        opt.includeWater = SendMessageW(GetDlgItem(app->hwnd, IDC_WATER), BM_GETCHECK, 0, 0) == BST_CHECKED;
        opt.dryWaterlogged = SendMessageW(GetDlgItem(app->hwnd, IDC_DRY), BM_GETCHECK, 0, 0) == BST_CHECKED;
        opt.includeLava = SendMessageW(GetDlgItem(app->hwnd, IDC_LAVA), BM_GETCHECK, 0, 0) == BST_CHECKED;
        opt.includeStructureVoid = SendMessageW(GetDlgItem(app->hwnd, IDC_VOID), BM_GETCHECK, 0, 0) == BST_CHECKED;
        opt.leadingSlash = SendMessageW(GetDlgItem(app->hwnd, IDC_SLASH), BM_GETCHECK, 0, 0) == BST_CHECKED;
        auto readAxis = [&](HWND edit, int64_t& out) {
            std::wstring text = trim(windowText(edit));
            if (opt.relative && text.empty()) {
                out = 0;
                return true;
            }
            return parseI64(text, out);
        };
        if (!readAxis(app->x, opt.originX) || !readAxis(app->y, opt.originY) || !readAxis(app->z, opt.originZ)) {
            if (opt.relative) {
                throw std::runtime_error(tr("The ~ boxes must be empty or integers", "Поля ~ должны быть пустыми или целыми числами"));
            }
            throw std::runtime_error(tr("X Y Z must be integers", "Координаты X Y Z должны быть целыми числами"));
        }
        PaletteRequest palette = PaletteRequest::Auto;
        int sel = static_cast<int>(SendMessageW(GetDlgItem(app->hwnd, IDC_PALETTE), CB_GETCURSEL, 0, 0));
        if (sel == 1) palette = PaletteRequest::Pocket;
        if (sel == 2) palette = PaletteRequest::Alpha;
        setStatus(app, trw(L"Reading...", L"Чтение..."));
        UpdateWindow(app->status);
        Schematic schematic = readSchematicFile(path);
        applyPaletteRequest(schematic, palette);
        ConvertResult result = convertSchematic(schematic, opt);
        std::wstring shown = toCrlf(utf8ToWide(result.text));
        SetWindowTextW(app->output, shown.c_str());
        SendMessageW(app->output, EM_SETSEL, 0, 0);
        setStatus(app, utf8ToWide(formatStatusRu(schematic, result, opt)));
    } catch (const std::exception& ex) {
        std::wstring message = utf8ToWide(ex.what());
        if (message.empty()) message = trw(L"Unknown error", L"Неизвестная ошибка");
        setStatus(app, message);
        MessageBoxW(app->hwnd, message.c_str(), L"SchematicToCommands", MB_ICONERROR);
    }
}

void onCommand(App* app, int id, int code) {
    if (id == IDC_BROWSE && code == BN_CLICKED) browseFile(app);
    if ((id == IDC_REL || id == IDC_ABS) && code == BN_CLICKED) enableCoords(app);
    if (id == IDC_CONVERT && code == BN_CLICKED) convertNow(app);
    if (id == IDC_COPY && code == BN_CLICKED) copyAll(app);
    if (id == IDC_CLEAR && code == BN_CLICKED) {
        SetWindowTextW(app->output, L"");
        setStatus(app, trw(L"Command list cleared.", L"Список команд очищен."));
    }
    if (id == IDC_SAVE && code == BN_CLICKED) saveText(app);
}

LRESULT CALLBACK wndProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    App* app = appFrom(hwnd);
    switch (msg) {
    case WM_CREATE: {
        app = new App();
        app->hwnd = hwnd;
        SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(app));
        HDC dc = GetDC(hwnd);
        app->dpi = GetDeviceCaps(dc, LOGPIXELSX);
        if (app->dpi < 96) app->dpi = 96;
        ReleaseDC(hwnd, dc);
        NONCLIENTMETRICSW ncm{};
        ncm.cbSize = sizeof(ncm);
        if (SystemParametersInfoW(SPI_GETNONCLIENTMETRICS, sizeof(ncm), &ncm, 0)) app->ui = CreateFontIndirectW(&ncm.lfMessageFont);
        if (!app->ui) app->ui = static_cast<HFONT>(GetStockObject(DEFAULT_GUI_FONT));
        app->mono = CreateFontW(-MulDiv(10, app->dpi, 72), 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE, DEFAULT_CHARSET,
                                OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY, FIXED_PITCH | FF_MODERN, L"Consolas");
        auto label = [&](int id, const wchar_t* text) {
            return make(hwnd, L"STATIC", text, SS_LEFT, id, app->ui);
        };
        label(2000, trw(L"File", L"Файл"));
        app->path = make(hwnd, L"EDIT", L"", WS_BORDER | ES_AUTOHSCROLL | WS_TABSTOP, IDC_PATH, app->ui);
        make(hwnd, L"BUTTON", trw(L"Browse...", L"Обзор..."), WS_TABSTOP, IDC_BROWSE, app->ui);
        label(2001, trw(L"Origin", L"Координаты"));
        app->rel = make(hwnd, L"BUTTON", trw(L"Relative (~ ~ ~)", L"Относительные (~ ~ ~)"), BS_AUTORADIOBUTTON | WS_GROUP | WS_TABSTOP, IDC_REL, app->ui);
        app->abs = make(hwnd, L"BUTTON", trw(L"Absolute", L"Абсолютные"), BS_AUTORADIOBUTTON | WS_TABSTOP, IDC_ABS, app->ui);
        SendMessageW(app->rel, BM_SETCHECK, BST_CHECKED, 0);
        label(2002, L"~");
        label(2003, L"~");
        label(2004, L"~");
        app->x = make(hwnd, L"EDIT", L"", WS_BORDER | ES_AUTOHSCROLL | WS_TABSTOP, IDC_X, app->ui);
        app->y = make(hwnd, L"EDIT", L"", WS_BORDER | ES_AUTOHSCROLL | WS_TABSTOP, IDC_Y, app->ui);
        app->z = make(hwnd, L"EDIT", L"", WS_BORDER | ES_AUTOHSCROLL | WS_TABSTOP, IDC_Z, app->ui);
        make(hwnd, L"BUTTON", trw(L"Optimization algorithm (deletes blocks inside)", L"Алгоритм оптимизации (удалит блоки внутри)"), BS_AUTOCHECKBOX | WS_TABSTOP | WS_GROUP, IDC_OPT, app->ui);
        make(hwnd, L"BUTTON", trw(L"Leading slash", L"Слэш перед командой"), BS_AUTOCHECKBOX | WS_TABSTOP, IDC_SLASH, app->ui);
        make(hwnd, L"BUTTON", trw(L"Air", L"Воздух"), BS_AUTOCHECKBOX | WS_TABSTOP, IDC_AIR, app->ui);
        make(hwnd, L"BUTTON", trw(L"Water", L"Вода"), BS_AUTOCHECKBOX | WS_TABSTOP, IDC_WATER, app->ui);
        make(hwnd, L"BUTTON", trw(L"Lava", L"Лава"), BS_AUTOCHECKBOX | WS_TABSTOP, IDC_LAVA, app->ui);
        make(hwnd, L"BUTTON", trw(L"Structure void", L"Структурная пустота"), BS_AUTOCHECKBOX | WS_TABSTOP, IDC_VOID, app->ui);
        make(hwnd, L"BUTTON", trw(L"Place waterlogged blocks dry", L"Заболоченные блоки ставить сухими"), BS_AUTOCHECKBOX | WS_TABSTOP, IDC_DRY, app->ui);
        SendMessageW(GetDlgItem(hwnd, IDC_OPT), BM_SETCHECK, BST_CHECKED, 0);
        SendMessageW(GetDlgItem(hwnd, IDC_DRY), BM_SETCHECK, BST_CHECKED, 0);
        SendMessageW(GetDlgItem(hwnd, IDC_SLASH), BM_SETCHECK, BST_CHECKED, 0);
        SendMessageW(GetDlgItem(hwnd, IDC_WATER), BM_SETCHECK, BST_CHECKED, 0);
        SendMessageW(GetDlgItem(hwnd, IDC_LAVA), BM_SETCHECK, BST_CHECKED, 0);
        label(2005, trw(L"Palette", L"Палитра"));
        HWND palette = make(hwnd, L"COMBOBOX", L"", CBS_DROPDOWNLIST | WS_TABSTOP | WS_VSCROLL, IDC_PALETTE, app->ui);
        SendMessageW(palette, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(trw(L"Auto from file", L"Авто из файла")));
        SendMessageW(palette, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(trw(L"Pocket (Bedrock)", L"Pocket (Bedrock)")));
        SendMessageW(palette, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(trw(L"Alpha (Java)", L"Alpha (Java)")));
        SendMessageW(palette, CB_SETCURSEL, 0, 0);
        make(hwnd, L"BUTTON", trw(L"Convert", L"Конвертировать"), WS_TABSTOP, IDC_CONVERT, app->ui);
        app->status = make(hwnd, L"STATIC", trw(L"Open a .schematic. The list supports Ctrl+A, Ctrl+C, Ctrl+X and Ctrl+V.", L"Откройте .schematic. В списке работают Ctrl+A, Ctrl+C, Ctrl+X и Ctrl+V."), SS_LEFT, IDC_STATUS, app->ui);
        app->output = make(hwnd, L"EDIT", L"",
                           WS_BORDER | WS_VSCROLL | WS_HSCROLL | ES_MULTILINE | ES_AUTOVSCROLL | ES_AUTOHSCROLL | ES_WANTRETURN | WS_TABSTOP,
                           IDC_OUTPUT, app->mono ? app->mono : app->ui);
        SendMessageW(app->output, EM_SETLIMITTEXT, 0, 0);
        make(hwnd, L"BUTTON", trw(L"Copy all", L"Копировать всё"), WS_TABSTOP, IDC_COPY, app->ui);
        make(hwnd, L"BUTTON", trw(L"Clear", L"Очистить"), WS_TABSTOP, IDC_CLEAR, app->ui);
        make(hwnd, L"BUTTON", trw(L"Save...", L"Сохранить..."), WS_TABSTOP, IDC_SAVE, app->ui);
        SetWindowSubclass(app->path, editSubclass, 1, 0);
        SetWindowSubclass(app->output, editSubclass, 1, 0);
        SetWindowSubclass(app->x, editSubclass, 1, 0);
        SetWindowSubclass(app->y, editSubclass, 1, 0);
        SetWindowSubclass(app->z, editSubclass, 1, 0);
        enableCoords(app);
        DragAcceptFiles(hwnd, TRUE);
        return 0;
    }
    case WM_SIZE:
        if (app) layout(app);
        return 0;
    case WM_COMMAND:
        if (app) onCommand(app, LOWORD(wp), HIWORD(wp));
        return 0;
    case WM_DROPFILES:
        if (app) {
            HDROP drop = reinterpret_cast<HDROP>(wp);
            wchar_t file[32768];
            if (DragQueryFileW(drop, 0, file, 32768)) SetWindowTextW(app->path, file);
            DragFinish(drop);
        }
        return 0;
    case WM_DESTROY:
        if (app) {
            if (app->ui) DeleteObject(app->ui);
            if (app->mono) DeleteObject(app->mono);
            delete app;
            SetWindowLongPtrW(hwnd, GWLP_USERDATA, 0);
        }
        PostQuitMessage(0);
        return 0;
    default:
        return DefWindowProcW(hwnd, msg, wp, lp);
    }
}

}  // namespace

int WINAPI wWinMain(HINSTANCE instance, HINSTANCE, PWSTR, int show) {
    SetProcessDPIAware();
    INITCOMMONCONTROLSEX icc{sizeof(icc), ICC_STANDARD_CLASSES | ICC_WIN95_CLASSES};
    InitCommonControlsEx(&icc);
    WNDCLASSEXW wc{};
    wc.cbSize = sizeof(wc);
    wc.lpfnWndProc = wndProc;
    wc.hInstance = instance;
    wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    wc.hbrBackground = reinterpret_cast<HBRUSH>(COLOR_BTNFACE + 1);
    wc.lpszClassName = L"SchematicToCommands";
    wc.hIcon = LoadIconW(nullptr, IDI_APPLICATION);
    RegisterClassExW(&wc);
    int dpi = 96;
    HDC screen = GetDC(nullptr);
    if (screen) {
        dpi = GetDeviceCaps(screen, LOGPIXELSX);
        ReleaseDC(nullptr, screen);
    }
    HWND hwnd = CreateWindowExW(0, L"SchematicToCommands", L"SchematicToCommands", WS_OVERLAPPEDWINDOW | WS_CLIPCHILDREN,
                                CW_USEDEFAULT, CW_USEDEFAULT, MulDiv(980, dpi, 96), MulDiv(700, dpi, 96), nullptr, nullptr,
                                instance, nullptr);
    if (!hwnd) return 1;
    ShowWindow(hwnd, show);
    UpdateWindow(hwnd);
    MSG msg;
    while (GetMessageW(&msg, nullptr, 0, 0)) {
        if (!IsDialogMessageW(hwnd, &msg)) {
            TranslateMessage(&msg);
            DispatchMessageW(&msg);
        }
    }
    return static_cast<int>(msg.wParam);
}
