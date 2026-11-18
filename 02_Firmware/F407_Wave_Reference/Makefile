# GNU make. Requires the full, recursively populated ST STM32CubeF4 tree.
.DEFAULT_GOAL := all
ACTIVE ?= 1
LINK ?= 0
NODE ?= 1
PERIOD_US ?= 100000
PREFIX ?= arm-none-eabi-
CUBE_F4 ?= vendor_cube
D := $(CUBE_F4)/Drivers
HAL := $(D)/STM32F4xx_HAL_Driver
DEVICE := $(D)/CMSIS/Device/ST/STM32F4xx
B := build/n$(ACTIVE)-l$(LINK)-id$(NODE)-p$(PERIOD_US)
CFILES := soft_i2c wave_acq ms5837_30ba_math f407_hal_adapter f407_wave_board wave_wire main bench_clock bench_link system_stm32f4xx
HALFILES := stm32f4xx_hal stm32f4xx_hal_cortex stm32f4xx_hal_rcc stm32f4xx_hal_rcc_ex stm32f4xx_hal_gpio stm32f4xx_hal_tim stm32f4xx_hal_tim_ex stm32f4xx_hal_dma stm32f4xx_hal_pwr stm32f4xx_hal_pwr_ex stm32f4xx_hal_flash stm32f4xx_hal_flash_ex stm32f4xx_hal_uart stm32f4xx_hal_can
OBJECTS := $(addprefix $(B)/,$(addsuffix .o,$(CFILES) $(HALFILES) startup_stm32f407xx))
CORE := -mcpu=cortex-m4 -mthumb -mfpu=fpv4-sp-d16 -mfloat-abi=hard
CPPFLAGS := -DUSE_HAL_DRIVER -DSTM32F407xx -DHSE_VALUE=8000000U -DWAVE_ACTIVE=$(ACTIVE) -DWAVE_LINK=$(LINK) -DWAVE_NODE=$(NODE) -DWAVE_PERIOD_US=$(PERIOD_US)U -I$(B) -Isrc -Itarget -I$(HAL)/Inc -I$(HAL)/Inc/Legacy -I$(DEVICE)/Include -I$(D)/CMSIS/Include -I$(D)/CMSIS/Core/Include
CFLAGS := $(CORE) -std=gnu11 -Os -g3 -fdata-sections -ffunction-sections -Wall -Wextra -MMD -MP
vpath %.c src target $(HAL)/Src $(DEVICE)/Source/Templates
.PHONY: all firmware check test
all: check
	$(MAKE) --no-print-directory firmware
check:
	@test -f "$(HAL)/Inc/stm32f4xx_hal_conf_template.h" -a -f "$(DEVICE)/Source/Templates/gcc/startup_stm32f407xx.s" || { echo 'Set CUBE_F4 to a complete STM32CubeF4 SDK (recursive submodules).'; exit 1; }
	@command -v $(PREFIX)gcc >/dev/null && command -v $(PREFIX)objcopy >/dev/null || { echo 'ARM GNU tools not found; set PREFIX or PATH.'; exit 1; }
firmware: $(B)/wave.elf $(B)/wave.hex
	$(PREFIX)size $(B)/wave.elf
$(B):
	mkdir -p $@
$(B)/stm32f4xx_hal_conf.h: $(HAL)/Inc/stm32f4xx_hal_conf_template.h host/make_hal_config.py | $(B)
	python3 host/make_hal_config.py $< $@
$(B)/%.o: %.c $(B)/stm32f4xx_hal_conf.h Makefile | $(B)
	$(PREFIX)gcc $(CPPFLAGS) $(CFLAGS) -c $< -o $@
$(B)/startup_stm32f407xx.o: $(DEVICE)/Source/Templates/gcc/startup_stm32f407xx.s | $(B)
	$(PREFIX)gcc $(CORE) -x assembler-with-cpp -g -c $< -o $@
$(B)/wave.elf: $(OBJECTS) target/STM32F407VG_flash.ld
	$(PREFIX)gcc $(CORE) --specs=nano.specs --specs=nosys.specs -Ttarget/STM32F407VG_flash.ld -Wl,--gc-sections,-Map=$(@:.elf=.map) $(OBJECTS) -Wl,--start-group -lc -lm -lgcc -Wl,--end-group -o $@
$(B)/wave.hex: $(B)/wave.elf
	$(PREFIX)objcopy -O ihex $< $@
test:
	sh tests/run_tests.sh
-include $(OBJECTS:.o=.d)
