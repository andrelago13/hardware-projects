.DEFAULT_GOAL := help

SHELL := /usr/bin/env bash
SENSORS_DIR := sensors
SCRIPTS_DIR := scripts
PORT ?=

PORT_FLAG := $(if $(strip $(PORT)),--port $(PORT),)

.PHONY: help check probe build flash reflash flash-monitor monitor clean

help:
	@echo "Plant Monitor — ESP8266 targets:"
	@echo "  make check          Check if an ESP USB-serial device is connected"
	@echo "  make probe          Check connection and query chip ID via esptool.py"
	@echo "  make build          Compile the sensor firmware"
	@echo "  make flash          Check connection, build, and flash the ESP"
	@echo "  make reflash        Alias for 'make flash'"
	@echo "  make flash-monitor  Flash the ESP and open the serial monitor"
	@echo "  make monitor        Open the serial monitor on the connected ESP"
	@echo "  make clean          Clean PlatformIO build artifacts"
	@echo ""
	@echo "Optional: override port with PORT=/dev/cu.usbserial-210"

check:
	@$(SCRIPTS_DIR)/check-esp.sh $(PORT_FLAG)

probe:
	@$(SCRIPTS_DIR)/check-esp.sh $(PORT_FLAG) --probe

build:
	@pio run -d $(SENSORS_DIR)

flash:
	@$(SCRIPTS_DIR)/flash-esp.sh $(PORT_FLAG)

reflash: flash

flash-monitor:
	@$(SCRIPTS_DIR)/flash-esp.sh $(PORT_FLAG) --monitor

monitor:
	@port="$$($(SCRIPTS_DIR)/check-esp.sh $(PORT_FLAG) --port-only)"; \
	echo "Opening serial monitor on $$port (Ctrl-C to exit)..."; \
	pio device monitor -d $(SENSORS_DIR) -p "$$port"

clean:
	@pio run -d $(SENSORS_DIR) --target clean
