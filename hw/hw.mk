# Hardware build rules: RTL lint and Verilator unit testbenches.

RTL_DIR := hw/rtl
TB_DIR  := hw/tb

CORE_PKG  := $(RTL_DIR)/core/ts_pkg.sv
CORE_SRCS := $(CORE_PKG) $(filter-out $(CORE_PKG),$(sort $(wildcard $(RTL_DIR)/core/*.sv)))

VLT_WARN  := -Wall
VLT_FLAGS := $(VLT_WARN) --x-assign unique --x-initial unique

TB_CFLAGS := -O1 -std=c++17 -I$(abspath $(TB_DIR)/common)

# Unit testbenches. Each entry <unit> has:
#   $(TB_DIR)/<unit>/tb_<unit>.cpp     C++ test
#   TB_TOP_<unit>                      top-level module under test
#   TB_SRCS_<unit>                     SystemVerilog sources
# and optionally:
#   TB_CFLAGS_<unit>                   extra C++ flags
#   TB_LIBS_<unit>                     extra objects to link
TB_UNITS := alu regfile immgen branch decoder mul core

TB_TOP_alu      := ts_alu
TB_SRCS_alu     := $(CORE_PKG) $(RTL_DIR)/core/ts_alu.sv

TB_TOP_regfile  := ts_regfile
TB_SRCS_regfile := $(RTL_DIR)/core/ts_regfile.sv

TB_TOP_immgen   := ts_immgen
TB_SRCS_immgen  := $(CORE_PKG) $(RTL_DIR)/core/ts_immgen.sv

TB_TOP_mul      := ts_mul
TB_SRCS_mul     := $(CORE_PKG) $(RTL_DIR)/core/ts_mul.sv

TB_TOP_branch   := ts_branch
TB_SRCS_branch  := $(CORE_PKG) $(RTL_DIR)/core/ts_branch.sv

TB_TOP_decoder  := tb_decoder_top
TB_SRCS_decoder := $(CORE_PKG) $(RTL_DIR)/core/ts_immgen.sv \
                   $(RTL_DIR)/core/ts_decoder.sv \
                   $(TB_DIR)/decoder/tb_decoder_top.sv

# The core testbench links tsim's hart and bus as its reference model.
TB_TOP_core     := ts_core
TB_SRCS_core    := $(CORE_SRCS)
TB_CFLAGS_core  := -I$(abspath $(TSIM_DIR))
TB_LIBS_core    := $(TSIM_OBJS)

TB_BINS := $(foreach u,$(TB_UNITS),$(BUILD)/tb/$(u)/Vdut)

# Every core module that can stand alone as a top is linted on its own.
LINT_TOPS := ts_alu ts_regfile ts_immgen ts_branch ts_decoder ts_mul ts_core

lint:
	@set -e; for top in $(LINT_TOPS); do \
	  echo "LINT  $$top"; \
	  $(VERILATOR) --lint-only $(VLT_WARN) --top-module $$top $(CORE_SRCS); \
	done

define tb_rule
$(BUILD)/tb/$(1)/Vdut: $$(TB_SRCS_$(1)) $$(TB_LIBS_$(1)) $(TB_DIR)/$(1)/tb_$(1).cpp $(wildcard $(TB_DIR)/common/*.h)
	@mkdir -p $(BUILD)/tb
	@echo "VLT   $(1)"
	@$(VERILATOR) --cc --exe --build -j $(JOBS) $(VLT_FLAGS) \
	  --top-module $$(TB_TOP_$(1)) --prefix Vdut -Mdir $(BUILD)/tb/$(1) -o Vdut \
	  -CFLAGS "$(TB_CFLAGS) $$(TB_CFLAGS_$(1))" \
	  $$(TB_SRCS_$(1)) $(abspath $(TB_DIR)/$(1)/tb_$(1).cpp) $$(abspath $$(TB_LIBS_$(1))) > $(BUILD)/tb/$(1).log 2>&1 \
	  || { cat $(BUILD)/tb/$(1).log; exit 1; }
endef

$(foreach u,$(TB_UNITS),$(eval $(call tb_rule,$(u))))

.PHONY: tb-build test-hw $(addprefix test-,$(TB_UNITS))
tb-build: $(TB_BINS)

$(addprefix test-,$(TB_UNITS)): test-%: $(BUILD)/tb/%/Vdut
	@$<

test-hw: tb-build
	@set -e; for u in $(TB_UNITS); do $(BUILD)/tb/$$u/Vdut; done
