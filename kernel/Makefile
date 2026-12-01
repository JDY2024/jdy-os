CXX := clang++
LD := ld.lld

BUILD := ../build
SOURCES := main.cpp console.cpp printk.cpp
OBJECTS := $(SOURCES:%.cpp=$(BUILD)/kernel-%.o)
DEPFILES := $(OBJECTS:.o=.d)
TARGET := $(BUILD)/kernel.elf

CXXFLAGS := \
    --target=x86_64-unknown-none-elf \
    -std=c++20 -O0 -g \
    -I../include \
    -ffreestanding \
    -fno-exceptions -fno-rtti \
    -fno-stack-protector \
    -fno-pic -fno-pie \
    -mno-red-zone -mgeneral-regs-only \
    -fno-unwind-tables -fno-asynchronous-unwind-tables \
    -Wall -Wextra

LDFLAGS := \
    -m elf_x86_64 \
    -static --no-dynamic-linker \
    -z max-page-size=0x1000 \
    -T linker.ld

.PHONY: all clean

all: $(TARGET)

$(BUILD)/kernel-%.o: %.cpp Makefile | $(BUILD)
	$(CXX) $(CXXFLAGS) -MMD -MP -c $< -o $@

$(TARGET): $(OBJECTS) linker.ld Makefile
	$(LD) $(LDFLAGS) -o $@ $(OBJECTS)

$(BUILD):
	mkdir -p $@

clean:
	rm -f $(OBJECTS) $(DEPFILES) $(TARGET)

-include $(DEPFILES)
