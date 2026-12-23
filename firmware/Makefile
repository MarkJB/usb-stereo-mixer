# Build with ch32fun (https://github.com/cnlohr/ch32fun).
# Clone ch32fun next to this folder, or set CH32FUN to its ch32fun/ subfolder.
all : build

TARGET:=mixer
TARGET_MCU?=CH32X035
TARGET_MCU_PACKAGE?=CH32X035G8U6
CH32FUN?=../ch32fun/ch32fun
include $(CH32FUN)/ch32fun.mk

flash : cv_flash
clean : cv_clean
