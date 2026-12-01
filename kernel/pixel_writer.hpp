#pragma once

#include "framebuffer_config.h"
#include "font.h"

struct Color {
    uint8_t red, green, blue;
};

class PixelWriter {
public:
    explicit PixelWriter(const FramebufferConfig& config) : config_{config} {}

    void WritePixel(uint32_t x, uint32_t y, Color color) const
    {
        if (x >= config_.horizontal_resolution || y >= config_.vertical_resolution)
            return;

        const uint64_t index = uint64_t{y} * config_.pixels_per_scan_line + x;
        if (index >= config_.frame_buffer_size / FRAMEBUFFER_BYTES_PER_PIXEL)
            return;

        volatile auto* pixel = reinterpret_cast<volatile uint8_t*>(
            config_.frame_buffer_base + index * FRAMEBUFFER_BYTES_PER_PIXEL);
        const bool rgb = config_.pixel_format == FRAMEBUFFER_RGB;
        pixel[0] = rgb ? color.red : color.blue;
        pixel[1] = color.green;
        pixel[2] = rgb ? color.blue : color.red;
        pixel[3] = 0; // Reserved byte.
    }

    void FillRect(uint32_t x, uint32_t y, uint32_t width, uint32_t height,
                  Color color) const
    {
        if (x >= config_.horizontal_resolution || y >= config_.vertical_resolution)
            return;
        const uint32_t available_width = config_.horizontal_resolution - x;
        const uint32_t available_height = config_.vertical_resolution - y;
        if (width > available_width) width = available_width;
        if (height > available_height) height = available_height;
        for (uint32_t dy = 0; dy < height; ++dy)
            for (uint32_t dx = 0; dx < width; ++dx)
                WritePixel(x + dx, y + dy, color);
    }

    void DrawChar(uint32_t x, uint32_t y, char c, Color color) const
    {
        if (x >= config_.horizontal_resolution || y >= config_.vertical_resolution)
            return;
        const uint64_t glyph = Glyph(c);
        for (unsigned dy = 0; dy < kFontHeight && dy < config_.vertical_resolution - y; ++dy) {
            const uint8_t bits = GlyphRow(glyph, dy);
            for (unsigned dx = 0; dx < kFontWidth && dx < config_.horizontal_resolution - x; ++dx)
                if (bits & (0x80 >> dx))
                    WritePixel(x + dx, y + dy, color);
        }
    }

    void DrawString(uint32_t x, uint32_t y, const char* text, Color color) const
    {
        for (; *text && x < config_.horizontal_resolution; ++text) {
            DrawChar(x, y, *text, color);
            if (config_.horizontal_resolution - x <= kFontWidth) break;
            x += kFontWidth;
        }
    }

private:
    const FramebufferConfig& config_;
};
