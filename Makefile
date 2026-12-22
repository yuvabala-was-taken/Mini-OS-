CC ?= cc
CFLAGS ?= -std=c11 -O1 -g -Wall -Wextra -Werror -Wstrict-prototypes
HOST := build/host/minios_tests
ifeq ($(SANITIZE),1)
HOST := $(HOST)_sanitized
CFLAGS += -fsanitize=address,undefined -fno-omit-frame-pointer -fno-sanitize-recover=all
endif

SRC := $(wildcard sketch/src/kernel/*.c sketch/src/framework/*.c tests/*.c)
HEADERS := $(wildcard sketch/src/*.h sketch/src/*/*.h sketch/src/*/*/*.h tests/*.h)

.PHONY: test clean firmware wokwi
test: $(HOST)
	./$(HOST)

$(HOST): $(SRC) $(HEADERS) Makefile
	@mkdir -p $(dir $@)
	$(CC) -Isketch/src -Itests $(CFLAGS) $(SRC) -o $@ $(LDFLAGS)

# Only the C library is extracted from the upstream distribution.
U8 := build/U8g2-2.35.30/src/clib
$(U8)/u8g2.h:
	mkdir -p build
	curl -fsSL https://downloads.arduino.cc/libraries/github.com/olikraus/U8g2-2.35.30.zip -o build/u8g2.zip
	echo "7baadbb40151c7e7e7a05cf49cda94d8f9267c95995ac3f0ea78da10176d7286  build/u8g2.zip" | sha256sum -c -
	unzip -qo build/u8g2.zip 'U8g2-2.35.30/src/clib/*' -d build

AVR := -mmcu=atmega328p -DF_CPU=16000000UL -std=gnu11 -Os -ffunction-sections -fdata-sections
FW := $(wildcard sketch/*.c sketch/src/*/*.c sketch/src/*/*/*.c)
OUT ?= build/firmware

build/clib.stamp: $(U8)/u8g2.h Makefile
	mkdir -p build/clib
	cd build/clib && avr-gcc $(AVR) -c $(addprefix ../../,$(wildcard $(U8)/*.c))
	touch $@

firmware: build/clib.stamp
	mkdir -p $(OUT)
	avr-gcc $(AVR) -I$(U8) -Isketch/src/drivers -Wall -Wextra -Werror $(CPPFLAGS) $(FW) $(wildcard build/clib/*.o) -Wl,--gc-sections -o $(OUT)/minios.elf
	avr-objcopy -O ihex -R .eeprom $(OUT)/minios.elf $(OUT)/minios.hex
	avr-size $(OUT)/minios.elf
	avr-size $(OUT)/minios.elf | awk 'NR==2 {exit ($$1+$$2>32256 || $$2+$$3>2048)}'

wokwi: firmware
	mkdir -p build/wokwi/build/firmware
	cp diagram.json wokwi.toml build/wokwi/
	cp $(OUT)/minios.* build/wokwi/build/firmware/

clean:
	rm -rf build/host build/firmware build/clib build/clib.stamp build/wokwi build/no-sysmon
