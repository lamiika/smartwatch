SHELL=/bin/bash
export PATH := $(PATH):$(HOME)/.local/bin:$(HOME)/.cargo/bin
CUSTOMER=$(PWD)/customer/boards/ # cannot be used without making paths not relative

.PHONY: all
all: depends-debian

.PHONY: build
build:
	find customer |& tee files.txt
	cd src/rtt/project/ && scons --board=sf32lb52-custom -j8 |& tee ../../../log.txt

.PHONY: menuconfig
menuconfig:
	cd src/rtt/project/ && scons --board=sf32lb52-custom --menuconfig

.PHONY: depends-debian
depends-debian: SiFli-SDK probe-rs
	sudo apt-get install git wget flex bison gperf python3 python3-pip python3-venv cmake ninja-build ccache libffi-dev libssl-dev dfu-util libusb-1.0-0 pipx
	sudo apt-get install cargo seergdb
	pipx install uv

.PHONY: probe-rs
probe-rs:
	cargo install probe-rs-tools

.PHONY: install
install: depends-debian SiFli-SDK
	cd SiFli-SDK && ./install.sh

.PHONY: update
update:
	cp -va customer/boards/sf32lb52-custom* SiFli-SDK/customer/boards/

.PHONY: clean
clean:
	rm -rvf SiFli-SDK/customer/boards/sf32lb52-custom*

SiFli-SDK:
	git clone --recursive -b release/v2.4 https://github.com/OpenSiFli/$@

