# Makefile for building SHA-256 implementation and tests (sha_256 files are in SHA_256/)
# This MakeFile will not run or compile the boot loader, it is only for testing the SHA-256 implementation.

CC := gcc
PYTHON := python3
CFLAGS_COMMON := -Wall -Wextra -std=c11 
CFLAGS := $(CFLAGS_COMMON) -Werror -I./tests -I./bootloader/SHA_256
CFLAGS_ECC := $(CFLAGS_COMMON) -Wno-unused-parameter \
              -I./tests -I./bootloader/third_party/micro-ecc -I./bootloader/inc
CFLAGS_FMT := $(CFLAGS_COMMON) -Werror -I./bootloader/inc
SAN    := -fsanitize=undefined,address
LDFLAGS :=
CFLAGS_ENGINE := $(CFLAGS_COMMON) -Werror -DHOST_TEST \
                 -I./bootloader/inc -I./tests/Flash_Test -I./tests/Engine_Test -I./tests

CFLAGS_TRANSPORT := $(CFLAGS_COMMON) -Werror -DHOST_TEST \
                    -I./bootloader/inc -I./tests/Transport_Test -I./tests

SAN_TRANSPORT ?=

SHA_SRC := ./bootloader/SHA_256/sha_256.c
SHA_TEST_SRC:= ./tests/SHA_Test/test_sha256.c ./tests/SHA_Test/parser.c
MICRO_ECC_SRC := ./bootloader/third_party/micro-ecc/uECC.c
MICRO_ECC_TEST := ./tests/ECC_Test/test_ecc.c
DUMP_FORMAT_SRC := ./tests/Format_Test/dump_format.c
FLASH_TEST_SRC := ./tests/Flash_Test/flash_test.c ./tests/Flash_Test/fake_flash.c ./bootloader/src/flash.c
ENGINE_TEST_SRC := ./tests/Engine_Test/engine_test.c \
                   ./tests/Engine_Test/fake_verify.c \
                   ./tests/Flash_Test/fake_flash.c \
                   ./bootloader/src/update_engine.c \
                   ./bootloader/src/flash.c 

TRANSPORT_TEST_SRC := ./tests/Transport_Test/transport_test.c \
                      ./tests/Transport_Test/fake_uart.c \
					  ./tests/Transport_Test/fake_engine.c \
                      ./bootloader/src/update_transport.c

BUILD_DIR	  := compiled
OUT           := $(BUILD_DIR)/test_sha256.exe
OUT_ECC       := $(BUILD_DIR)/test_ecc.exe
OUT_FMT       := $(BUILD_DIR)/dump_format.exe
OUT_FLASH     := $(BUILD_DIR)/flash_test.exe
OUT_ENGINE    := $(BUILD_DIR)/engine_test.exe
OUT_TRANSPORT := $(BUILD_DIR)/transport_test.exe

$(BUILD_DIR):
	@mkdir -p $(BUILD_DIR)

.PHONY: all run_sha256 run_ecc run_format_sync run_flash run_engine run_transport delete clear test 

all: $(OUT) $(OUT_ECC) $(OUT_FMT) $(OUT_FLASH) $(OUT_ENGINE) $(OUT_TRANSPORT)

$(OUT): $(SHA_SRC) $(SHA_TEST_SRC) | $(BUILD_DIR)
	$(CC) $(CFLAGS) $(SAN) -o $(OUT) $(SHA_TEST_SRC) $(SHA_SRC) $(LDFLAGS)

$(OUT_ECC): $(MICRO_ECC_SRC) $(MICRO_ECC_TEST) | $(BUILD_DIR)
	$(CC) $(CFLAGS_ECC) $(SAN) -o $(OUT_ECC) $(MICRO_ECC_TEST) $(MICRO_ECC_SRC) $(LDFLAGS)

$(OUT_FMT): $(DUMP_FORMAT_SRC) | $(BUILD_DIR)
	$(CC) $(CFLAGS_FMT) -o $(OUT_FMT) $(DUMP_FORMAT_SRC) $(LDFLAGS)

$(OUT_FLASH): $(FLASH_TEST_SRC) | $(BUILD_DIR)
	$(CC) -DHOST_TEST $(CFLAGS_COMMON) -Ibootloader/inc -Itests/Flash_Test -o $@ $^

$(OUT_ENGINE): $(ENGINE_TEST_SRC) | $(BUILD_DIR)
	$(CC) $(CFLAGS_ENGINE) $(SAN_ENGINE) -o $@ $^ $(LDFLAGS)

$(OUT_TRANSPORT): $(TRANSPORT_TEST_SRC) | $(BUILD_DIR)
	$(CC) $(CFLAGS_TRANSPORT) $(SAN_TRANSPORT) -o $@ $^ $(LDFLAGS)

run_sha256: $(OUT)
	@echo "Running $(OUT)"
	./$(OUT)

run_ecc: $(OUT_ECC)
	@echo "Running $(OUT_ECC)"
	./$(OUT_ECC)

run_format_sync: $(OUT_FMT)
	@echo "Running tests/Format_Test/test_format_sync.py"
	$(PYTHON) ./tests/Format_Test/test_format_sync.py $(OUT_FMT)

run_flash: $(OUT_FLASH)
	./$(OUT_FLASH)

run_engine: $(OUT_ENGINE)
	@echo "Running Update Engine Tests"
	./$(OUT_ENGINE)

run_transport: $(OUT_TRANSPORT)
	@echo "Running $(OUT_TRANSPORT)"
	./$(OUT_TRANSPORT)
	
test: run_sha256 run_ecc run_format_sync run_flash run_engine run_transport

delete:
	@rm -f $(OUT) $(OUT_ECC) $(OUT_FMT) $(OUT_ENGINE)
	@rm -f $(OUT_FLASH) $(OUT_TRANSPORT)
	@rm -rf $(BUILD_DIR)

clear: delete all
	@echo "Rebuilt $(OUT), $(OUT_ECC), $(OUT_FMT), $(OUT_FLASH), $(OUT_ENGINE), $(OUT_TRANSPORT)"
