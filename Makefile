#---------------------------------------------------------------------------------
.SUFFIXES:
#---------------------------------------------------------------------------------

ifeq ($(strip $(DEVKITARM)),)
$(error "Please set DEVKITARM in your environment. export DEVKITARM=<path to>devkitARM")
endif

ROOT_DIR := $(patsubst %/,%,$(dir $(abspath $(firstword $(MAKEFILE_LIST)))))

include $(DEVKITARM)/gba_rules

#---------------------------------------------------------------------------------
# Modding support: static libraries (.a) auto-discovered from mods/*/
#   MODS=              (default) build pure vanilla ROM (no mods linked)
#   MODS=all           build & link every mod found under mods/*/
#   MODS=mod_a,mod_b   build & link specific mods (comma- or space-separated)
#---------------------------------------------------------------------------------
MODS ?=
MOD_COMMA := ,

DISCOVERED_SRC_MODS := $(patsubst $(ROOT_DIR)/mods/%/Makefile,%,$(wildcard $(ROOT_DIR)/mods/*/Makefile))
DISCOVERED_PREBUILT_MODS := $(patsubst $(ROOT_DIR)/mods/%/lib/,%,$(dir $(wildcard $(ROOT_DIR)/mods/*/lib/libmod_*.a)))
ALL_AVAILABLE_MODS := $(sort $(DISCOVERED_SRC_MODS) $(DISCOVERED_PREBUILT_MODS))

ifeq ($(strip $(MODS)),)
	SELECTED_MODS :=
else ifeq ($(strip $(MODS)),all)
	SELECTED_MODS := $(ALL_AVAILABLE_MODS)
else
	SELECTED_MODS := $(subst $(MOD_COMMA), ,$(strip $(MODS)))
endif

$(foreach m,$(SELECTED_MODS),$(if $(or $(wildcard $(ROOT_DIR)/mods/$(m)/Makefile),$(wildcard $(ROOT_DIR)/mods/$(m)/lib/libmod_$(m).a)),,$(error Mod '$(m)' not found under mods/$(m)/)))

MOD_LIBS := $(foreach m,$(SELECTED_MODS),$(ROOT_DIR)/mods/$(m)/lib/libmod_$(m).a)

#---------------------------------------------------------------------------------
# the LIBGBA path is defined in gba_rules, but we have to define LIBTONC ourselves
#---------------------------------------------------------------------------------
LIBTONC := $(DEVKITPRO)/libtonc

#---------------------------------------------------------------------------------
# TARGET is the name of the output
# BUILD is the directory where object files & intermediate files will be placed
# SOURCES is a list of directories containing source code
# INCLUDES is a list of directories containing extra header files
# DATA is a list of directories containing binary data
# GRAPHICS is a list of directories containing files to be processed by grit
#
# All directories are specified relative to the project directory where
# the makefile is found
#
#---------------------------------------------------------------------------------
TARGET         := $(notdir $(CURDIR))
BUILD          := build
SOURCES	       := source source/game
INCLUDES       := include include/game
DATA           :=
MUSIC          := audio
GRAPHICS       := graphics
FONT           := font

#---------------------------------------------------------------------------------
# options for code generation
#---------------------------------------------------------------------------------
ARCH	:=	-mthumb -mthumb-interwork

GIT_DIRTY := $(shell git diff-index --quiet HEAD -- || echo "-dirty")
GIT_HASH := $(shell git rev-parse --short HEAD || echo "undef")
GIT_C_FLAGS := -DGIT_HASH=\"$(GIT_HASH)\" -DGIT_DIRTY=\"$(GIT_DIRTY)\"

CFLAGS	:= -g -O3 -Wall -Werror -std=gnu23 \
        -mcpu=arm7tdmi -mtune=arm7tdmi \
        -ffast-math -fomit-frame-pointer -funroll-loops \
		-fms-extensions \
        $(ARCH)

CFLAGS  += $(GIT_C_FLAGS)

CFLAGS	+=	$(INCLUDE)

ifeq ($(MGBA_LOGGING),1)
CFLAGS += -DMGBA_LOGGING
endif

