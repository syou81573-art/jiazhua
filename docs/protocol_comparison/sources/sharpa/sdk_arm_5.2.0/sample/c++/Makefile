# Makefile for Sharpa sample programs (ARM cross-compilation)
# Usage: make TOOLCHAIN_ROOT=/path/to/toolchain [target]
# Tactile examples need OpenCV for the target: set OPENCV_CFLAGS / OPENCV_LIBS if pkg-config is not set up.

ifeq ($(TOOLCHAIN_ROOT),)
    $(error Error: TOOLCHAIN_ROOT is not set. Please provide the toolchain root path: make TOOLCHAIN_ROOT=/path/to/toolchain)
endif

TOOLCHAIN_CXX = $(TOOLCHAIN_ROOT)/bin/aarch64-linux-gnu-g++
ifeq ($(shell test -f $(TOOLCHAIN_CXX) && echo "exists"),)
    $(error Error: Cross-compiler not found at $(TOOLCHAIN_CXX). Please check TOOLCHAIN_ROOT path.)
endif

CXX = $(TOOLCHAIN_CXX)
CXXFLAGS = -std=c++17 -g -O0 -Wall -Wextra -DDEBUG -D_DEBUG
BUILD_DIR = build/

OPENCV_CFLAGS ?= $(shell pkg-config --cflags opencv4 2>/dev/null || pkg-config --cflags opencv)
OPENCV_LIBS ?= $(shell pkg-config --libs opencv4 2>/dev/null || pkg-config --libs opencv)

INCLUDE_DIR = /opt/sharpa-wave-sdk/include
LIB_DIR = /opt/sharpa-wave-sdk/lib
LIBS = -lsharpa-wave-sdk

CHECK_LIB = $(shell if [ -f "$(LIB_DIR)/libsharpa-wave-sdk.so" ]; then echo "exists"; fi)
CHECK_INCLUDE = $(shell if [ -f "$(INCLUDE_DIR)/SharpaWaveSDK.h" ]; then echo "exists"; fi)

ifeq ($(CHECK_LIB),)
    $(error Error: Library not found at $(LIB_DIR)/libsharpa-wave-sdk.so (install sharpa-wave-sdk deb on device or adjust LIB_DIR))
endif

ifeq ($(CHECK_INCLUDE),)
    $(error Error: Header not found at $(INCLUDE_DIR)/SharpaWaveSDK.h)
endif

$(info Using SDK paths: $(LIB_DIR) and $(INCLUDE_DIR))

ABS_INCLUDE_DIR = $(shell if [ -d "$(INCLUDE_DIR)" ]; then realpath $(INCLUDE_DIR); else echo "$(INCLUDE_DIR)"; fi)
ABS_LIB_DIR = $(shell if [ -d "$(LIB_DIR)" ]; then realpath $(LIB_DIR); else echo "$(LIB_DIR)"; fi)

$(info Build Configuration:)
$(info   Toolchain Root: $(TOOLCHAIN_ROOT))
$(info   Cross-compiler: $(TOOLCHAIN_CXX))
$(info   Include Directory: $(INCLUDE_DIR) -> $(ABS_INCLUDE_DIR))
$(info   Library Directory: $(LIB_DIR) -> $(ABS_LIB_DIR))

TACTILE_COMMON = tactile_sample_common.hpp
TARGET_FETCH = $(BUILD_DIR)/sharpa_tactile_fetch
SOURCE_FETCH = sharpa_tactile_fetch.cc
TARGET_CB = $(BUILD_DIR)/sharpa_tactile_callback
SOURCE_CB = sharpa_tactile_callback.cc
TARGET_OFFLINE = $(BUILD_DIR)/sharpa_tactile_offline_stream
SOURCE_OFFLINE = sharpa_tactile_offline_stream.cc
TARGET_ESKIN_FETCH = $(BUILD_DIR)/sharpa_eskin_fetch
SOURCE_ESKIN_FETCH = sharpa_eskin_fetch.cc
TARGET_ESKIN_CB = $(BUILD_DIR)/sharpa_eskin_callback
SOURCE_ESKIN_CB = sharpa_eskin_callback.cc
TARGET_W02 = $(BUILD_DIR)/sharpa_eskin_w02_interactive
SOURCE_W02 = sharpa_eskin_w02_interactive.cc
TARGET2 = $(BUILD_DIR)/sharpa_wave_example
SOURCE2 = sharpa_wave_example.cc

