# Laptop tests for the pure-C components (no ESP32 needed).
#   make          build and run every test
#   make clean
# Each test_<name>.c is linked with components/<name>/<name>.c, scan_map.c
# (most components use it) and any LINK_<name> extras below. Add a name to
# TESTS when its test exists.

CC      ?= gcc
CFLAGS  ?= -std=c11 -Wall -Wextra -Werror -g -O0
LDLIBS  := -lm
COMP    := ../components
BUILD   := build
INCS    := $(foreach c,scan_map sweep_plan target_track mode_fsm lock_loop proto_fmt,-I$(COMP)/$(c)/include)

TESTS   := scan_map sweep_plan target_track mode_fsm lock_loop scenes proto_fmt
# I1: the pure maths of the hardware drivers (components/<d>/<d>_calc.c, no IDF code).
# The driver headers include esp_err.h, which stubs/ replaces on the laptop.
CALC    := hcsr04 servo joystick button
CALC_INCS := -Istubs $(foreach c,$(CALC),-I$(COMP)/$(c)/include)

.PHONY: all run clean check-headers shim roundtrip
all: check-headers run roundtrip

$(BUILD):
	mkdir -p $(BUILD)

# Every pure component must compile without ESP-IDF
check-headers:
	@for c in scan_map sweep_plan target_track mode_fsm lock_loop proto_fmt; do \
	  $(CC) $(CFLAGS) -Wno-pedantic $(INCS) -fsyntax-only $(COMP)/$$c/$$c.c || exit 1; done
	@for c in $(CALC); do \
	  $(CC) $(CFLAGS) -Wno-pedantic $(INCS) $(CALC_INCS) -fsyntax-only $(COMP)/$$c/$${c}_calc.c || exit 1; done
	@$(CC) $(CFLAGS) -Wno-pedantic $(INCS) -I../main -fsyntax-only ../main/scan_calc.c || exit 1
	@echo "Pure components compile on the laptop."

# Components each test links: its own (if there is one), scan_map, and the
# extras listed here. test_scenes is not a component: it replays S2 logs.
LINK_lock_loop := sweep_plan target_track
LINK_scenes    := target_track
LINK_proto_fmt := target_track mode_fsm
srcs = $(foreach c,$(sort scan_map $(filter-out scenes,$(1)) $(LINK_$(1))),$(COMP)/$(c)/$(c).c)

.SECONDEXPANSION:
$(BUILD)/test_%: test_%.c $$(call srcs,$$*) test_util.h | $(BUILD)
	$(CC) $(CFLAGS) $(INCS) $< $(call srcs,$*) -o $@ $(LDLIBS)

# test_<d>_calc links components/<d>/<d>_calc.c only. One explicit rule per driver:
# a pattern rule can't, because the % would have to appear twice in the path.
CALC_BINS := $(foreach c,$(CALC),$(BUILD)/test_$(c)_calc)
$(BUILD)/test_hcsr04_calc: test_hcsr04_calc.c $(COMP)/hcsr04/hcsr04_calc.c test_util.h stubs/esp_err.h | $(BUILD)
	$(CC) $(CFLAGS) $(INCS) $(CALC_INCS) test_hcsr04_calc.c $(COMP)/hcsr04/hcsr04_calc.c -o $@ $(LDLIBS)
$(BUILD)/test_servo_calc: test_servo_calc.c $(COMP)/servo/servo_calc.c test_util.h stubs/esp_err.h | $(BUILD)
	$(CC) $(CFLAGS) $(INCS) $(CALC_INCS) test_servo_calc.c $(COMP)/servo/servo_calc.c -o $@ $(LDLIBS)
$(BUILD)/test_button_calc: test_button_calc.c $(COMP)/button/button_calc.c test_util.h stubs/esp_err.h | $(BUILD)
	$(CC) $(CFLAGS) $(INCS) $(CALC_INCS) test_button_calc.c $(COMP)/button/button_calc.c -o $@ $(LDLIBS)
$(BUILD)/test_joystick_calc: test_joystick_calc.c $(COMP)/joystick/joystick_calc.c test_util.h stubs/esp_err.h | $(BUILD)
	$(CC) $(CFLAGS) $(INCS) $(CALC_INCS) test_joystick_calc.c $(COMP)/joystick/joystick_calc.c -o $@ $(LDLIBS)

# I-phase: scan_task's pure arithmetic (main/scan_calc.c; types from mode_fsm / scan_map).
MAIN    := ../main
$(BUILD)/test_scan_calc: test_scan_calc.c $(MAIN)/scan_calc.c $(MAIN)/scan_calc.h test_util.h | $(BUILD)
	$(CC) $(CFLAGS) $(INCS) -I$(MAIN) test_scan_calc.c $(MAIN)/scan_calc.c -o $@ $(LDLIBS)

run: $(addprefix $(BUILD)/test_,$(TESTS)) $(CALC_BINS) $(BUILD)/test_scan_calc
	@for t in $^; do echo "== $$t"; ./$$t || exit 1; done
	@echo "All host tests passed ($(words $(TESTS) $(CALC_BINS) scan_calc) suites)."

# I3 round trip: proto_sample (the real proto_fmt) writes every line type and
# tools/test_proto_roundtrip.py parses them with tools/radar_model.py. Needs the
# project venv (numpy/matplotlib via radar_model); skipped with a message without it.
PY ?= ../.venv/bin/python
$(BUILD)/proto_sample: proto_sample.c $(foreach c,proto_fmt mode_fsm target_track scan_map,$(COMP)/$(c)/$(c).c) | $(BUILD)
	$(CC) $(CFLAGS) $(INCS) proto_sample.c $(foreach c,proto_fmt mode_fsm target_track scan_map,$(COMP)/$(c)/$(c).c) -o $@ $(LDLIBS)
roundtrip: $(BUILD)/proto_sample
	@if [ -x $(PY) ]; then $(PY) ../tools/test_proto_roundtrip.py; \
	 else echo "roundtrip SKIPPED: no $(PY) (python3 -m venv ../.venv && ../.venv/bin/pip install -r ../requirements.txt)"; fi

# sim/lock_sim.py (S3) loads the real components through this shared library.
SHIM_SRCS := lock_shim.c $(foreach c,scan_map sweep_plan target_track lock_loop,$(COMP)/$(c)/$(c).c)
shim: $(BUILD)/liblock_shim.so
$(BUILD)/liblock_shim.so: $(SHIM_SRCS) | $(BUILD)
	$(CC) $(CFLAGS) -O2 -fPIC -shared $(INCS) $(SHIM_SRCS) -o $@ $(LDLIBS)

clean:
	rm -rf $(BUILD)
