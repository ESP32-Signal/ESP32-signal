CXXFLAGS += -std=c++14 -Wall -Wextra -Iinclude -Isrc/rail
OUT := .pio/host
LEGACY := $(addprefix src/,axle_counter.cpp axle_sensor.cpp bahnhof.cpp matrix.cpp pair_port.cpp protocol.cpp)
TESTS := $(addprefix $(OUT)/,axle bahnhof matrix protocol)

.PHONY: check legacy
check: legacy $(OUT)/foundation $(OUT)/local $(OUT)/frame $(OUT)/bus $(OUT)/direction $(OUT)/routes $(OUT)/panel $(OUT)/sections
	$(OUT)/foundation
	$(OUT)/local
	$(OUT)/frame
	$(OUT)/bus
	$(OUT)/direction
	$(OUT)/routes
	$(OUT)/panel
	$(OUT)/sections

legacy: $(TESTS)
	@set -e; for suite in $^; do "$$suite"; done

$(OUT)/%: test/%_test.cpp $(LEGACY) $(wildcard include/*.h)
	@mkdir -p $(OUT)
	$(CXX) $(CXXFLAGS) $< $(LEGACY) -o $@

$(OUT)/foundation: test/foundation.cpp test/simulation.h $(wildcard src/rail/*.h) src/rail/config.cpp src/rail/profiles.cpp
	@mkdir -p $(OUT)
	$(CXX) $(CXXFLAGS) -Werror $< src/rail/config.cpp src/rail/profiles.cpp -o $@

LOCAL := $(filter-out src/rail/main.cpp src/rail/bench.cpp src/rail/bus_bench.cpp src/rail/esp_bus.cpp,$(wildcard src/rail/*.cpp))
$(OUT)/local $(OUT)/bus $(OUT)/direction $(OUT)/routes $(OUT)/panel $(OUT)/sections: $(OUT)/%: test/%.cpp test/wire.h test/line_fixture.h test/network.h test/simulation.h $(wildcard src/rail/*.h) $(LOCAL)
	@mkdir -p $(OUT)
	$(CXX) $(CXXFLAGS) -Werror $< $(LOCAL) -o $@

$(OUT)/frame: test/frame.cpp src/rail/frame.cpp src/rail/frame.h src/rail/types.h
	@mkdir -p $(OUT)
	$(CXX) $(CXXFLAGS) -Werror $< src/rail/frame.cpp -o $@
