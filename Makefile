# Host-side unit tests for the hardware-independent parts of Mini-OS
# (scheduler, timing, kernel, application framework, app logic).
#
#   make test            build and run the tests
#   make test SANITIZE=1 also enable AddressSanitizer + UBSan (Linux/macOS)
#   make clean
#
# Firmware builds use arduino-cli; see README.md.

CXX ?= g++
CXXFLAGS ?= -std=c++17 -O1 -g -Wall -Wextra -Werror -Wno-missing-field-initializers
CPPFLAGS += -Isketch/src -Itests

ifeq ($(SANITIZE),1)
CXXFLAGS += -fsanitize=address,undefined -fno-omit-frame-pointer -fno-sanitize-recover=all
LDFLAGS += -fsanitize=address,undefined
endif

SRC := sketch/src/kernel/scheduler.cpp \
       sketch/src/kernel/kernel.cpp \
       sketch/src/framework/app_manager.cpp \
       $(wildcard tests/*.cpp)

BIN := build/host/minios_tests

.PHONY: test clean

test: $(BIN)
	./$(BIN)

$(BIN): $(SRC) $(wildcard sketch/src/*/*.h sketch/src/*/*/*.h tests/*.h)
	@mkdir -p $(dir $@)
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) $(SRC) -o $@ $(LDFLAGS)

clean:
	rm -rf build/host
