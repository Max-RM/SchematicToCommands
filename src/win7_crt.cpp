// libc++ refers to the Universal CRT helper __stdio_common_vswprintf.
// x86 and x64 builds link msvcrt.dll instead, so the helper is provided here.
// The function is not on the hot path of this program; it only has to link.

#ifdef STC_WIN7_CRT

#include <stdarg.h>
#include <stddef.h>

extern "C" int __cdecl _vsnwprintf(wchar_t* buffer, size_t count, const wchar_t* format, va_list args);

extern "C" int __cdecl __stdio_common_vswprintf(unsigned long long options, wchar_t* buffer, size_t count,
                                               const wchar_t* format, void* locale, va_list args) {
    (void)options;
    (void)locale;
    if (count == 0 || buffer == nullptr) return 0;
    size_t limit = count;
    if (limit > 0x7fffffffu) limit = 0x7fffffffu;
    return _vsnwprintf(buffer, limit, format, args);
}

#endif