TOOLCHAIN_LIB_DIR = $(TOOLCHAIN_ROOT)/aarch64-linux-gnu/lib64
LDFLAGS = -Wl,--allow-multiple-definition -rdynamic -Wl,-rpath,$(ABS_LIB_DIR) -Wl,-rpath-link,$(TOOLCHAIN_LIB_DIR) -Wl,--allow-shlib-undefined -lpthread

ifneq ($(strip $(OPENCV_LIBS)),)
  TACTILE_BINS = $(TARGET_FETCH) $(TARGET_CB) $(TARGET_OFFLINE)
  W02_BINS = $(TARGET_W02)
  # Legacy eskin fetch/callback stay repo-only. Use: make eskin
  ESKIN_BINS = $(if $(wildcard $(SOURCE_ESKIN_FETCH)),$(TARGET_ESKIN_FETCH) $(TARGET_ESKIN_CB),)
else
  TACTILE_BINS =
  W02_BINS =
  ESKIN_BINS =
  $(info OpenCV not found via pkg-config: skipping tactile binaries on ARM. Set OPENCV_CFLAGS and OPENCV_LIBS to build them.)
endif

all: $(BUILD_DIR) $(TACTILE_BINS) $(W02_BINS) $(TARGET2)

$(BUILD_DIR):
	@mkdir -p $(BUILD_DIR)

$(TARGET_FETCH): $(SOURCE_FETCH) $(TACTILE_COMMON) | $(BUILD_DIR)
	@echo "Building sharpa_tactile_fetch for ARM..."
	$(CXX) $(CXXFLAGS) $(OPENCV_CFLAGS) $(SOURCE_FETCH) \
		-L$(ABS_LIB_DIR) $(LIBS) $(OPENCV_LIBS) \
		-I$(ABS_INCLUDE_DIR) \
		-L$(TOOLCHAIN_LIB_DIR) \
		$(LDFLAGS) \
		-o $(TARGET_FETCH)
	@echo "✓ sharpa_tactile_fetch (ARM)"
	@file $(TARGET_FETCH)

$(TARGET_CB): $(SOURCE_CB) $(TACTILE_COMMON) | $(BUILD_DIR)
	@echo "Building sharpa_tactile_callback for ARM..."
	$(CXX) $(CXXFLAGS) $(OPENCV_CFLAGS) $(SOURCE_CB) \
		-L$(ABS_LIB_DIR) $(LIBS) $(OPENCV_LIBS) \
		-I$(ABS_INCLUDE_DIR) \
		-L$(TOOLCHAIN_LIB_DIR) \
		$(LDFLAGS) \
		-o $(TARGET_CB)
	@echo "✓ sharpa_tactile_callback (ARM)"
	@file $(TARGET_CB)

$(TARGET_OFFLINE): $(SOURCE_OFFLINE) | $(BUILD_DIR)
	@echo "Building sharpa_tactile_offline_stream for ARM..."
	$(CXX) $(CXXFLAGS) $(OPENCV_CFLAGS) $(SOURCE_OFFLINE) \
		-L$(ABS_LIB_DIR) $(LIBS) $(OPENCV_LIBS) \
		-I$(ABS_INCLUDE_DIR) \
		-L$(TOOLCHAIN_LIB_DIR) \
		$(LDFLAGS) \
		-o $(TARGET_OFFLINE)
	@echo "✓ sharpa_tactile_offline_stream (ARM)"
	@file $(TARGET_OFFLINE)

$(TARGET_ESKIN_FETCH): $(SOURCE_ESKIN_FETCH) eskin_opencv_view.hpp eskin_display_layout_data.hpp | $(BUILD_DIR)
	@echo "Building sharpa_eskin_fetch for ARM..."
	$(CXX) $(CXXFLAGS) $(OPENCV_CFLAGS) $(SOURCE_ESKIN_FETCH) \
		-L$(ABS_LIB_DIR) $(LIBS) $(OPENCV_LIBS) \
		-I$(ABS_INCLUDE_DIR) \
		-L$(TOOLCHAIN_LIB_DIR) \
		$(LDFLAGS) \
		-o $(TARGET_ESKIN_FETCH)
	@echo "✓ sharpa_eskin_fetch (ARM)"
	@file $(TARGET_ESKIN_FETCH)

