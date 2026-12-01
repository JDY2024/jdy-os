#pragma once

#include "pixel_writer.hpp"

class Console {
public:
    static constexpr unsigned kMaxColumns = 256;
    static constexpr unsigned kMaxRows = 144;

    void Initialize(const FramebufferConfig& config, Color foreground, Color background);
    void PutChar(char c);
    void PutString(const char* text);
    void NewLine();
    void Clear();

private:
    void Scroll();

    FramebufferConfig config_;
    Color foreground_;
    Color background_;
    unsigned rows_;
    unsigned columns_;
    unsigned cursor_row_;
    unsigned cursor_column_;
    char cells_[kMaxRows][kMaxColumns];
};
