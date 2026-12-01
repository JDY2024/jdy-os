#pragma once

class Console;

void InitializePrintk(Console& console);

// Unsupported ASCII directives and trailing '%' or '%ll' are emitted literally.
void printk(const char* format, ...);
