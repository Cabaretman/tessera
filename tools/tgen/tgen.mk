# Random programs from tgen, run on the core under cosim.
#
#   RAND_SEED    seed for the whole batch (default TB_SEED, else 1)
#   RAND_COUNT   number of programs (default 200)
#   RAND_LEN     approximate body length (default 400)
#
# A batch lives in its own directory named after these, so changing
# any of them generates a new batch rather than mixing two.

PYTHON     ?= python3
RAND_SEED  ?= $(or $(TB_SEED),1)
RAND_COUNT ?= 200
RAND_LEN   ?= 400

TGEN      := tools/tgen/tgen.py
RAND_OUT  := $(BUILD)/sw/random/s$(RAND_SEED)-n$(RAND_COUNT)-l$(RAND_LEN)
RAND_NAMES := $(shell seq -f 'p%03g' 0 $$(($(RAND_COUNT) - 1)))
RAND_SRCS := $(addprefix $(RAND_OUT)/,$(addsuffix .S,$(RAND_NAMES)))
RAND_ELFS := $(RAND_SRCS:.S=.elf)

.PHONY: random test-random
random: $(RAND_ELFS)

$(RAND_OUT)/.generated: $(TGEN)
	@mkdir -p $(@D)
	@echo "TGEN  $(RAND_OUT) ($(RAND_COUNT) programs)"
	@$(PYTHON) $(TGEN) --seed $(RAND_SEED) --count $(RAND_COUNT) \
	  --length $(RAND_LEN) --outdir $(RAND_OUT)
	@touch $@

$(RAND_SRCS): $(RAND_OUT)/.generated ;

$(RAND_OUT)/%.elf: $(RAND_OUT)/%.S $(ISA_DEPS)
	@$(RISCV_CC) $(ISA_CFLAGS) -o $@ $(ISA_DIR)/common/crt0.S $<

test-random: $(RAND_ELFS) $(COSIM_BIN)
	$(call run_elfs,random,$(COSIM_BIN) --max-cycles=$(COSIM_MAX_CYCLES),$(RAND_ELFS))
