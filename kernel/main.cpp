#include "console.hpp"
#include "printk.hpp"

static constinit Console console{};

[[noreturn]] static void Halt()
{
    for (;;) {
        asm volatile("cli; hlt");
    }
}

extern "C" [[noreturn]] void __attribute__((sysv_abi))
KernelMain(const FramebufferConfig* config)
{
    console.Initialize(*config, {235, 242, 255}, {16, 24, 40});
    InitializePrintk(console);
    printk("JDY-OS\n");
    printk("================================\n");
    printk("Kernel started successfully.\n");
    printk("Framebuffer: %ux%u\n",
           config->horizontal_resolution, config->vertical_resolution);
    printk("Stride: %u\n", config->pixels_per_scan_line);
    printk("Framebuffer address: %p\n",
           reinterpret_cast<void*>(config->frame_buffer_base));
    printk("Console initialized.\n");
    printk("Number: %d\n", 12345);
    printk("Hex: 0x%x\n", 0x1234abcdu);
    printk("================================\n");
    Halt();
}
