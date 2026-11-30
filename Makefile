FQBN := esp32:esp32:nano_nora

# serial monitor baud rate
BAUD := 115200
PORT := /dev/ttyACM0

BUILD := BUILD
# Arduino compiles all .ino files in a sketch folder. Stage the gateway alone.
SKETCH := $(BUILD)/Bioreactor
FIRMWARE := $(BUILD)/firmware

.PHONY: all upload monitor db clean

all: $(SKETCH)/Bioreactor.ino
	arduino-cli compile --fqbn $(FQBN) --build-path $(FIRMWARE) $(SKETCH)

$(SKETCH)/Bioreactor.ino: Bioreactor.ino
	mkdir -p $(SKETCH)
	cp $< $@

upload: all
	arduino-cli upload --fqbn $(FQBN) -p $(PORT) --input-dir $(FIRMWARE) $(SKETCH)

monitor:
	arduino-cli monitor -p $(PORT) -c baudrate=$(BAUD)

db: $(SKETCH)/Bioreactor.ino
	arduino-cli compile --fqbn $(FQBN) --build-path $(FIRMWARE) --only-compilation-database $(SKETCH)

clean:
	rm -rf $(BUILD)
