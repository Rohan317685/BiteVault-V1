all : build

TARGET:=main
TARGET_MCU:=CH32V203
TARGET_MCU_PACKAGE:=CH32V203G6U6
ADDITIONAL_C_FILES:=ch32fun/extralibs/fsusb.c

include ch32fun/ch32fun/ch32fun.mk

flash : cv_flash
clean : cv_clean


