# ============================================================================
# frac — Native Bare-Metal Linux for Softspace (Forked from Omarchy)
# Top-Level Build & Live Verification Makefile (Zero Gate / Zero CPU Emulation)
# ============================================================================

UNAME_S := $(shell uname -s)
CC      ?= clang
CXX     ?= clang++

CFLAGS   := -O3 -std=c11 -Wall -Wextra -Wno-unused-parameter -Ifrac/include
CXXFLAGS := -O3 -std=c++17 -Wall -Wextra -Wno-unused-parameter -Ifrac/include

BUILD_DIR    := frac/build
WORKLOAD_DIR := $(BUILD_DIR)/workloads
ENGINE       := $(BUILD_DIR)/frac-engine

COMMON_OBJS := \
	$(BUILD_DIR)/frac_cavity.o \
	$(BUILD_DIR)/frac_native_runtime.o \
	$(BUILD_DIR)/frac_main.o

NATIVE_WORKLOADS := \
	$(WORKLOAD_DIR)/hello_native \
	$(WORKLOAD_DIR)/frac_cavity_probe \
	$(WORKLOAD_DIR)/legacy_llama2_native

ifeq ($(UNAME_S),Darwin)
METAL_OBJS := $(BUILD_DIR)/frac_metal_cavity.o
LDFLAGS    := -framework Metal -framework Foundation -lm
else
METAL_OBJS :=
LDFLAGS    := -lm -pthread
endif

.PHONY: all host workloads verify bench-metal clean

all: host workloads

$(BUILD_DIR):
	@mkdir -p $(BUILD_DIR)

$(WORKLOAD_DIR):
	@mkdir -p $(WORKLOAD_DIR)

$(BUILD_DIR)/frac_cavity.o: frac/src/frac_cavity.cpp frac/include/frac_cavity.h frac/include/frac_pass_h_tables.h frac/include/frac_sha256.h | $(BUILD_DIR)
	$(CXX) $(CXXFLAGS) -c $< -o $@

$(BUILD_DIR)/frac_native_runtime.o: frac/src/frac_native_runtime.cpp frac/include/frac_native_runtime.h frac/include/frac_cavity.h frac/include/frac_sha256.h | $(BUILD_DIR)
	$(CXX) $(CXXFLAGS) -c $< -o $@

$(BUILD_DIR)/frac_main.o: frac/src/frac_main.cpp frac/include/frac_native_runtime.h frac/include/frac_cavity.h | $(BUILD_DIR)
	$(CXX) $(CXXFLAGS) -c $< -o $@

$(BUILD_DIR)/frac_metal_cavity.o: frac/src/frac_metal_cavity.mm frac/include/frac_cavity.h frac/include/frac_pass_h_tables.h | $(BUILD_DIR)
	$(CXX) $(CXXFLAGS) -fobjc-arc -c $< -o $@

$(ENGINE): $(COMMON_OBJS) $(METAL_OBJS)
	$(CXX) $(CXXFLAGS) $^ -o $@ $(LDFLAGS)

$(WORKLOAD_DIR)/hello_native: frac/workloads/hello_linux_elf.c | $(WORKLOAD_DIR)
	$(CC) $(CFLAGS) $< -o $@

$(WORKLOAD_DIR)/frac_cavity_probe: frac/workloads/frac_cavity_probe.c | $(WORKLOAD_DIR)
	$(CC) $(CFLAGS) $< -o $@

$(WORKLOAD_DIR)/legacy_llama2_native: frac/workloads/legacy_llama2_c.c | $(WORKLOAD_DIR)
	$(CC) $(CFLAGS) $< -o $@ -lm

host: $(ENGINE)

workloads: $(NATIVE_WORKLOADS)

bench-metal: $(ENGINE)
	OMARCHY_PATH="$(CURDIR)" $(ENGINE) bench-metal --pages 4096 --depth 128

verify: all
	OMARCHY_PATH="$(CURDIR)" $(ENGINE) verify --receipt "$(CURDIR)/receipts/FRAC-E2E-RECEIPT.json"

clean:
	rm -rf $(BUILD_DIR)/*.o $(ENGINE) $(WORKLOAD_DIR) $(BUILD_DIR)/*.fracsnap $(BUILD_DIR)/*.ppm
