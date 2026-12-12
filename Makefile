.DEFAULT_GOAL := all

CH32FUN ?= ../ch32fun/ch32fun
BUILD_DIR ?= .make
WORK_DIR ?= $(BUILD_DIR)/.work
compiler_prefixes := riscv64-unknown-elf riscv64-none-elf riscv32-unknown-elf riscv-none-elf riscv64-linux-gnu riscv64-elf
PREFIX ?= $(or $(firstword $(foreach prefix,$(compiler_prefixes),$(if $(shell command -v $(prefix)-gcc),$(prefix)))),riscv64-elf)
CROSS_COMPILE ?= $(PREFIX)-
CROSS_COMPILE := $(CROSS_COMPILE)
CC := $(CROSS_COMPILE)gcc
OBJCOPY := $(CROSS_COMPILE)objcopy
SIZE := $(CROSS_COMPILE)size
CH32UF2_V467_USB_SPEED ?= hs
CH32UF2_V467_HSE ?= 25000000

.PHONY: all clean list list-package-targets
.DELETE_ON_ERROR:

ifneq ($(MAKECMDGOALS),clean)

ifeq ($(filter $(CH32UF2_V467_USB_SPEED),fs hs),)
$(error CH32UF2_V467_USB_SPEED must be fs or hs)
endif

comma := ,
define target_config
TARGETS += $(1)
$(1)_chip := $(2)
$(1)_flags := '-DCH32UF2_PACKAGE="$(2)"' -DCH32UF2_FLASH_SIZE=$(3) -DCH32UF2_RAM_SIZE=$(4) $(if $(filter 1,$(7)),-DCH32UF2_VARIABLE_MEMORY=1)
$(1)_ram := $(4)
$(1)_port := $(5)
$(1)_hse := $(6)
$(1)_model := $(8)
$(1)_stem := $(9)
endef

TARGET_FILE ?= targets.mk
include $(TARGET_FILE)

ifeq ($(filter list list-package-targets,$(MAKECMDGOALS)),)
ifeq ($(wildcard $(CH32FUN)/ch32fun.c),)
$(error Set CH32FUN to the ch32fun directory inside a clean ch32fun checkout)
endif
endif

# Add the V467 header hook in a build-local copy until upstream supports it.
v467_headers := $(WORK_DIR)/v467-headers
$(v467_headers)/ch32fun.h: $(CH32FUN)/ch32fun.h Makefile $(TARGET_FILE) $(WORK_DIR)/options
	@mkdir -p "$(@D)"
	@if grep -q '#include "ch32v4x7hw.h"' "$<"; then \
	    cp "$<" "$@"; \
	else \
	    awk '/#include "ch32h41xhw.h"/ { print; print "#elif defined(CH32V4x7)"; print "#include \"ch32v4x7hw.h\""; found = 1; next } { print } END { if (!found) exit 1 }' "$<" > "$@"; \
	fi

x315_headers := $(WORK_DIR)/x315-headers
$(x315_headers)/ch32fun.h: $(CH32FUN)/ch32fun.h Makefile $(WORK_DIR)/options
	@mkdir -p "$(@D)"
	@if grep -q '#include "ch32x3x5hw.h"' "$<"; then \
	    cp "$<" "$@"; \
	else \
	    awk '/#include "ch32h41xhw.h"/ { print; print "#elif defined(CH32X3x5)"; print "#include \"ch32x3x5hw.h\""; found = 1; next } { print } END { if (!found) exit 1 }' "$<" > "$@"; \
	fi

all: $(TARGETS)
list:
	@printf '%s\n' $(TARGETS)

canonical_target = $(or $(filter $($(1)_stem),$(TARGETS)),$(1))
artifact = $(BUILD_DIR)/$($(1)_model)/$($(1)_stem)$(if $(and $(filter ch32v467%,$(1)),$(filter fs,$(CH32UF2_V467_USB_SPEED))),_fs)

list-package-targets:
	@printf '%s %s %s %s\n' $(foreach target,$(TARGETS),$(target) $($(target)_chip) $($(target)_model) $($(target)_stem))

