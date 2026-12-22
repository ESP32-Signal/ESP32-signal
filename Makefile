CXXFLAGS += -std=c++14 -Wall -Wextra -Iinclude -Isrc/rail
OUT := .pio/host
LEGACY := $(addprefix src/,axle_counter.cpp axle_sensor.cpp bahnhof.cpp matrix.cpp pair_port.cpp protocol.cpp)
TESTS := $(addprefix $(OUT)/,axle bahnhof matrix protocol)

.PHONY: check legacy
check: legacy $(OUT)/foundation
	$(OUT)/foundation

legacy: $(TESTS)
	@set -e; for suite in $^; do "$$suite"; done

$(OUT)/%: test/%_test.cpp $(LEGACY) $(wildcard include/*.h)
	@mkdir -p $(OUT)
	$(CXX) $(CXXFLAGS) $< $(LEGACY) -o $@

$(OUT)/foundation: test/foundation.cpp test/simulation.h $(wildcard src/rail/*.h) src/rail/config.cpp
	@mkdir -p $(OUT)
	$(CXX) $(CXXFLAGS) -Werror $< src/rail/config.cpp -o $@
