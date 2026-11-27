# make            build radar.hex
# make upload     flash it (stop the dashboard first: it holds the port)
# make upload PROG=distance   flash the fixed-sensor version instead
PROG ?= radar
PORT ?= /dev/ttyUSB0
MCU = atmega328p
CFLAGS = -mmcu=$(MCU) -DF_CPU=16000000UL -Os -Wall -Wextra

all: $(PROG).hex

%.elf: %.c
	avr-gcc $(CFLAGS) -o $@ $<

%.hex: %.elf
	avr-objcopy -O ihex -R .eeprom $< $@
	avr-size $<

upload: $(PROG).hex
	avrdude -p m328p -c arduino -P $(PORT) -b 115200 -U flash:w:$<:i

clean:
	rm -f *.elf *.hex

.PHONY: all upload clean