common_flags = -ffreestanding -fno-builtin -fno-tree-loop-distribute-patterns -flto -ffunction-sections -fdata-sections -fno-exceptions -fno-unwind-tables -fno-asynchronous-unwind-tables -mabi=ilp32 -Icommon/freestanding -I$(CH32FUN)
march = -march=rv32imac_zicsr_zifencei
classic_sources = common/boards.c common/main.c common/marker.c common/uf2.c common/usb_device.c common/usb_strings.cpp
loader_runtime_sources = common/loader_start.S common/loader_runtime.cpp common/memory.c common/marker.c common/uf2.c common/usb_device.c common/usb_strings.cpp common/usb_hsi_calibration.c
headers := $(wildcard $(CH32FUN)/*.h CH32V103/*.h CH32V467/*.h CH32X035/*.h CH32X315/*.h CH5xx/*.h ch32fun/*.h common/*.h common/freestanding/*.h)

.PHONY: $(TARGETS) FORCE
FORCE:
define publish_target
$(1): $(call artifact,$(call canonical_target,$(1))).bin $(call artifact,$(call canonical_target,$(1))).elf $(BUILD_DIR)/$($(1)_model)/readme.txt
endef
$(foreach target,$(TARGETS),$(eval $(call publish_target,$(target))))

define publish_image
$(call artifact,$(1)).$(2): $(WORK_DIR)/$(1)/ch32uf2.$(2)
	@mkdir -p "$$(@D)"
	cp "$$<" "$$@"
endef
$(foreach target,$(sort $(foreach name,$(TARGETS),$(call canonical_target,$(name)))),$(foreach format,bin elf,$(eval $(call publish_image,$(target),$(format)))))

$(sort $(foreach target,$(TARGETS),$(BUILD_DIR)/$($(target)_model)/readme.txt)): $(BUILD_DIR)/%/readme.txt: Makefile
	@mkdir -p "$(@D)"
	@printf '%s\n' 'CH32UF2 $*' '' 'Choose the image for your exact package and USB port.' 'Install the loader in the system bootloader region with the chip-specific programmer procedure.' > "$@"

# Track overrides as inputs without touching the stamp on an unchanged build.
$(WORK_DIR)/options: FORCE
	@mkdir -p "$(@D)"
	@printf '%s\n' "$(CC)" "$(CH32FUN)" "$(CH32UF2_V467_USB_SPEED)" "$(CH32UF2_V467_HSE)" "$(TARGET_FILE)" > "$@.tmp"
	@if cmp -s "$@.tmp" "$@"; then rm "$@.tmp"; else mv "$@.tmp" "$@"; fi

$(WORK_DIR)/%/ch32uf2.bin: $(WORK_DIR)/%/ch32uf2.elf
	$(OBJCOPY) -O binary $(pad_$*) "$<" "$@"
	$(SIZE) "$<"

define loader
$(WORK_DIR)/$(1)/ch32uf2.elf: $(2) $(3) $(headers) Makefile $(TARGET_FILE) $(WORK_DIR)/options $(7)
	@mkdir -p "$$(@D)"
	$$(CC) $(4) $$(common_flags) $$($(1)_flags) $(5) -T$(3) -Wl,--gc-sections,-Map,$$(@:.elf=.map) -o "$$@" $(2) $(6)
endef

v103_targets := $(filter ch32v103%,$(TARGETS))
define v103_loader
$(eval $(call loader,$(1),CH32V103/start.S CH32V103/main.cpp common/marker.c common/usb_strings.cpp,CH32V103/boot.ld,-Oz -fno-jump-tables -mshorten-memrefs -march=rv32imac_zicsr_zifencei -mcmodel=medany -ICH32V103,-nostdlib -Wl$(comma)--defsym=__ram_size=$($(1)_ram),-lgcc))
pad_$(1) := -j .init -j .text -j .data -j .uf2_marker --gap-fill 0xff --pad-to 0x800
endef
$(foreach target,$(v103_targets),$(eval $(call v103_loader,$(target))))

x035_targets := $(filter ch32x035%,$(TARGETS))
define x035_loader
$(eval $(call loader,$(1),$(CH32FUN)/ch32fun.c CH32X035/start.S CH32X035/main.c common/recovery_system_reset.S common/marker.c common/usb_strings.cpp,CH32X035/boot.ld,-Oz -ffixed-s1 -fno-jump-tables -mshorten-memrefs $(march) -D$($(1)_chip)=1 -ICH32X035,-nostdlib,-lgcc))
pad_$(1) := --gap-fill 0xff --pad-to 0xd00
endef
$(foreach target,$(x035_targets),$(eval $(call x035_loader,$(target))))

# Optimize the CH5xx loader before the final link so the system-region limit
# applies to the native code.
ch58x_targets := $(filter ch582% ch583% ch584% ch585%,$(TARGETS))
ch59x_targets := $(filter ch592%,$(TARGETS))
ch5xx_physical_targets := $(filter ch573%,$(TARGETS)) $(ch58x_targets) $(ch59x_targets)
ch5xx_targets := $(filter ch570% ch572%,$(TARGETS)) $(ch5xx_physical_targets)
ch58x_chip_flags = $(if $(filter ch582%,$(1)),-DCH582 -DMCU_PACKAGE=2,$(if $(filter ch583%,$(1)),-DCH583 -DMCU_PACKAGE=3,$(if $(filter ch584%,$(1)),-DCH584 -DMCU_PACKAGE=4,-DCH585 -DMCU_PACKAGE=5)))
ch5xx_flags = $(common_flags) -DCH32UF2_FREESTANDING -Oz -msave-restore -mshorten-memrefs \
    -march=$(if $(filter-out ch584% ch585%,$(filter $(1),$(ch5xx_physical_targets))),rv32imac_zicsr_zifencei,rv32imc_zba_zbb_zbs_zicsr_zifencei) \
    $(if $(filter $(1),$(ch59x_targets)),-DCH59x -DCH592 -DMCU_PACKAGE=2,$(if $(filter $(1),$(ch58x_targets)),-DCH58x $(call ch58x_chip_flags,$(1)),-DCH57x $(if $(filter ch573%,$(1)),-DCH573 -DMCU_PACKAGE=$(if $(filter ch573q,$(1)),1,3),$(if $(filter ch570%,$(1)),-DCH570 -DMCU_PACKAGE=0,-DCH572 -DMCU_PACKAGE=2)))) \
    $(if $(filter hs,$($(1)_port)),-DCH32UF2_USB_HS=1) -ICH5xx -Icommon $($(1)_flags)
ch5xx_sources := $(filter-out common/boards.c,$(classic_sources)) CH5xx/boards.c CH5xx/startup_CH5xx.S common/memory.c common/usb_backend_fs.c common/usb_backend_hsd.c $(CH32FUN)/ch32fun.c
ch5xx_objects = $(addprefix $(WORK_DIR)/$(1)/,$(addsuffix .o,$(notdir $(ch5xx_sources))))

define ch5xx_object
$(WORK_DIR)/$(1)/$(notdir $(2)).o: $(2) $(headers) Makefile $(TARGET_FILE) $(WORK_DIR)/options
	@mkdir -p "$$(@D)"
	$$(CC) $(call ch5xx_flags,$(1)) $(if $(filter CH5xx/boards.c,$(2)),-mno-save-restore) -c "$$<" -o "$$@"
endef
$(foreach target,$(ch5xx_targets),$(foreach source,$(ch5xx_sources),$(eval $(call ch5xx_object,$(target),$(source)))))

define ch5xx_loader
$(WORK_DIR)/$(1)/optimized.o: $(call ch5xx_objects,$(1)) CH5xx/lto.ld
	$$(CC) $(call ch5xx_flags,$(1)) -nostdlib -r -flinker-output=nolto-rel -fwhole-program -TCH5xx/lto.ld $(call ch5xx_objects,$(1)) -o "$$@"

$(WORK_DIR)/$(1)/ch32uf2.elf: $(WORK_DIR)/$(1)/optimized.o common/boot.ld
	$$(CC) $(call ch5xx_flags,$(1)) -fno-lto -nostdlib -Wl,--gc-sections,-Map,$$(@:.elf=.map),--defsym=__ram_size=$($(1)_ram),--defsym=__boot_origin=$(if $(filter $(1),$(ch5xx_physical_targets)),0x78000,0),--defsym=__boot_size=$(if $(filter $(1),$(ch5xx_physical_targets)),24576,8192),$(if $(filter ch573%,$(1)),--defsym=__ram_origin=0x20004000$(comma),)--defsym=__vector_align=4,--defsym=_start=InterruptVector -Tcommon/boot.ld "$$<" -lgcc -o "$$@"
endef
$(foreach target,$(ch5xx_targets),$(eval $(call ch5xx_loader,$(target))))

# Compile upstream startup without LTO on these parts. Its assembly owns
# initialization and references C symbols by name.
define classic_loader
$(WORK_DIR)/$(1)/ch32fun.o: $(CH32FUN)/ch32fun.c $(headers) Makefile $(TARGET_FILE) $(WORK_DIR)/options
	@mkdir -p "$$(@D)"
	$$(CC) $$(common_flags) $(2) $$($(1)_flags) -fno-lto -c "$$<" -o "$$@"
$(eval $(call loader,$(1),$(classic_sources) $(3) $(4) $(WORK_DIR)/$(1)/ch32fun.o,common/boot.ld,$(2),-nostdlib -Wl$(comma)--defsym=__ram_size=$($(1)_ram),-lgcc))
endef

classic_targets := $(filter-out $(v103_targets) $(x035_targets) $(ch5xx_targets) h417_% ch32h417% ch32v467% ch32x315%,$(TARGETS))
v30_targets := $(filter ch32v30% ch32v317%,$(classic_targets))
v20_targets := $(filter-out $(v30_targets),$(classic_targets))
classic_flags = -Os $(march) -Icommon

v20d8 = $(filter CH32V208% CH32V203RB%,$($(1)_chip))
v20_shared_debug = $(filter CH32V203F8P6 CH32V203F8U6 CH32V203G8R6,$($(1)_chip))
v20flags = $(classic_flags) -DCH32V20x $(if $(filter CH32V208%,$($(1)_chip)),-DCH32V20x_D8W,$(if $(call v20d8,$(1)),-DCH32V20x_D8,-DCH32V20x_D6)) $(if $(filter fsdev,$($(1)_port)),-DCH32UF2_USB_FSDEV=1,-DCH32UF2_V20X_USBFS=1) $(if $(call v20_shared_debug,$(1)),-DCH32UF2_USB_SHARED_DEBUG=1)
v20backend = $($(1)_port)
$(foreach t,$(v20_targets),$(eval $(call classic_loader,$(t),$(call v20flags,$(t)),CH32V20x/startup_CH32V203_$(if $(call v20d8,$(t)),D8,D6).S,common/usb_backend_$(call v20backend,$(t)).c)))

v30flags = $(classic_flags) -DCH32V30x $(if $(filter CH32V303%,$($(1)_chip)),-DCH32V30x_D8,-DCH32V30x_D8C) $(if $(filter hs,$($(1)_port)),-DCH32UF2_USB_HS=1) $(if $($(1)_hse),-DCH32UF2_HSE_VALUE=$($(1)_hse)UL)
$(foreach t,$(v30_targets),$(eval $(call classic_loader,$(t),$(call v30flags,$(t)),CH32V30x/startup_CH32V30x.S,common/usb_backend_$($(t)_port).c common/usb_hsi_calibration.c)))

loader_runtime_flags = -Os $(march) -Icommon
h417_flags = $(loader_runtime_flags) -DCH32H41x -DCH32H417 -DCH32UF2_CPU_HZ=25000000UL
h417_link = -nostdlib -Wl$(comma)--defsym=__ch32uf2_h417=1$(comma)--entry=h417_uf2_entry
$(foreach t,$(filter h417_% ch32h417%,$(TARGETS)),$(eval $(call loader,$(t),$(loader_runtime_sources) CH32H417/entry.S CH32H417/main.cpp common/usb_backend_$(if $(filter hs,$($(t)_port)),hsd,fs).c common/recovery_system_reset.S,common/framework.ld,$(h417_flags) $(if $(filter hs,$($(t)_port)),-DCH32UF2_USB_HS=1),$(h417_link),-lgcc)))

v467_flags = $(loader_runtime_flags) -DCH32V4x7 -DCH32V467 -DCH32UF2_CPU_HZ=200000000UL -DCH32UF2_V467_HSE=$(CH32UF2_V467_HSE)UL -DCH32UF2_USB_SPEED_$(CH32UF2_V467_USB_SPEED)=1
v467_link = -nostdlib -Wl$(comma)--defsym=__ch32uf2_v467=1$(comma)--entry=v467_uf2_entry
$(foreach t,$(filter ch32v467%,$(TARGETS)),$(eval $(call loader,$(t),$(loader_runtime_sources) CH32V467/entry.S CH32V467/main.cpp common/usb_backend_hsd.c,common/framework.ld,-I$(v467_headers) -idirafter CH32V467 $(v467_flags) -DCH32UF2_V467_USB_PORT=$(if $(filter %usb1,$(t)),1,2),$(v467_link),-lgcc,$(v467_headers)/ch32fun.h)))

x315_flags = $(loader_runtime_flags) -DCH32X3x5 -DCH32X315 -DCH32UF2_USB_HS=1 -DCH32UF2_CPU_HZ=20000000UL
x315_link = -nostdlib -Wl$(comma)--defsym=__ch32uf2_x315=1$(comma)--entry=x315_uf2_entry
$(foreach t,$(filter ch32x315%,$(TARGETS)),$(eval $(call loader,$(t),$(loader_runtime_sources) CH32X315/entry.S CH32X315/main.cpp common/usb_backend_hsd.c,common/framework.ld,-I$(x315_headers) -idirafter CH32X315 $(x315_flags),$(x315_link),-lgcc,$(x315_headers)/ch32fun.h)))

endif

clean:
	$(RM) -r "$(BUILD_DIR)"
