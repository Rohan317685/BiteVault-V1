all: build
TARGET:=bitevault
TARGET_MCU:=CH32V203
TARGET_MCU_PACKAGE:=CH32V203G6U6
CH32FUN:=../ch32fun/ch32fun
EXTRA_CFLAGS:=-I../src
ADDITIONAL_C_FILES:=transport.c ../src/u2f.c ../ch32fun/extralibs/fsusb.c
include $(CH32FUN)/ch32fun.mk
clean: cv_clean
