# ============================================================================
# frac — Native Linux for Softspace (Forked from Omarchy)
# Top-Level Build & Live Verification Makefile
# ============================================================================

UNAME_S := $(shell uname -s)
CC      ?= clang
CXX     ?= clang++

CFLAGS   := -O3 -std=c11 -Wall -Wextra -Wno-unused-parameter -Ifrac/include
CXXFLAGS := -O3 -std=c++17 -Wall -Wextra -Wno-unused-parameter -Ifrac/include

BUILD_DIR := frac/build
ENGINE    := $(BUILD_DIR)/frac-engine

COMMON_OBJS := \
	$(BUILD_DIR)/rv32ima_core_native.o \
	$(BUILD_DIR)/frac_cavity.o \
	$(BUILD_DIR)/frac_kernel.o \
	$(BUILD_DIR)/frac_exec.o \
	$(BUILD_DIR)/frac_main.o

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

$(BUILD_DIR)/rv32ima_core_native.o: frac/src/rv32ima_core_native.c frac/include/rv32ima_core_native.h | $(BUILD_DIR)
	$(CC) $(CFLAGS) -c $< -o $@

$(BUILD_DIR)/frac_cavity.o: frac/src/frac_cavity.cpp frac/include/frac_cavity.h frac/include/frac_pass_h_tables.h frac/include/frac_sha256.h | $(BUILD_DIR)
	$(CXX) $(CXXFLAGS) -c $< -o $@

$(BUILD_DIR)/frac_kernel.o: frac/src/frac_kernel.cpp frac/include/frac_rv32_spine.h frac/include/frac_cavity.h | $(BUILD_DIR)
	$(CXX) $(CXXFLAGS) -c $< -o $@

$(BUILD_DIR)/frac_exec.o: frac/src/frac_exec.cpp frac/include/frac_rv32_spine.h frac/include/frac_cavity.h | $(BUILD_DIR)
	$(CXX) $(CXXFLAGS) -c $< -o $@

$(BUILD_DIR)/frac_main.o: frac/src/frac_main.cpp frac/include/frac_rv32_spine.h frac/include/frac_cavity.h | $(BUILD_DIR)
	$(CXX) $(CXXFLAGS) -c $< -o $@

$(BUILD_DIR)/frac_metal_cavity.o: frac/src/frac_metal_cavity.mm frac/include/frac_cavity.h frac/include/frac_pass_h_tables.h | $(BUILD_DIR)
	$(CXX) $(CXXFLAGS) -fobjc-arc -c $< -o $@

$(ENGINE): $(COMMON_OBJS) $(METAL_OBJS)
	$(CXX) $(CXXFLAGS) $^ -o $@ $(LDFLAGS)

host: $(ENGINE)

workloads:
	@bash frac/tools/build_rv32_workloads.sh

bench-metal: $(ENGINE)
	OMARCHY_PATH="$(CURDIR)" $(ENGINE) bench-metal --pages 4096 --depth 128

verify: all
	OMARCHY_PATH="$(CURDIR)" $(ENGINE) verify --receipt "$(CURDIR)/receipts/FRAC-E2E-RECEIPT.json"

clean:
	rm -rf $(BUILD_DIR)/*.o $(ENGINE) $(BUILD_DIR)/*.fracsnap $(BUILD_DIR)/*.ppm
