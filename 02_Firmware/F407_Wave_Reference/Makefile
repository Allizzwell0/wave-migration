# GNU Make and Arm GNU Toolchain. The required CubeF4 sources are vendored.
.DEFAULT_GOAL := all
.DELETE_ON_ERROR:
APP ?= wave
ACTIVE ?= 1
SOCKET ?= 1
LINK ?= 0
NODE ?= 1
PERIOD_US ?= 100000
ifeq ($(OS),Windows_NT)
PYTHON ?= py -3
ifneq ($(wildcard ../../.tools/arm-gcc/bin/arm-none-eabi-gcc.exe),)
PREFIX ?= ../../.tools/arm-gcc/bin/arm-none-eabi-
endif
else
PYTHON ?= python3
endif
PREFIX ?= arm-none-eabi-
# CubeProgrammer GUI can open the generated HEX directly. CLI lookup also uses
# CUBE_PROGRAMMER (environment variable), PATH and standard Windows locations.
CUBE_PROGRAMMER ?=
SWD_FREQ ?= 1000
STLINK_SN ?=
CONNECT_MODE ?=
DRY_RUN ?= 0
PROGRAMMER := $(PYTHON) host/cube_programmer.py
PROGRAMMER_FLAGS := --frequency $(SWD_FREQ)
ifneq ($(strip $(CUBE_PROGRAMMER)),)
PROGRAMMER_FLAGS += --cli "$(CUBE_PROGRAMMER)"
endif
ifneq ($(strip $(STLINK_SN)),)
PROGRAMMER_FLAGS += --serial "$(STLINK_SN)"
endif
ifneq ($(strip $(CONNECT_MODE)),)
PROGRAMMER_FLAGS += --mode $(CONNECT_MODE)
endif
ifeq ($(DRY_RUN),1)
PROGRAMMER_FLAGS += --dry-run
endif
CUBE_F4 ?= vendor_cube
D := $(CUBE_F4)/Drivers
HAL := $(D)/STM32F4xx_HAL_Driver
DEVICE := $(D)/CMSIS/Device/ST/STM32F4xx
ifeq ($(APP),wave)
B := build/n$(ACTIVE)-l$(LINK)-id$(NODE)-p$(PERIOD_US)
ifeq ($(ACTIVE),1)
SOCKET_FLAG := -DWAVE_SINGLE_SOCKET=$(SOCKET)
ifneq ($(SOCKET),1)
B := $(B)-s$(SOCKET)
endif
endif
CFILES := soft_i2c wave_acq ms5837_30ba_math f407_hal_adapter f407_wave_board wave_wire main bench_clock bench_link system_stm32f4xx
HALFILES := stm32f4xx_hal stm32f4xx_hal_cortex stm32f4xx_hal_rcc stm32f4xx_hal_rcc_ex stm32f4xx_hal_gpio stm32f4xx_hal_tim stm32f4xx_hal_tim_ex stm32f4xx_hal_dma stm32f4xx_hal_pwr stm32f4xx_hal_pwr_ex stm32f4xx_hal_flash stm32f4xx_hal_flash_ex stm32f4xx_hal_uart stm32f4xx_hal_can
else ifeq ($(APP),test_led)
B := build/test_led
CFILES := test_led system_stm32f4xx
HALFILES := stm32f4xx_hal stm32f4xx_hal_cortex stm32f4xx_hal_gpio
else
$(error APP must be wave or test_led)
endif
IMAGE := $(B)/$(APP)
OBJECTS := $(addprefix $(B)/,$(addsuffix .o,$(CFILES) $(HALFILES) startup_stm32f407xx))
CORE := -mcpu=cortex-m4 -mthumb -mfpu=fpv4-sp-d16 -mfloat-abi=hard
CPPFLAGS := -DUSE_HAL_DRIVER -DSTM32F407xx -DHSE_VALUE=8000000U -DWAVE_ACTIVE=$(ACTIVE) -DWAVE_LINK=$(LINK) -DWAVE_NODE=$(NODE) -DWAVE_PERIOD_US=$(PERIOD_US)U -I$(B) -Isrc -Itarget -I$(HAL)/Inc -I$(HAL)/Inc/Legacy -I$(DEVICE)/Include -I$(D)/CMSIS/Include -I$(D)/CMSIS/Core/Include
CPPFLAGS += $(SOCKET_FLAG)
CFLAGS := $(CORE) -std=gnu11 -Os -g3 -fdata-sections -ffunction-sections -Wall -Wextra -MMD -MP
# ST supplies Reset_Handler. Keep GCC's C runtime init/fini support, omit newlib's crt0.
LDFLAGS := $(CORE) -nostartfiles --specs=nano.specs --specs=nosys.specs -Ttarget/STM32F407VG_flash.ld -Wl,--gc-sections
CRT_BEGIN := -l:crti.o -l:crtbegin.o
CRT_END := -l:crtend.o -l:crtn.o
vpath %.c src target $(HAL)/Src $(DEVICE)/Source/Templates
vpath test_led.c tests
.PHONY: all firmware check test cube-check list-probes probe backup flash flash-preview test-programmer
all: firmware
check: $(HAL)/Inc/stm32f4xx_hal_conf_template.h $(DEVICE)/Source/Templates/gcc/startup_stm32f407xx.s
	@$(PYTHON) --version
	@$(PREFIX)gcc --version
	@$(PREFIX)objcopy --version
