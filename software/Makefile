SHELL=/bin/bash
export PATH := $(PATH):$(HOME)/.local/bin:$(HOME)/.cargo/bin
CUSTOMER=$(PWD)/customer/boards/ # cannot be used without making paths not relative

IMAGE ?= sf32lb52-dev
SERIAL_PORT ?= /dev/ttyACM1
BAUDRATE ?= 1000000
BOARD := sf32lb52-custom
PROJECT_DIR := src/rtt/project
BUILD_OUT := $(PROJECT_DIR)/build_$(BOARD)_hcpu
IMU_PROJECT := src/rtt/build_imu
IMU_OUT := $(IMU_PROJECT)/build_$(BOARD)_hcpu
SPEAKER_PROJECT := src/rtt/build_speaker
SPEAKER_OUT := $(SPEAKER_PROJECT)/build_$(BOARD)_hcpu
MAIN_PROJECT := src/rtt/build_main
MAIN_OUT := $(MAIN_PROJECT)/build_$(BOARD)_hcpu

.PHONY: all
all: debian

.PHONY: build
build:
	find customer |& tee files.txt
	set -o pipefail && cd $(PROJECT_DIR) && scons --board=$(BOARD) -j8 |& tee ../../../log.txt

# SCons always loads <board>_hcpu/proj.conf. Keep the OLED overlay and its
# binaries intact by building the IMU in a sibling project sharing ../src.
.PHONY: imu-build
imu-build:
	mkdir -p $(IMU_PROJECT)
	cp $(addprefix $(PROJECT_DIR)/,Kconfig Kconfig.proj SConstruct SConscript rtconfig.py rtconfig_project.h) $(IMU_PROJECT)/
	cat $(PROJECT_DIR)/proj.conf $(PROJECT_DIR)/imu.conf > $(IMU_PROJECT)/proj.conf
	set -o pipefail && cd $(IMU_PROJECT) && scons --board=$(BOARD) -j8 |& tee log.txt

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

.PHONY: podman-build podman-imu-build
podman-build podman-imu-build:
	podman run --rm \
		-e UV_OFFLINE=1 \
		-v $(PWD):/workspace:Z $(IMAGE) \
		bash -ec "source ./SiFli-SDK/export.sh --offline && make clean update $(if $(filter podman-imu-build,$@),imu-build,build)"

.PHONY: podman-menuconfig
podman-menuconfig:
	podman run --rm -it \
		-e UV_OFFLINE=1 \
		-v $(PWD):/workspace:Z $(IMAGE) \
		bash -c "source ./SiFli-SDK/export.sh --offline && make clean update menuconfig"

# Use the checked-out board directly without cleaning or updating shared SDK copies.
.PHONY: speaker-build podman-speaker-build main-build podman-main-build
speaker-build: APP_PROJECT = $(SPEAKER_PROJECT)
speaker-build: APP_CONF = speaker.conf
main-build: APP_PROJECT = $(MAIN_PROJECT)
main-build: APP_CONF = proj.conf
speaker-build main-build:
	mkdir -p $(APP_PROJECT)
	cp $(addprefix $(PROJECT_DIR)/,Kconfig Kconfig.proj SConstruct SConscript rtconfig.py rtconfig_project.h) $(APP_PROJECT)/
	cp $(PROJECT_DIR)/$(APP_CONF) $(APP_PROJECT)/proj.conf
	set -o pipefail && cd $(APP_PROJECT) && scons --board=$(BOARD) -j8 |& tee log.txt

podman-speaker-build podman-main-build:
	podman run --rm -e UV_OFFLINE=1 -v "$(CURDIR):/workspace:Z" \
		$(foreach dir,$(BOARD) $(BOARD)_base,-v "$(CURDIR)/customer/boards/$(dir):/workspace/SiFli-SDK/customer/boards/$(dir):ro") \
		$(IMAGE) bash -ec 'source ./SiFli-SDK/export.sh --offline && make $(patsubst podman-%,%,$@)'

.PHONY: podman-flash podman-imu-flash podman-speaker-flash
podman-imu-flash: BUILD_OUT = $(IMU_OUT)
podman-speaker-flash: BUILD_OUT = $(SPEAKER_OUT)
.PHONY: podman-main-flash
podman-main-flash: BUILD_OUT = $(MAIN_OUT)
podman-flash podman-imu-flash podman-speaker-flash podman-main-flash:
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
		minicom -D $(SERIAL_PORT) -b $(BAUDRATE) -o -w

# Read-only Robot Framework distribution, shared with the image's SDK Python.
ROBOT_PATH ?= $(realpath $(HOME)/.cache/uv/wheels-v7/pypi/robotframework/7.5.1-py3-none-any)
OLED_GUIDED := pulse colors minimal minimal-slow minimal-mode3 te single quad \
	scope-enable scope-1v8 scope-source scope-vbat scope-vdd33