CXXFLAGS	:=	$(CFLAGS) -fno-rtti -fno-exceptions

ASFLAGS	:=	-g $(ARCH)
LDFLAGS	=	-g $(ARCH) -B$(ROOT_DIR)/ -Wl,-Map,$(notdir $*.map),--undefined=gbalatro_version

#---------------------------------------------------------------------------------
# any extra libraries we wish to link with the project
#---------------------------------------------------------------------------------
LIBS	:= -lmm -ltonc
ifneq ($(strip $(MOD_LIBS)),)
LIBS	:= -Wl,--whole-archive $(MOD_LIBS) -Wl,--no-whole-archive $(LIBS)
endif


#---------------------------------------------------------------------------------
# list of directories containing libraries, this must be the top level containing
# include and lib.
# the LIBGBA path should remain in this list if you want to use maxmod
#---------------------------------------------------------------------------------
LIBDIRS	:=	$(LIBGBA) $(LIBTONC)

#---------------------------------------------------------------------------------
# no real need to edit anything past this point unless you need to add additional
# rules for different file extensions
#---------------------------------------------------------------------------------


ifneq ($(BUILD),$(notdir $(CURDIR)))
#---------------------------------------------------------------------------------

export OUTPUT	:=	$(CURDIR)/$(BUILD)/$(TARGET)

export VPATH	:=	$(foreach dir,$(SOURCES),$(CURDIR)/$(dir)) \
			$(foreach dir,$(DATA),$(CURDIR)/$(dir)) \
			$(foreach dir,$(GRAPHICS),$(CURDIR)/$(dir)) \
			$(foreach dir,$(FONT),$(CURDIR)/$(dir)) \

export DEPSDIR	:=	$(CURDIR)/$(BUILD)

