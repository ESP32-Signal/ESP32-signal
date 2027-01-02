CXXFLAGS += -std=c++14 -Wall -Wextra -Iinclude -Isrc/rail
OUT := .pio/host
SUITES := console foundation local frame bus direction routes panel sections

.PHONY: check
check: $(addprefix $(OUT)/,$(SUITES))
	python3 -B -m unittest discover -s test -p "test_*.py"
	@set -e; for suite in $^; do "$$suite"; done

$(OUT)/foundation: test/foundation.cpp test/simulation.h $(wildcard src/rail/*.h) src/rail/config.cpp src/rail/profiles.cpp
	@mkdir -p $(OUT)
	$(CXX) $(CXXFLAGS) -Werror $< src/rail/config.cpp src/rail/profiles.cpp -o $@

LOCAL := $(filter-out src/rail/main.cpp src/rail/bench.cpp src/rail/bus_bench.cpp src/rail/panel_bench.cpp src/rail/esp_bus.cpp,$(wildcard src/rail/*.cpp))
$(OUT)/local $(OUT)/bus $(OUT)/direction $(OUT)/routes $(OUT)/panel $(OUT)/sections: $(OUT)/%: test/%.cpp $(wildcard test/*.h) $(wildcard src/rail/*.h) $(LOCAL)
	@mkdir -p $(OUT)
	$(CXX) $(CXXFLAGS) -Werror $< $(LOCAL) -o $@

$(OUT)/frame: test/frame.cpp src/rail/frame.cpp src/rail/frame.h src/rail/types.h
	@mkdir -p $(OUT)
	$(CXX) $(CXXFLAGS) -Werror $< src/rail/frame.cpp -o $@

$(OUT)/console: test/console.cpp include/serial_debug.h
	@mkdir -p $(OUT)
	$(CXX) $(CXXFLAGS) -Werror $< -o $@

.PHONY: check-gui
check-gui:
	QT_QPA_PLATFORM=offscreen QT_QUICK_BACKEND=software python3 -B -m unittest discover -s test -p 'gui_panel.py'
