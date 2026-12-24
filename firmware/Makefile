all: build

TARGET := bitevault
TARGET_MCU := CH32V203
TARGET_MCU_PACKAGE := CH32V203G6U6
CH32FUN := ch32fun/ch32fun
CAL := cryptoauthlib/lib
EXTRA_CFLAGS := -Isrc -I$(CAL) -fno-strict-aliasing
CAL_SRC := atca_debug atca_basic atca_device atca_iface atca_helpers atca_utils_sizes cal_buffer hal/atca_hal
COMMANDS := basic command execution packet counter genkey info nonce random read sha sign write
ADDITIONAL_C_FILES := ch32fun/extralibs/fsusb.c $(wildcard src/*.c) \
    $(addprefix $(CAL)/,$(addsuffix .c,$(CAL_SRC))) \
    $(addprefix $(CAL)/calib/calib_,$(addsuffix .c,$(COMMANDS)))
EXTRA_ELF_DEPENDENCIES := $(wildcard src/*.h) funconfig.h usb_config.h atca_config.h

include $(CH32FUN)/ch32fun.mk
clean: cv_clean
flash: cv_flash
