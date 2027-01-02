.SUFFIXES:

ifeq ($(strip $(DEVKITARM)),)
$(error "Please set DEVKITARM in your environment. export DEVKITARM=<path to>devkitARM")
endif

TOPDIR 		?= 	$(CURDIR)
include $(DEVKITARM)/3ds_rules

CTRPFLIB	?=	$(DEVKITPRO)/libctrpf

# 名前は <名前>.plgInfo から決まる（new3gx.py が menu.json から作る）
PLGINFO 	:= 	$(notdir $(firstword $(wildcard $(TOPDIR)/*.plgInfo)))
TARGET		:= 	$(basename $(PLGINFO))

BUILD		:= 	Build
INCLUDES	:= 	Includes Sources/editor Sources/debug
SOURCES 	:= 	Sources Sources/editor Sources/debug ctrpf/source

VERSION		?= 	$(shell git describe --tags --always 2>/dev/null)
COMMIT		:= 	$(shell git rev-parse --short HEAD 2>/dev/null)

ifeq ($(strip $(COMMIT)),)
	COMMIT	:=  0
endif
ifeq ($(strip $(VERSION)),)
	VERSION	:=  dev
endif

#---------------------------------------------------------------------------------
# options for code generation
#---------------------------------------------------------------------------------
ARCH		:=	-march=armv6k -mtune=mpcore -mfloat-abi=hard -mtp=soft

CFLAGS		:=	$(ARCH) -Os -mword-relocations \
				-fomit-frame-pointer -ffunction-sections -fno-strict-aliasing \
				-Wall -Wextra -Wno-unused -DCOMMIT_HASH="0x$(COMMIT)" -DPLUGIN_VERSION=\"$(VERSION)\"

CFLAGS		+=	$(INCLUDE) -D__3DS__

CXXFLAGS	:= $(CFLAGS) -fno-rtti -fno-exceptions -std=gnu++20 -Wno-psabi

ASFLAGS		:=	$(ARCH)
LDFLAGS		:= -T $(TOPDIR)/3gx.ld $(ARCH) -Os -Wl,--gc-sections,--strip-discarded,--strip-debug,--wrap=fontGlyphIndexFromCodePoint,-Map,$(OUTPUT).map

# ctrpf/source/ の FastDraw.cpp と LoadHotkeys.cpp に、代わりがある関数。CTRPF の方を「弱い」印にした写しを Build に作って、それとつなぐ
FASTDRAW	:=	_ZN18CTRPluginFramework8Renderer9DrawRect2ERKNS_4RectIiEERKNS_5ColorES7_ \
				_ZN18CTRPluginFramework8Renderer8DrawLineEiiiRKNS_5ColorEi \
				_ZN18CTRPluginFramework8Renderer9DrawGlyphEPNS_10ScreenImplEPNS_5GlyphEiiNS_5ColorEm \
				_ZN18CTRPluginFramework8Renderer9DrawGlyphEPNS_10ScreenImplEPNS_5GlyphEiiRfNS_5ColorEm \
				_ZN18CTRPluginFramework4Font10CacheGlyphEm \
				_ZN18CTRPluginFramework14PluginMenuImpl19LoadHotkeysFromFileERKNS_11Preferences9HeaderV11ERNS_4FileE

# lib/ に置いた物も使う（libcurl は updater.bin 用なので除く）
LIBS		:= $(patsubst lib%.a,-l%,$(filter-out libcurl.a,$(notdir $(wildcard $(TOPDIR)/lib/*.a)))) -lctrpf -lctru -lm
LIBDIRS		:= 	$(CTRPFLIB) $(CTRULIB) $(TOPDIR) $(PORTLIBS)

#---------------------------------------------------------------------------------
# no real need to edit anything past this point unless you need to add additional
# rules for different file extensions
#---------------------------------------------------------------------------------
ifneq ($(BUILD),$(notdir $(CURDIR)))
#---------------------------------------------------------------------------------

export OUTPUT	:=	$(CURDIR)/$(TARGET)
export TOPDIR	:=	$(CURDIR)
export VPATH	:=	$(foreach dir,$(SOURCES),$(CURDIR)/$(dir)) \
					$(foreach dir,$(DATA),$(CURDIR)/$(dir))

export DEPSDIR	:=	$(CURDIR)/$(BUILD)

CFILES			:=	$(foreach dir,$(SOURCES),$(notdir $(wildcard $(dir)/*.c)))
CPPFILES		:=	$(foreach dir,$(SOURCES),$(notdir $(wildcard $(dir)/*.cpp)))
SFILES			:=	$(foreach dir,$(SOURCES),$(notdir $(wildcard $(dir)/*.s)))

export LD 		:= 	$(CXX)
export OFILES	:=	$(CPPFILES:.cpp=.o) $(CFILES:.c=.o) $(SFILES:.s=.o)
export INCLUDE	:=	$(foreach dir,$(INCLUDES),-I $(CURDIR)/$(dir) ) \
					$(foreach dir,$(LIBDIRS),-I $(dir)/include) \
					$(foreach dir,$(LIBDIRS),-I $(dir)/include/freetype2) \
					-I $(CURDIR)/$(BUILD) \
					-I $(CURDIR)/ctrpf/include \

export LIBPATHS	:=	-L $(CURDIR)/$(BUILD) $(foreach dir,$(LIBDIRS),-L $(dir)/lib)

.PHONY: $(BUILD) clean all re send

#---------------------------------------------------------------------------------
all: $(BUILD)

$(BUILD):
	@[ -d $@ ] || mkdir -p $@
	@$(MAKE) --no-print-directory -C $(BUILD) -f $(CURDIR)/Makefile

#---------------------------------------------------------------------------------
clean:
	@echo clean ... 
	@rm -fr $(BUILD) $(OUTPUT).3gx $(OUTPUT).elf

re: clean all

#---------------------------------------------------------------------------------

else

DEPENDS	:=	$(OFILES:.o=.d)

#---------------------------------------------------------------------------------
# main targets
#---------------------------------------------------------------------------------
$(OUTPUT).3gx : $(OFILES)
$(OUTPUT).elf : libctrpf.a

libctrpf.a : $(CTRPFLIB)/lib/libctrpf.a $(TOPDIR)/Makefile
	@$(OBJCOPY) $(addprefix --weaken-symbol=,$(FASTDRAW)) $< $@

#---------------------------------------------------------------------------------
# you need a rule like this for each extension you use as binary data
#---------------------------------------------------------------------------------
%.bin.o	:	%.bin
#---------------------------------------------------------------------------------
	@echo $(notdir $<)
	@$(bin2o)

#---------------------------------------------------------------------------------
# .PRECIOUS: %.elf
%.3gx: %.elf
#---------------------------------------------------------------------------------
	@echo creating $(notdir $@)
	@3gxtool -s -d $(word 1, $^) $(TOPDIR)/$(PLGINFO) $@

-include $(DEPENDS)

#---------------------------------------------------------------------------------
endif
