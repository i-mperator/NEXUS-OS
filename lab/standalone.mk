# This entry point is installed as Makefile in the standalone ECHO kit.
.DEFAULT_GOAL := all
.DELETE_ON_ERROR:
SHELL := /bin/bash
CC := gcc
SDK := build/sdk
NEXC := $(SDK)/sdk.json

.PHONY: all test verify-sdk
all: verify-sdk echo

verify-sdk:
	python3 tools/sdk.py verify --root $(SDK)

$(NEXC): | verify-sdk

include lab/echo.mk

test: all
	node --test --test-concurrency=1 tests/field.mjs tests/score.mjs
