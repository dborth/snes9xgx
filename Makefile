.PHONY = all wii gc wiiu switch linux wii-clean gc-clean wiiu-clean switch-clean linux-clean wii-run gc-run wiiu-run

all: wii gc wiiu switch

run: wii-run

clean: wii-clean gc-clean wiiu-clean switch-clean linux-clean

wii:
	$(MAKE) -f make/wii.mk

wii-clean:
	$(MAKE) -f make/wii.mk clean

wii-run: wii
	$(MAKE) -f make/wii.mk run

gc:
	$(MAKE) -f make/gc.mk

gc-clean:
	$(MAKE) -f make/gc.mk clean

gc-run: gc
	$(MAKE) -f make/gc.mk run

wiiu:
	$(MAKE) -f make/wiiu.mk

wiiu-clean:
	$(MAKE) -f make/wiiu.mk clean

switch:
	$(MAKE) -f make/switch.mk

switch-clean:
	$(MAKE) -f make/switch.mk clean

wiiu-run: wiiu
	$(MAKE) -f make/wiiu.mk run

linux:
	$(MAKE) -f make/linux.mk

linux-clean:
	$(MAKE) -f make/linux.mk clean