OLED_GUIDED_TARGETS := $(addprefix podman-oled-,$(OLED_GUIDED))
OLED_TARGETS := podman-oled podman-oled-check podman-oled-config $(OLED_GUIDED_TARGETS)
IMU_TARGETS := podman-imu-check podman-imu-probe podman-imu-samples podman-imu-motion podman-imu-calibrate
.PHONY: $(OLED_TARGETS) $(IMU_TARGETS)
$(OLED_TARGETS): ROBOT_SUITE = oled.robot
$(IMU_TARGETS): ROBOT_SUITE = imu.robot
$(IMU_TARGETS): BUILD_OUT = $(IMU_OUT)
podman-imu-check: ROBOT_TAG = imu-offline
podman-imu-probe: ROBOT_TAG = imu-live
podman-imu-samples: ROBOT_TAG = imu-samples
podman-imu-motion: ROBOT_TAG = imu-motion
podman-imu-calibrate: ROBOT_TAG = imu-calibrate
$(OLED_GUIDED_TARGETS): ROBOT_TAG = $(patsubst podman-oled-%,%,$@)
podman-oled: ROBOT_TAG = dark
podman-oled-check: ROBOT_TAG = offline
podman-oled-config: ROBOT_TAG = config
$(OLED_TARGETS) $(IMU_TARGETS):
	@test -f "$(ROBOT_PATH)/robot/__init__.py" || { echo 'Set ROBOT_PATH to a directory containing the robot package (Robot Framework 7).'; exit 1; }
	podman run --rm $(if $(filter $(OLED_GUIDED) imu-motion imu-calibrate,$(ROBOT_TAG)),-it) \
		$(if $(filter-out offline config imu-offline,$(ROBOT_TAG)),--device=$(SERIAL_PORT):$(SERIAL_PORT) --group-add=keep-groups) \
		-e UV_OFFLINE=1 -e PYTHONDONTWRITEBYTECODE=1 \
		$(if $(filter imu-calibrate,$(ROBOT_TAG)),-e CALIBRATION_SESSION) \
		-v "$(ROBOT_PATH):/robot-framework:ro" -v "$(CURDIR):/workspace:Z" $(IMAGE) \
		bash -ec 'source ./SiFli-SDK/export.sh --offline >/dev/null; cd robots; \
			export PYTHONPATH="/robot-framework:$$PYTHONPATH"; \
			if [ "$(ROBOT_TAG)" = offline ]; then python3 -m unittest -v test_oled.py; \
				python3 -m robot --outputdir logs/offline oled_offline.robot; \
			else python3 -m robot --outputdir logs/$(ROBOT_TAG) --include $(ROBOT_TAG) \
				--variable RTCONFIG:/workspace/$(BUILD_OUT)/rtconfig.h \
				--variable PORT:$(SERIAL_PORT) --variable BAUD:$(BAUDRATE) $(ROBOT_SUITE); fi'

SPEAKER_TESTS := podman-speaker-check podman-speaker-tone podman-main-speaker-check podman-main-speaker-tone podman-main-mic-test
.PHONY: $(SPEAKER_TESTS)
$(SPEAKER_TESTS): ROBOT_TAG = $(if $(filter %-tone,$@),speaker-live,speaker-offline)
podman-main-mic-test: ROBOT_TAG = mic-live
$(SPEAKER_TESTS): APP_PROFILE = $(if $(filter podman-main-%,$@),main,isolated)
$(SPEAKER_TESTS): APP_OUT = $(if $(filter main,$(APP_PROFILE)),$(MAIN_OUT),$(SPEAKER_OUT))
$(SPEAKER_TESTS):
	@test -f "$(ROBOT_PATH)/robot/__init__.py" || { echo 'Set ROBOT_PATH to a directory containing Robot Framework 7.'; exit 1; }
	podman run --rm $(if $(filter %-live,$(ROBOT_TAG)),-it --device=$(SERIAL_PORT):$(SERIAL_PORT) --group-add=keep-groups) \
		-e UV_OFFLINE=1 -e PYTHONDONTWRITEBYTECODE=1 \
		-v "$(ROBOT_PATH):/robot-framework:ro" -v "$(CURDIR):/workspace:Z" $(IMAGE) \
		bash -ec 'source ./SiFli-SDK/export.sh --offline >/dev/null; cd robots; \
			PYTHONPATH="/robot-framework:$$PYTHONPATH" python3 -m robot --outputdir logs/$(if $(filter main,$(APP_PROFILE)),main-)$(ROBOT_TAG) \
			--include $(ROBOT_TAG) $(if $(filter podman-main-speaker-check,$@),--include mic-offline) --variable PROFILE:$(APP_PROFILE) --variable RTCONFIG:/workspace/$(APP_OUT)/rtconfig.h \
			--variable PORT:$(SERIAL_PORT) --variable BAUD:$(BAUDRATE) speaker.robot'

# --- Smoke Tests ---

.PHONY: podman-smoke-test podman-smoke-sim

podman-smoke-test podman-smoke-sim:
	@test -f "$(ROBOT_PATH)/robot/__init__.py" || { echo 'Set ROBOT_PATH to a directory containing Robot Framework 7.'; exit 1; }
	podman run --rm \
		$(if $(filter podman-smoke-test,$@),--device=$(SERIAL_PORT):$(SERIAL_PORT) --group-add=keep-groups) \
		-e UV_OFFLINE=1 -e PYTHONDONTWRITEBYTECODE=1 \
		-v "$(ROBOT_PATH):/robot-framework:ro" \
		-v "$(CURDIR):/workspace:Z" \
		$(IMAGE) \
		bash -ec 'source ./SiFli-SDK/export.sh --offline >/dev/null; \
			cd robots; \
			PYTHONPATH="/robot-framework:$$PYTHONPATH" python3 -m robot \
				--outputdir logs/smoke \
				--variable TARGET:$(if $(filter podman-smoke-test,$@),hw,sim) \
				--variable SERIAL_PORT:$(SERIAL_PORT) \
				--variable BAUD_RATE:$(BAUDRATE) \
				smoke_test.robot'


.PHONY: podman-robot-libdoc

podman-robot-libdoc:
	podman run --rm \
		-e UV_OFFLINE=1 \
		-v "$(ROBOT_PATH):/robot-framework:ro" \
		$(IMAGE) \
		bash -ec 'source /opt/SiFli-SDK/export.sh --offline >/dev/null; \
			PYTHONPATH="/robot-framework:$$PYTHONPATH" \
			python3 -m robot.libdoc SerialLibrary list'

