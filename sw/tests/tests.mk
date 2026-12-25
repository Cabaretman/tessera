# Bare-metal ISA tests. Each sw/tests/<suite>/<name>.S builds to one
# ELF that reports pass or fail through the syscon EXIT register.

RISCV_PREFIX ?= riscv64-unknown-elf-
RISCV_CC     := $(RISCV_PREFIX)gcc

ISA_DIR    := sw/tests
ISA_OUT    := $(BUILD)/sw/tests
ISA_CFLAGS := -march=rv32im_zicsr_zifencei -mabi=ilp32 -mno-relax \
              -nostdlib -nostartfiles -static -Wl,--no-warn-rwx-segments \
              -T $(ISA_DIR)/common/link.ld -I $(ISA_DIR)/common
ISA_MAX_INSNS ?= 100000

ISA_SUITES := rv32i rv32m zicsr trap irq
ISA_SRCS := $(sort $(foreach s,$(ISA_SUITES),$(wildcard $(ISA_DIR)/$(s)/*.S)))
ISA_ELFS := $(patsubst $(ISA_DIR)/%.S,$(ISA_OUT)/%.elf,$(ISA_SRCS))
ISA_DEPS := $(ISA_DIR)/common/crt0.S $(ISA_DIR)/common/test.h \
            $(ISA_DIR)/common/link.ld

.PHONY: isa test-isa
isa: $(ISA_ELFS)

$(ISA_OUT)/%.elf: $(ISA_DIR)/%.S $(ISA_DEPS)
	@mkdir -p $(@D)
	@echo "AS    $<"
	@$(RISCV_CC) $(ISA_CFLAGS) -o $@ $(ISA_DIR)/common/crt0.S $<

# $(call run_elfs,<label>,<command>[,<elfs>]) runs <command> on each ELF,
# the ISA suite by default. A test passes when the command exits 0. A
# failing case writes its number to EXIT and the simulator stays quiet;
# anything else (an exception, a runaway test, a lockstep mismatch)
# makes the simulator print the reason on stderr, which is shown
# instead.
define run_elfs
	@fail=0; \
	for elf in $(or $(3),$(ISA_ELFS)); do \
	  name=$${elf%.elf}; \
	  err=$$($(2) $$elf 2>&1 >/dev/null); \
	  rc=$$?; \
	  if [ $$rc -ne 0 ]; then \
	    fail=1; \
	    if [ -n "$$err" ]; then echo "FAIL  $$name: $$err"; \
	    else echo "FAIL  $$name: case $$rc"; fi; \
	  fi; \
	done; \
	if [ $$fail -ne 0 ]; then exit 1; fi; \
	echo "[$(1)] PASS ($(words $(or $(3),$(ISA_ELFS))) programs)"
endef

test-isa: $(ISA_ELFS) $(TSIM_OUT)/tsim
	$(call run_elfs,isa,$(TSIM_OUT)/tsim --max-insns=$(ISA_MAX_INSNS))
