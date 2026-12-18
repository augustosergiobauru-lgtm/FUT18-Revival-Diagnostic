# Source-only Nintendo Switch build; requires official devkitPro/libnx and Switch curl portlib.
.PHONY: all clean check
all: revival-diagnostic.nro

ifeq ($(strip $(DEVKITPRO)),)
$(error DEVKITPRO not set; install the official Switch development toolchain)
endif
DEVKITA64 ?= $(DEVKITPRO)/devkitA64
PORTLIBS := $(DEVKITPRO)/portlibs/switch
CC := $(DEVKITA64)/bin/aarch64-none-elf-gcc
ELF2NRO := $(DEVKITPRO)/tools/bin/elf2nro
NACPTOOL := $(DEVKITPRO)/tools/bin/nacptool
PKG_CONFIG ?= pkg-config
CURL_CFLAGS := $(shell PKG_CONFIG_PATH= PKG_CONFIG_LIBDIR="$(PORTLIBS)/lib/pkgconfig" $(PKG_CONFIG) --cflags libcurl)
CURL_LIBS := $(shell PKG_CONFIG_PATH= PKG_CONFIG_LIBDIR="$(PORTLIBS)/lib/pkgconfig" $(PKG_CONFIG) --static --libs libcurl)
CFLAGS := -std=gnu11 -O2 -Wall -Wextra -D__SWITCH__ -march=armv8-a+crc+crypto -mtune=cortex-a57 -mtp=soft -fPIE -ffunction-sections -fdata-sections
CFLAGS += -I$(DEVKITPRO)/libnx/include -I$(PORTLIBS)/include $(CURL_CFLAGS)
LDFLAGS := -specs=$(DEVKITPRO)/libnx/switch.specs -g -Wl,--gc-sections -L$(PORTLIBS)/lib -L$(DEVKITPRO)/libnx/lib
check:
	@test -x "$(CC)" && test -x "$(ELF2NRO)" && test -x "$(NACPTOOL)"
	@PKG_CONFIG_PATH= PKG_CONFIG_LIBDIR="$(PORTLIBS)/lib/pkgconfig" $(PKG_CONFIG) --exists libcurl

revival-diagnostic.elf: source/main.c | check
	$(CC) $(CFLAGS) $< -o $@ $(LDFLAGS) $(CURL_LIBS) -lnx
revival-diagnostic.nacp: | check
	$(NACPTOOL) --create "Revival Diagnostic" "Independent Lab" "0.2.0" $@
revival-diagnostic.nro: revival-diagnostic.elf revival-diagnostic.nacp
	$(ELF2NRO) $< $@ --nacp=revival-diagnostic.nacp
clean:
	rm -f revival-diagnostic.elf revival-diagnostic.nacp revival-diagnostic.nro