CFILES		:=	$(foreach dir,$(SOURCES),$(notdir $(wildcard $(dir)/*.c)))
CPPFILES	:=	$(foreach dir,$(SOURCES),$(notdir $(wildcard $(dir)/*.cpp)))
SFILES		:=	$(foreach dir,$(SOURCES),$(notdir $(wildcard $(dir)/*.s)))
PNGFILES	:=	$(foreach dir,$(GRAPHICS),$(notdir $(wildcard $(dir)/*.png)))
FONTFILES	:=	$(foreach dir,$(FONT),$(notdir $(wildcard $(dir)/*.png)))
BINFILES	:=	$(foreach dir,$(DATA),$(notdir $(wildcard $(dir)/*.*)))

ifneq ($(strip $(MUSIC)),)
	export AUDIOFILES	:=	$(foreach dir,$(notdir $(wildcard $(MUSIC)/*.*)),$(CURDIR)/$(MUSIC)/$(dir))
	BINFILES += soundbank.bin
endif

#---------------------------------------------------------------------------------
# use CXX for linking C++ projects, CC for standard C
#---------------------------------------------------------------------------------
ifeq ($(strip $(CPPFILES)),)
#---------------------------------------------------------------------------------
	export LD	:=	$(CC)
#---------------------------------------------------------------------------------
else
#---------------------------------------------------------------------------------
	export LD	:=	$(CXX)
#---------------------------------------------------------------------------------
endif
#---------------------------------------------------------------------------------

export OFILES_BIN := $(addsuffix .o,$(BINFILES))

export OFILES_SOURCES := $(CPPFILES:.cpp=.o) $(CFILES:.c=.o) $(SFILES:.s=.o)

export OFILES_GRAPHICS := $(PNGFILES:.png=.o)

export OFILES_FONT := $(FONTFILES:.png=.o)

export OFILES := $(OFILES_BIN) $(OFILES_SOURCES) $(OFILES_GRAPHICS) $(OFILES_FONT)

export HFILES := $(addsuffix .h,$(subst .,_,$(BINFILES))) $(PNGFILES:.png=.h)

export INCLUDE	:=	$(foreach dir,$(INCLUDES),-iquote $(CURDIR)/$(dir)) \
					$(foreach dir,$(LIBDIRS),-I$(dir)/include) \
					-I$(CURDIR)/$(BUILD)

export LIBPATHS	:=	$(foreach dir,$(LIBDIRS),-L$(dir)/lib)

MOD_BUILD_TARGETS := $(addprefix build-mod-,$(SELECTED_MODS))
MOD_CLEAN_TARGETS := $(addprefix clean-mod-,$(DISCOVERED_SRC_MODS))

.PHONY: all $(BUILD) $(MOD_BUILD_TARGETS) $(MOD_CLEAN_TARGETS) build-mods clean clean-mods

#---------------------------------------------------------------------------------
all: $(BUILD)

#---------------------------------------------------------------------------------
$(BUILD): build/gbalatro_sys8.s build-mods
	@[ -d $@ ] || mkdir -p $@
	@printf '%s\n' "$(SELECTED_MODS)" > $@/mods.stamp.tmp
	@if ! cmp -s $@/mods.stamp.tmp $@/mods.stamp 2>/dev/null; then \
		mv $@/mods.stamp.tmp $@/mods.stamp; \
	else \
		rm -f $@/mods.stamp.tmp; \
	fi
	@$(MAKE) --no-print-directory -C $(BUILD) -f $(CURDIR)/Makefile
	@echo "$(GIT_HASH)$(GIT_DIRTY)" > $@/githash.txt

#---------------------------------------------------------------------------------
$(MOD_BUILD_TARGETS): build-mod-%:
	@if [ -f "$(ROOT_DIR)/mods/$*/Makefile" ]; then \
		echo "Building mod: $*"; \
		$(MAKE) --no-print-directory -C "$(ROOT_DIR)/mods/$*" GBALATRO_ROOT="$(ROOT_DIR)" MGBA_LOGGING="$(MGBA_LOGGING)"; \
	fi

build-mods: $(MOD_BUILD_TARGETS)

#---------------------------------------------------------------------------------
build/%.s: $(FONT)/%.png
	@echo Building font
	@mkdir -p $(BUILD)
	@python3 scripts/generate_font.py -i $< -o $@

#---------------------------------------------------------------------------------
$(MOD_CLEAN_TARGETS): clean-mod-%:
	@$(MAKE) --no-print-directory -C "$(ROOT_DIR)/mods/$*" GBALATRO_ROOT="$(ROOT_DIR)" clean

clean-mods: $(MOD_CLEAN_TARGETS)

clean: clean-mods
	@echo clean ...
	@rm -fr $(BUILD) $(TARGET).elf $(TARGET).gba

else

#---------------------------------------------------------------------------------
# main targets
#---------------------------------------------------------------------------------

$(OUTPUT).gba	:	$(OUTPUT).elf

$(OUTPUT).elf	:	$(OFILES) $(MOD_LIBS) mods.stamp $(ROOT_DIR)/gba_cart.ld

$(OFILES_SOURCES) : $(HFILES)

#---------------------------------------------------------------------------------
# The bin2o rule should be copied and modified
# for each extension used in the data directories
#---------------------------------------------------------------------------------

#---------------------------------------------------------------------------------
# rule to build soundbank from music files
#---------------------------------------------------------------------------------
soundbank.bin soundbank.h : $(AUDIOFILES)
#---------------------------------------------------------------------------------
	@mmutil $^ -osoundbank.bin -hsoundbank.h

#---------------------------------------------------------------------------------
# This rule links in binary data with the .bin extension
#---------------------------------------------------------------------------------
%.bin.o	%_bin.h :	%.bin
#---------------------------------------------------------------------------------
	@echo $(notdir $<)
	@$(bin2o)

#---------------------------------------------------------------------------------
# This rule creates assembly source files using grit
# grit takes an image file and a .grit describing how the file is to be processed
# add additional rules like this for each image extension
# you use in the graphics folders
#---------------------------------------------------------------------------------
%.s %.h: %.png %.grit
#---------------------------------------------------------------------------------
	@echo "grit $(notdir $<)"
	@grit $< -fts -o$*

# make likes to delete intermediate files. This prevents it from deleting the
# files generated by grit after building the GBA ROM.
.SECONDARY:

-include $(DEPSDIR)/*.d
#---------------------------------------------------------------------------------------
endif
#---------------------------------------------------------------------------------------
