.ONESHELL:

.PHONY: run
run:
	. ./venv/bin/activate
	robot -d logs main.robots

.PHONY: install
install: venv
	. ./venv/bin/activate
	pip install robotframework
	pip install robotframework-seriallibrary
	pip install pyserial

venv:	
	python3 -m venv venv
