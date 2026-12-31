ifeq ($(strip $(DEVKITARM)),)
$(error "Please set DEVKITARM in your environment")
endif

GBALATRO_ROOT ?= ../..
MOD_NAME      := $(notdir $(CURDIR))
BUILD         := build
LIB_DIR       := lib
TARGET_LIB    := $(LIB_DIR)/libmod_$(MOD_NAME).a

CC            := $(DEVKITARM)/bin/arm-none-eabi-gcc
AS            := $(DEVKITARM)/bin/arm-none-eabi-as
AR            := $(DEVKITARM)/bin/arm-none-eabi-ar
GRIT          := $(DEVKITPRO)/tools/bin/grit

ARCH          := -mthumb -mthumb-interwork
INCLUDES      := -I$(DEVKITPRO)/libgba/include \
                 -I$(DEVKITPRO)/libtonc/include \
                 -I$(GBALATRO_ROOT)/include \
                 -I$(GBALATRO_ROOT)/include/game \
                 -I$(BUILD)

CFLAGS        := -g -O3 -Wall -Werror -std=gnu23 \
                 -mcpu=arm7tdmi -mtune=arm7tdmi \
                 -ffast-math -fomit-frame-pointer -funroll-loops \
                 -fms-extensions $(ARCH) $(INCLUDES)

ifeq ($(MGBA_LOGGING),1)
CFLAGS        += -DMGBA_LOGGING
endif

ASFLAGS       := -g $(ARCH)

CFILES        := $(wildcard *.c)
PNGFILES      := $(wildcard graphics/*.png)

GFX_HFILES    := $(patsubst graphics/%.png,$(BUILD)/%.h,$(PNGFILES))
GFX_SFILES    := $(patsubst graphics/%.png,$(BUILD)/%.s,$(PNGFILES))
GFX_OFILES    := $(patsubst graphics/%.png,$(BUILD)/%.o,$(PNGFILES))
C_OFILES      := $(patsubst %.c,$(BUILD)/%.o,$(CFILES))

.PHONY: all clean

all: $(TARGET_LIB)

$(TARGET_LIB): $(C_OFILES) $(GFX_OFILES) | $(LIB_DIR)
	@echo "Archiving $(notdir $@)"
	@rm -f $@
	@$(AR) rcs $@ $^

$(BUILD)/%.o: %.c $(GFX_HFILES) | $(BUILD)
	@echo "Compiling $(notdir $<)"
	@$(CC) $(CFLAGS) -MMD -MP -MF $(BUILD)/$*.d -c $< -o $@

$(BUILD)/%.o: $(BUILD)/%.s | $(BUILD)
	@echo "Assembling $(notdir $<)"
	@$(AS) $(ASFLAGS) $< -o $@

$(BUILD)/%.s $(BUILD)/%.h: graphics/%.png graphics/%.grit | $(BUILD)
	@echo "grit $(notdir $<)"
	@$(GRIT) $< -fts -o$(BUILD)/$*

$(BUILD) $(LIB_DIR):
	@mkdir -p $@

clean:
	@rm -rf $(BUILD) $(LIB_DIR)

.SECONDARY: $(GFX_SFILES) $(GFX_HFILES)

-include $(BUILD)/*.d
