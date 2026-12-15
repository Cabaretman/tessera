# Simulator build rules.

TSIM_DIR  := sim/tsim
TSIM_OUT  := $(BUILD)/tsim
TSIM_LIB  := bus hart elf
TSIM_OBJS := $(addprefix $(TSIM_OUT)/,$(addsuffix .o,$(TSIM_LIB)))

CC        ?= cc
SIM_CFLAGS := -std=c11 -O2 -g -Wall -Wextra -Werror -pedantic -MMD -MP

.PHONY: tsim test-tsim
tsim: $(TSIM_OUT)/tsim

$(TSIM_OUT)/%.o: $(TSIM_DIR)/%.c
	@mkdir -p $(@D)
	@echo "CC    $<"
	@$(CC) $(SIM_CFLAGS) -c -o $@ $<

$(TSIM_OUT)/tsim: $(TSIM_OBJS) $(TSIM_OUT)/main.o
	@echo "LD    $@"
	@$(CC) -o $@ $^

$(TSIM_OUT)/tests/%.o: $(TSIM_DIR)/tests/%.c
	@mkdir -p $(@D)
	@echo "CC    $<"
	@$(CC) $(SIM_CFLAGS) -c -o $@ $<

$(TSIM_OUT)/test_tsim: $(TSIM_OBJS) $(TSIM_OUT)/tests/test_tsim.o
	@echo "LD    $@"
	@$(CC) -o $@ $^

test-tsim: $(TSIM_OUT)/test_tsim $(TSIM_OUT)/tsim
	@$(TSIM_OUT)/test_tsim

-include $(wildcard $(TSIM_OUT)/*.d $(TSIM_OUT)/tests/*.d)
