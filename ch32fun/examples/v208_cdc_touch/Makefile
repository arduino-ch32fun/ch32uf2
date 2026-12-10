TARGET := v208_cdc_touch
TARGET_MCU := CH32V208
TARGET_MCU_PACKAGE := CH32V208WBU6

CH32FUN ?= ../../../../ch32fun/ch32fun
USB_PORT ?= fs

ifeq ($(USB_PORT),fs)
ADDITIONAL_C_FILES := $(CH32FUN)/../extralibs/fsusb.c
CDC_CONFIG := $(CH32FUN)/../examples_usb/USBFS/usbfs_cdc_tty/usb_config.h
else ifeq ($(USB_PORT),fsdev)
ADDITIONAL_C_FILES := $(CH32FUN)/../extralibs/usbd.c
CDC_CONFIG := $(CH32FUN)/../examples_usb/USBD/usbd_cdc_tty/usb_config.h
EXTRA_CFLAGS += -DCH32UF2_EXAMPLE_FSDEV
else
$(error USB_PORT must be fs or fsdev)
endif

EXTRA_CFLAGS += '-DCH32UF2_EXAMPLE_USB_CONFIG="$(abspath $(CDC_CONFIG))"'

include ../example.mk
