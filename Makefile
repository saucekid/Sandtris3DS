#---------------------------------------------------------------------------------
# Sandtris for Nintendo 3DS. Build from devkitPro's shell:
#   C:\devkitPro\msys2\usr\bin\bash.exe -lc "cd /c/Projects/3ds/Sandtris/3ds && make"
#   make            sandtris.3dsx          make cia     sandtris.cia (needs makerom and bannertool)
#   make dev=1      sandtris-dev.3dsx, with the scripted self-test (source/selftest.cpp) that tools/shots.py uses
#   make assets     draw the art and synthesise the sound again (Python with numpy and Pillow, ffmpeg)
#   make test       the PC tests
# To build from nothing, delete the obj folder.
#---------------------------------------------------------------------------------
.SUFFIXES:
ifeq ($(strip $(DEVKITARM)),)
$(error "Please set DEVKITARM in your environment. export DEVKITARM=<path to>devkitARM")
endif
TOPDIR ?= $(CURDIR)
include $(DEVKITARM)/3ds_rules

dev		?=	0
# make dev=1 san=1: sandtris-san.3dsx, which writes every index out of range and every bad cast to log.txt (source/check.cpp)
san		?=	0
VERSION		:=	1.3.1
# the online server for everybody, a host name (server/cloudflare). Empty: each player has to set one in Options
SERVER		?=	sandtris.jsiv.workers.dev
# where the note about the newest version lies (docs/updates.md). UPDATE= leaves it empty: the game never asks
UPDATE		?=	$(if $(filter 1,$(dev)),,https://github.com/saucekid/Sandtris3DS/releases/latest/download/sandtris.txt)
TARGET		:=	$(if $(filter 1,$(san)),sandtris-san,$(if $(filter 1,$(dev)),sandtris-dev,sandtris))
BUILD		:=	obj/$(if $(filter 1,$(san)),san,$(if $(filter 1,$(dev)),dev,release))
SOURCES		:=	source core
SHADERS		:=	shaders
ROMFS		:=	romfs
APP_TITLE	:=	Sandtris
APP_DESCRIPTION	:=	Fill the pool with sand
APP_AUTHOR	:=	Sandtris contributors
# the first Python that has numpy; devkitPro's shell on Windows knows neither where it is nor where its packages are
export APPDATA	?=	$(patsubst %/Python,%,$(firstword $(wildcard /c/Users/*/AppData/Roaming/Python)))
PYTHON		?=	$(or $(shell for p in python3 python /c/Python3*/python.exe /c/Users/*/AppData/Local/Programs/Python/*/python.exe; do \
		APPDATA='$(APPDATA)' $$p -c 'import numpy' 2>/dev/null && echo $$p && break; done),python)
MAKEROM		?=	$(or $(wildcard /c/Users/*/AppData/Local/Programs/makerom/makerom.exe),makerom)
BANNERTOOL	?=	$(or $(wildcard /c/Users/*/AppData/Local/Programs/bannertool/bannertool.exe),bannertool)

comma	:=	,
ARCH	:=	-march=armv6k -mtune=mpcore -mfloat-abi=hard -mtp=soft
CFLAGS	:=	-g -Wall -Wextra -Wno-unused-parameter -O2 -ffast-math -mword-relocations -ffunction-sections -fdata-sections $(ARCH) \
		$(INCLUDE) -D__3DS__ -DVERSION='"$(VERSION)"' -DUPDATE_URL='"$(UPDATE)"' -DSERVER_HOST='"$(SERVER)"' $(if $(filter 1,$(dev)),-DSELFTEST,) \
		$(if $(filter 1,$(san)),-DCHECKED -D_GLIBCXX_ASSERTIONS -fsanitize=bounds$(comma)alignment$(comma)null$(comma)integer-divide-by-zero$(comma)float-cast-overflow$(comma)shift-exponent,)
CXXFLAGS	:= $(CFLAGS) -fno-rtti -fno-exceptions -std=gnu++20 -Wno-psabi
ASFLAGS	:=	-g $(ARCH)
LDFLAGS	=	-specs=3dsx.specs -g $(ARCH) -Wl,-Map,$(notdir $*.map) -Wl,--gc-sections -Wl,--wrap=poll
LIBS	:= -lcurl -lmbedtls -lmbedx509 -lmbedcrypto -lz -lcitro2d -lcitro3d -lctru -lm
LIBDIRS	:= $(CTRULIB) $(PORTLIBS)

ifneq ($(INNER),1)

export OUTPUT	:=	$(CURDIR)/$(TARGET)
export TOPDIR	:=	$(CURDIR)
export VPATH	:=	$(foreach d,$(SOURCES) $(SHADERS),$(CURDIR)/$(d))
export DEPSDIR	:=	$(CURDIR)/$(BUILD)
CPPFILES	:=	$(foreach d,$(SOURCES),$(notdir $(wildcard $(d)/*.cpp)))
PICAFILES	:=	$(notdir $(wildcard $(SHADERS)/*.v.pica))
export LD	:=	$(CXX)
export OFILES_SOURCES :=	$(CPPFILES:.cpp=.o)
export OFILES	:=	$(PICAFILES:.v.pica=.shbin.o) $(OFILES_SOURCES)
export HFILES	:=	$(PICAFILES:.v.pica=_shbin.h)
export INCLUDE	:=	-I$(CURDIR)/core -I$(CURDIR)/source $(foreach d,$(LIBDIRS),-I$(d)/include) -I$(CURDIR)/$(BUILD)
export LIBPATHS	:=	$(foreach d,$(LIBDIRS),-L$(d)/lib)
export _3DSXDEPS :=	$(OUTPUT).smdh
export APP_ICON	:=	$(if $(wildcard meta/icon.png),$(CURDIR)/meta/icon.png,$(CTRULIB)/default_icon.png)
export _3DSXFLAGS +=	--smdh=$(CURDIR)/$(TARGET).smdh --romfs=$(CURDIR)/$(ROMFS)

.PHONY: all cia assets test
all:
	@mkdir -p $(BUILD)
	@(for f in sfx.bin menu.ima day.ima evening.ima night.ima versus.ima; do [ -s $(ROMFS)/$$f ] || exit 1; done; [ ! tools/sound.py -nt $(ROMFS)/sfx.bin ]) || $(PYTHON) tools/sound.py || exit 1    # not kept in git: 30 MB that a script writes in half a minute
	@if [ -f $(TARGET).3dsx ] && [ -n "$$(find $(ROMFS) -type f -newer $(TARGET).3dsx -print -quit)" ]; then touch $(TARGET).elf; fi
	@$(MAKE) --no-print-directory -j8 -C $(BUILD) -f $(CURDIR)/Makefile INNER=1
assets:
	@$(PYTHON) tools/art.py & $(PYTHON) tools/sound.py & wait
	@$(PYTHON) tools/meta.py
# The HOME Menu's logo is the 3D model of tools/collapse3d.py, meta/banner.cgfx: from 1.2.8 the smaller one, with the colouring of 1.2.5's,
# which ran on a console. Those of 1.2.0 and of 1.2.6 and 1.2.7 crashed the HOME Menu. BANNER3D=0: the flat picture meta/banner.png.
BANNER3D	?=	1
CIA		?=	$(TARGET).cia
# Another logo to try: BANNER=file.cgfx, with a TITLE and an ID of its own so it installs beside the game
BANNER		?=	meta/banner.cgfx
TITLE		?=	Sandtris
ID		?=	0xB5A2D
# the version of the install file, so that it counts up: 1.2.8 is 12.0.8 for the console, as makerom always writes 0 in the middle
TITLEVER	:=	$(shell echo $(VERSION) | awk -F. '{ print ($$1 * 10 + $$2) * 1024 + $$3 }')
cia: all
	@mkdir -p obj
	@$(BANNERTOOL) makebanner $(if $(filter 0,$(BANNER3D)),-i meta/banner.png,-ci $(BANNER)) -a meta/banner.wav -o obj/banner.bnr >/dev/null
	@$(MAKEROM) -f cia -o $(CIA) -elf $(TARGET).elf -rsf meta/sandtris.rsf -icon $(TARGET).smdh -banner obj/banner.bnr \
		-exefslogo -target t -DAPP_TITLE="$(TITLE)" -DAPP_PRODUCT_CODE=CTR-H-SNDT -DAPP_UNIQUE_ID=$(ID) -ver $(TITLEVER)
	@echo built $(CIA)
test:
	@sh tests/run.sh
	@cd server && $(PYTHON) -m unittest -q test_relay

else

$(OUTPUT).3dsx	:	$(OUTPUT).elf $(_3DSXDEPS)
$(OFILES_SOURCES) :	$(HFILES)
$(OUTPUT).elf	:	$(OFILES)
.PRECIOUS	:	%.shbin
%.shbin.o %_shbin.h : %.shbin
	$(SILENTMSG) $(notdir $<)
	$(bin2o)
-include $(DEPSDIR)/*.d

endif
