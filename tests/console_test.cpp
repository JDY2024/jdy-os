#include <array>
#include <cassert>
#include <climits>
#include <string>
#include <string_view>

#include "console.hpp"
#include "printk.hpp"

static constexpr Color kForeground{10, 20, 30};
static constexpr Color kBackground{40, 50, 60};
static Console console;

class Screen {
public:
    static constexpr unsigned kColumns = 64;
    static constexpr unsigned kRows = 3;

    explicit Screen(uint32_t format) : format_{format}
    {
        bytes_.fill(kGuard);
        FramebufferConfig config{
            reinterpret_cast<uintptr_t>(bytes_.data() + 1), bytes_.size() - 2,
            kWidth + 1, kHeight + 1, kStride, format
        };
        console.Initialize(config, kForeground, kBackground);
    }

    void Expect(std::string_view first = {}, std::string_view second = {},
                std::string_view third = {}) const
    {
        const std::string_view lines[] = {first, second, third};
        for (unsigned y = 0; y <= kHeight; ++y) {
            const auto text = lines[y < kHeight ? y / kFontHeight : 0];
            for (unsigned x = 0; x < kStride; ++x) {
                const auto* pixel = bytes_.data() + 1 + 4 * (y * kStride + x);
                if (y >= kHeight || x >= kWidth) {
                    for (unsigned channel = 0; channel < 4; ++channel)
                        assert(pixel[channel] == kGuard);
                    continue;
                }
                const unsigned column = x / kFontWidth;
                const char c = column < text.size() ? text[column] : ' ';
                const uint8_t bits = GlyphRow(Glyph(c), y % kFontHeight);
                const Color expected = bits & (0x80 >> (x % kFontWidth))
                    ? kForeground : kBackground;
                const bool rgb = format_ == FRAMEBUFFER_RGB;
                assert(pixel[0] == (rgb ? expected.red : expected.blue));
                assert(pixel[1] == expected.green);
                assert(pixel[2] == (rgb ? expected.blue : expected.red));
                assert(pixel[3] == 0);
            }
        }
        assert(bytes_.front() == kGuard && bytes_.back() == kGuard);
    }

private:
    static constexpr unsigned kWidth = kColumns * kFontWidth;
    static constexpr unsigned kHeight = kRows * kFontHeight;
    static constexpr unsigned kStride = kWidth + 5;
    static constexpr uint8_t kGuard = 0xa5;
    uint32_t format_;
    std::array<uint8_t, 4 * kStride * (kHeight + 1) + 2> bytes_;
};

static void TestConsole(uint32_t format)
{
    Screen screen{format};
    console.PutString("");
    screen.Expect();

    const std::string full(Screen::kColumns, 'A');
    console.PutString(full.c_str());
    console.PutChar('B');
    screen.Expect(full, "B");
    console.PutString("\nC\n");
    screen.Expect("B", "C");
    console.PutString("D\nE\nF");
    screen.Expect("D", "E", "F");
    console.PutString("\n\n");
    screen.Expect("F");

    console.Clear();
    screen.Expect();
    console.PutString("New\xff");
    screen.Expect("New?");
}

static void TestPrintk()
{
    Screen screen{FRAMEBUFFER_RGB};
    printk("discarded %u", 23u);
    screen.Expect();
    InitializePrintk(console);

    printk("%c %s %% ", 'A', "hello");
    printk("%d %d %d", 123, -456, 0);
    printk("\n%d %d %u %x %x %u", INT_MIN, INT_MAX, UINT_MAX, 0x1234u, 0u, 0u);
    printk("\n%llu %llx", ULLONG_MAX, ULLONG_MAX);
    screen.Expect("A hello % 123 -456 0", "-2147483648 2147483647 4294967295 1234 0 0",
                  "18446744073709551615 ffffffffffffffff");

    console.Clear();
    printk("%p %p %s\n", reinterpret_cast<void*>(uintptr_t{0x123456789abcdef0ULL}),
           static_cast<void*>(nullptr), static_cast<const char*>(nullptr));
    printk("%q %lld %08x %d %", 17);
    printk("\n%ll");
    screen.Expect("0x123456789abcdef0 0x0 (null)", "%q %lld %08x 17 %", "%ll");

    console.Clear();
    const std::string long_text(Screen::kColumns * 4, 'L');
    printk("%s%s", long_text.c_str(), "tail");
    const std::string full(Screen::kColumns, 'L');
    screen.Expect(full, full, "tail");
}

static void TestCapacity()
{
    std::array<uint8_t, 6> bytes{};
    bytes.front() = bytes.back() = 0xa5;
    FramebufferConfig config{
        reinterpret_cast<uintptr_t>(bytes.data() + 1), 4, 7, 16, 7, FRAMEBUFFER_RGB
    };
    console.Initialize(config, kForeground, kBackground);
    console.PutString("no cells\n");
    assert(bytes[1] == 0);

    config.horizontal_resolution = config.pixels_per_scan_line = 4096;
    config.vertical_resolution = 4096;
    console.Initialize(config, kForeground, kBackground);
    // Both dimensions exceed capacity and the simulated framebuffer holds one pixel.
    for (unsigned i = 0; i < Console::kMaxRows; ++i)
        console.NewLine();
    const std::string full(Console::kMaxColumns, 'A');
    console.PutString(full.c_str());
    assert(bytes[1] == kBackground.red);
    assert(bytes.front() == 0xa5 && bytes.back() == 0xa5);
}

int main()
{
    for (int c = 0x21; c <= 0x7e; ++c) {
        assert(Glyph(c) != 0);
        if (c != '?') assert(Glyph(c) != Glyph('?'));
    }
    TestConsole(FRAMEBUFFER_RGB);
    TestConsole(FRAMEBUFFER_BGR);
    TestPrintk();
    TestCapacity();
}