firmware: $(IMAGE).elf $(IMAGE).hex $(IMAGE).bin
	$(PREFIX)size $(IMAGE).elf
	@$(PYTHON) -c "from pathlib import Path; print('CubeProgrammer HEX:', Path('$(IMAGE).hex').resolve()); print('BIN start address: 0x08000000')"
$(B):
	$(PYTHON) -c "from pathlib import Path; Path('$@').mkdir(parents=True, exist_ok=True)"
$(B)/stm32f4xx_hal_conf.h: $(HAL)/Inc/stm32f4xx_hal_conf_template.h host/make_hal_config.py | $(B)
	$(PYTHON) host/make_hal_config.py $< $@
$(B)/%.o: %.c $(B)/stm32f4xx_hal_conf.h Makefile | $(B)
	$(PREFIX)gcc $(CPPFLAGS) $(CFLAGS) -c $< -o $@
$(B)/startup_stm32f407xx.o: $(DEVICE)/Source/Templates/gcc/startup_stm32f407xx.s | $(B)
	$(PREFIX)gcc $(CORE) -x assembler-with-cpp -g -c $< -o $@
$(IMAGE).elf: $(OBJECTS) target/STM32F407VG_flash.ld
	$(PREFIX)gcc $(LDFLAGS) -Wl,-Map=$(IMAGE).map $(CRT_BEGIN) $(OBJECTS) -Wl,--start-group -lc -lm -lgcc -Wl,--end-group $(CRT_END) -o $@
$(IMAGE).hex: $(IMAGE).elf
	$(PREFIX)objcopy -O ihex $< $@
$(IMAGE).bin: $(IMAGE).elf
	$(PREFIX)objcopy -O binary $< $@
cube-check:
	$(PROGRAMMER) doctor $(PROGRAMMER_FLAGS)
list-probes:
	$(PROGRAMMER) list $(PROGRAMMER_FLAGS)
probe:
	$(PROGRAMMER) probe $(PROGRAMMER_FLAGS)
backup:
	$(PROGRAMMER) backup $(PROGRAMMER_FLAGS)
flash: firmware
	$(PROGRAMMER) flash --file "$(IMAGE).hex" $(PROGRAMMER_FLAGS)
flash-preview: firmware
	$(PROGRAMMER) flash --file "$(IMAGE).hex" $(PROGRAMMER_FLAGS) --dry-run
test-programmer:
	$(PYTHON) -B tests/test_cube_programmer.py
test:
	sh tests/run_tests.sh
.PHONY: test-wave-process
test-wave-process:
	$(PYTHON) -B tests/test_wave_process.py
-include $(OBJECTS:.o=.d)
