SHELL=/bin/bash
export PATH := $(PATH):$(HOME)/.local/bin:$(HOME)/.cargo/bin

.PHONY: all
all: depends

.PHONY: build
build:
	find customer |& tee files.txt
	cd src/rtt/project/ && scons --board=sf32lb52-custom -j8 |& tee ../../../log.txt

.PHONY: menuconfig
menuconfig:
	cd src/rtt/project/ && scons --board=sf32lb52-custom --menuconfig

.PHONY: depends
depends: SiFli-SDK probe-rs
	sudo apt-get install git wget flex bison gperf python3 python3-pip python3-venv cmake ninja-build ccache libffi-dev libssl-dev dfu-util libusb-1.0-0 pipx
	pipx install uv

.PHONY: probe-rs
probe-rs:
	sudo apt-get install cargo seergdb
	cargo install probe-rs-tools

.PHONY: install
install: depends SiFli-SDK
	cd SiFli-SDK && ./install.sh

SiFli-SDK:
	git clone --recursive -b release/v2.4 https://github.com/OpenSiFli/$@

.PHONY: update
update:
	cp -va customer/boards/sf32lb52-custom* SiFli-SDK/customer/boards/

.PHONY: clean
clean:
	rm -rvf SiFli-SDK/customer/boards/sf32lb52-custom*
