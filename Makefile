FQBN := esp32:esp32:nano_nora

# serial monitor baud rate
BAUD := 115200
PORT := /dev/ttyACM0

BUILD := build/networker
# Network firmware only; run from the project root.
SKETCH := networker
FIRMWARE := $(BUILD)/firmware
CONTROLLER_BUILD := build/controller

.PHONY: all network controller upload upload-controller monitor db clean

all: network

network:
	arduino-cli compile --fqbn $(FQBN) --build-path $(FIRMWARE) $(SKETCH)

controller:
	arduino-cli compile --fqbn $(FQBN) --build-path $(CONTROLLER_BUILD) controller

upload-controller: controller
	arduino-cli upload --fqbn $(FQBN) -p $(PORT) --input-dir $(CONTROLLER_BUILD) controller

upload: all
	arduino-cli upload --fqbn $(FQBN) -p $(PORT) --input-dir $(FIRMWARE) $(SKETCH)

monitor:
	arduino-cli monitor -p $(PORT) -c baudrate=$(BAUD)

db:
	arduino-cli compile --fqbn $(FQBN) --build-path $(FIRMWARE) --only-compilation-database $(SKETCH)

clean:
	rm -rf $(BUILD) $(CONTROLLER_BUILD)
