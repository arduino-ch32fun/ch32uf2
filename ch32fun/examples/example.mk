.DEFAULT_GOAL := build

CH32FUN ?= ../../../../ch32fun/ch32fun
EXTRA_CFLAGS += -I../..
override GENERATED_LD_FILE := $(TARGET).ld

include $(CH32FUN)/ch32fun.mk

.PHONY: flash clean
flash: cv_flash
clean: cv_clean