$(TARGET_ESKIN_CB): $(SOURCE_ESKIN_CB) eskin_opencv_view.hpp eskin_display_layout_data.hpp | $(BUILD_DIR)
	@echo "Building sharpa_eskin_callback for ARM..."
	$(CXX) $(CXXFLAGS) $(OPENCV_CFLAGS) $(SOURCE_ESKIN_CB) \
		-L$(ABS_LIB_DIR) $(LIBS) $(OPENCV_LIBS) \
		-I$(ABS_INCLUDE_DIR) \
		-L$(TOOLCHAIN_LIB_DIR) \
		$(LDFLAGS) \
		-o $(TARGET_ESKIN_CB)
	@echo "✓ sharpa_eskin_callback (ARM)"
	@file $(TARGET_ESKIN_CB)

$(TARGET_W02): $(SOURCE_W02) | $(BUILD_DIR)
	@echo "Building sharpa_eskin_w02_interactive for ARM..."
	$(CXX) $(CXXFLAGS) $(OPENCV_CFLAGS) $(SOURCE_W02) \
		-L$(ABS_LIB_DIR) $(LIBS) $(OPENCV_LIBS) \
		-I$(ABS_INCLUDE_DIR) \
		-L$(TOOLCHAIN_LIB_DIR) \
		$(LDFLAGS) \
		-o $(TARGET_W02)
	@echo "✓ sharpa_eskin_w02_interactive (ARM)"
	@file $(TARGET_W02)

$(TARGET2): $(SOURCE2) | $(BUILD_DIR)
	@echo "Building sharpa_wave_example for ARM..."
	$(CXX) $(CXXFLAGS) $(SOURCE2) \
		-L$(ABS_LIB_DIR) $(LIBS) \
		-I$(ABS_INCLUDE_DIR) \
		-L$(TOOLCHAIN_LIB_DIR) \
		$(LDFLAGS) \
		-o $(TARGET2)
	@echo "✓ sharpa_wave_example built successfully for ARM"
	@file $(TARGET2)

tactile: $(BUILD_DIR)
ifeq ($(strip $(OPENCV_LIBS)),)
	$(error Tactile examples need OpenCV: set OPENCV_CFLAGS and OPENCV_LIBS for your sysroot)
endif
	@$(MAKE) $(TARGET_FETCH) $(TARGET_CB) $(TARGET_OFFLINE)

eskin: $(BUILD_DIR)
ifeq ($(wildcard $(SOURCE_ESKIN_FETCH)),)
	$(error eskin samples are not part of this SDK package)
endif
ifeq ($(strip $(OPENCV_LIBS)),)
	$(error Eskin examples need OpenCV: set OPENCV_CFLAGS and OPENCV_LIBS for your sysroot)
endif
	@$(MAKE) $(TARGET_ESKIN_FETCH) $(TARGET_ESKIN_CB)

w02: $(BUILD_DIR)
ifeq ($(strip $(OPENCV_LIBS)),)
	$(error W02 e-skin sample needs OpenCV: set OPENCV_CFLAGS and OPENCV_LIBS for your sysroot)
endif
	@$(MAKE) $(TARGET_W02)

wave: $(BUILD_DIR) $(TARGET2)

clean:
	@echo "Cleaning build directory..."
	@rm -f $(TARGET_FETCH) $(TARGET_CB) $(TARGET_OFFLINE) $(TARGET_ESKIN_FETCH) $(TARGET_ESKIN_CB) $(TARGET_W02) $(TARGET2)
	@rm -rf $(BUILD_DIR)
	@echo "✓ Clean complete"

help:
	@echo "Sharpa Sample Makefile (ARM Cross-compilation)"
	@echo "Usage: make TOOLCHAIN_ROOT=/path/to/toolchain [target]"
	@echo ""
	@echo "Targets:"
	@echo "  all      wave + tactile + W02 e-skin$(if $(ESKIN_BINS), + legacy eskin,) (opencv bins only if OPENCV_LIBS is set)"
	@echo "  tactile  fetch + callback + offline_stream (requires OPENCV_*)"
	@echo "  w02      sharpa_eskin_w02_interactive (requires OPENCV_*)"
ifneq ($(wildcard $(SOURCE_ESKIN_FETCH)),)
	@echo "  eskin    legacy eskin fetch + callback (requires OPENCV_*)"
endif
	@echo "  wave     sharpa_wave_example only"
	@echo ""

.PHONY: all tactile eskin w02 wave clean help
