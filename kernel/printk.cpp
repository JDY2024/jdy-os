#include "printk.hpp"

#include <stdarg.h>

#include "console.hpp"

static constinit Console* output = nullptr;

void InitializePrintk(Console& console)
{
    output = &console;
}

static void PutUnsigned(Console& console, unsigned long long value, unsigned base)
{
    constexpr char digits[] = "0123456789abcdef";
    char reversed[20]; // UINT64_MAX has 20 decimal digits and 16 hex digits.
    unsigned count = 0;
    do {
        reversed[count++] = digits[value % base];
        value /= base;
    } while (value);
    while (count) console.PutChar(reversed[--count]);
}

void printk(const char* format, ...)
{
    if (!output || !format) return;
    Console& console = *output;
    va_list args;
    va_start(args, format);

    while (*format) {
        if (*format != '%') {
            console.PutChar(*format++);
            continue;
        }

        const char* directive = format++;
        const bool wide = format[0] == 'l' && format[1] == 'l';
        if (wide) format += 2;
        const char specifier = *format;
        if (specifier) ++format;

        if (specifier == 'u' || specifier == 'x') {
            const auto value = wide ? va_arg(args, unsigned long long)
                                    : va_arg(args, unsigned int);
            PutUnsigned(console, value, specifier == 'u' ? 10 : 16);
            continue;
        }

        if (!wide) {
            switch (specifier) {
            case 'c':
                console.PutChar(static_cast<char>(va_arg(args, int)));
                continue;
            case 's': {
                const char* value = va_arg(args, const char*);
                console.PutString(value ? value : "(null)");
                continue;
            }
            case 'd': {
                const int value = va_arg(args, int);
                unsigned int magnitude = static_cast<unsigned int>(value);
                if (value < 0) {
                    console.PutChar('-');
                    magnitude = 0u - magnitude;
                }
                PutUnsigned(console, magnitude, 10);
                continue;
            }
            case 'p':
                console.PutString("0x");
                PutUnsigned(console, reinterpret_cast<uintptr_t>(va_arg(args, void*)), 16);
                continue;
            case '%':
                console.PutChar('%');
                continue;
            }
        }

        while (directive != format) console.PutChar(*directive++);
    }

    va_end(args);
}
