# Lockstep co-simulation: ts_core under Verilator against tsim.

COSIM_DIR := sim/cosim
COSIM_OUT := $(BUILD)/cosim
COSIM_BIN := $(COSIM_OUT)/cosim
COSIM_MAX_CYCLES ?= 1000000

.PHONY: cosim test-cosim
cosim: $(COSIM_BIN)

$(COSIM_BIN): $(CORE_SRCS) $(COSIM_DIR)/cosim.cpp $(TSIM_OBJS)
	@mkdir -p $(COSIM_OUT)
	@echo "VLT   cosim"
	@$(VERILATOR) --cc --exe --build -j $(JOBS) $(VLT_FLAGS) \
	  --top-module ts_core --prefix Vdut -Mdir $(COSIM_OUT) -o cosim \
	  -CFLAGS "-O2 -std=c++17 -I$(abspath $(TSIM_DIR))" \
	  $(CORE_SRCS) $(abspath $(COSIM_DIR)/cosim.cpp) $(abspath $(TSIM_OBJS)) \
	  > $(COSIM_OUT).log 2>&1 || { cat $(COSIM_OUT).log; exit 1; }

# The ISA suite on the RTL core, every retirement checked against tsim.
test-cosim: $(ISA_ELFS) $(COSIM_BIN)
	$(call run_elfs,cosim,$(COSIM_BIN) --max-cycles=$(COSIM_MAX_CYCLES))
