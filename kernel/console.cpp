#include "console.hpp"

void Console::Initialize(const FramebufferConfig& config, Color foreground, Color background)
{
    config_ = config;
    foreground_ = foreground;
    background_ = background;
    columns_ = config.horizontal_resolution / kFontWidth;
    rows_ = config.vertical_resolution / kFontHeight;
    if (columns_ > kMaxColumns) columns_ = kMaxColumns;
    if (rows_ > kMaxRows) rows_ = kMaxRows;
    Clear();
}

void Console::Clear()
{
    for (unsigned row = 0; row < rows_; ++row)
        for (unsigned column = 0; column < columns_; ++column)
            cells_[row][column] = ' ';

    PixelWriter{config_}.FillRect(0, 0, columns_ * kFontWidth,
                                 rows_ * kFontHeight, background_);
    cursor_row_ = 0;
    cursor_column_ = 0;
}

void Console::PutChar(char c)
{
    if (rows_ == 0 || columns_ == 0) return;
    if (c == '\n') {
        NewLine();
        return;
    }
    if (c < ' ' || c > '~') c = '?';

    cells_[cursor_row_][cursor_column_] = c;
    PixelWriter{config_}.DrawChar(cursor_column_ * kFontWidth,
                                 cursor_row_ * kFontHeight, c, foreground_);
    if (++cursor_column_ == columns_) NewLine();
}

void Console::PutString(const char* text)
{
    for (; *text; ++text)
        PutChar(*text);
}

void Console::NewLine()
{
    if (rows_ == 0 || columns_ == 0) return;
    cursor_column_ = 0;
    if (cursor_row_ + 1 == rows_) {
        Scroll();
    } else {
        ++cursor_row_;
    }
}

void Console::Scroll()
{
    for (unsigned row = 1; row < rows_; ++row)
        for (unsigned column = 0; column < columns_; ++column)
            cells_[row - 1][column] = cells_[row][column];

    for (unsigned column = 0; column < columns_; ++column)
        cells_[rows_ - 1][column] = ' ';

    const PixelWriter writer{config_};
    writer.FillRect(0, 0, columns_ * kFontWidth, rows_ * kFontHeight, background_);
    for (unsigned row = 0; row + 1 < rows_; ++row)
        for (unsigned column = 0; column < columns_; ++column)
            if (const char c = cells_[row][column]; c != ' ')
                writer.DrawChar(column * kFontWidth, row * kFontHeight, c, foreground_);
}
