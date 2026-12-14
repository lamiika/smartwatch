SHELL=/bin/bash
export PATH := $(PATH):$(HOME)/.local/bin:$(HOME)/.cargo/bin
CUSTOMER=$(PWD)/customer/boards/ # cannot be used without making paths not relative

IMAGE ?= sf32lb52-dev
SERIAL_PORT ?= /dev/ttyACM0
BAUDRATE ?= 1000000
BAUDRATE ?= 115200
BOARD := sf32lb52-custom
PROJECT_DIR := src/rtt/project
BUILD_OUT := $(PROJECT_DIR)/build_$(BOARD)_hcpu

.PHONY: all
all: debian

.PHONY: build
build:
	find customer |& tee files.txt
	cd $(PROJECT_DIR) && scons --board=$(BOARD) -j8 |& tee ../../../log.txt

.PHONY: menuconfig
menuconfig:
	cd $(PROJECT_DIR) && scons --board=$(BOARD) --menuconfig

.PHONY: minicom
minicom:
	minicom -D $(SERIAL_PORT) -b $(BAUDRATE) -o -w

.PHONY: debian
debian: SiFli-SDK probe-rs
	sh ./debian-depends.sh

.PHONY: probe-rs
probe-rs:
	cargo install probe-rs-tools

.PHONY: install
install: debian SiFli-SDK
	cd SiFli-SDK && ./install.sh

.PHONY: update
update:
	cp -va customer/boards/$(BOARD)* SiFli-SDK/customer/boards/

.PHONY: clean
clean:
	rm -rvf SiFli-SDK/customer/boards/$(BOARD)*

SiFli-SDK:
	git clone --recursive -b release/v2.4 https://github.com

# --- Podman CI Targets ---

.PHONY: podman-image
podman-image: SiFli-SDK
	podman build -t $(IMAGE) -f Containerfile .

.PHONY: podman-build
podman-build:
	podman run --rm \
		-e UV_OFFLINE=1 \
		-v $(PWD):/workspace:Z $(IMAGE) \
		bash -c "source ./SiFli-SDK/export.sh --offline && make clean update build"

.PHONY: podman-menuconfig
podman-menuconfig:
	podman run --rm -it \
		-e UV_OFFLINE=1 \
		-v $(PWD):/workspace:Z $(IMAGE) \
		bash -c "source ./SiFli-SDK/export.sh --offline && make clean update menuconfig"

.PHONY: podman-flash
podman-flash:
	podman run --rm \
		--device=$(SERIAL_PORT):$(SERIAL_PORT) \
		--group-add=keep-groups \
		-e UV_OFFLINE=1 \
		-v $(PWD):/workspace:Z $(IMAGE) \
		bash -c "source ./SiFli-SDK/export.sh --offline && ./$(BUILD_OUT)/uart_download.sh -p $(SERIAL_PORT)"

.PHONY: podman-minicom
podman-minicom:
	podman run --rm -it \
		--device=$(SERIAL_PORT):$(SERIAL_PORT) \
		--group-add=keep-groups \
		-e TERM=$(TERM) \
		$(IMAGE) \
		minicom -D $(SERIAL_PORT) -b $(BAUDRATE) -o -w sifli
