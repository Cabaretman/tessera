// ts_core: five-stage in-order RV32I pipeline.
//
//   IF   PC register drives the instruction port
//   ID   instruction arrives from the port; decode, register read,
//        load-use detection, JAL redirect
//   EX   operand forwarding, ALU, branch compare, JALR/branch redirect
//   MEM  data port request
//   WB   load data arrives; alignment, extension, register write
//
// Both memory ports are synchronous: the read data for an address
// presented in cycle n is on the rdata input in cycle n+1. This is the
// timing of a single-cycle SRAM and of a cache hit, so the stages that
// consume memory data (ID for fetch, WB for loads) do not change when
// caches replace the SRAMs.
//
// Hazards:
//
//  - EX takes rs1/rs2 from MEM or WB when an older instruction there
//    writes them; WB to ID goes through the register file bypass.
//  - Load data is only available in WB, and a multiply finishes at the
//    end of MEM, so an instruction in ID that reads the destination of
//    either in EX stalls for one cycle. The instruction word is held in
//    a skid register while ID stalls, because the port has already
//    moved on to the next address.
//  - A divide holds EX until the divider finishes, 33 cycles for a
//    normal divide and one for division by zero or signed overflow.
//    IF and ID hold with it and bubbles enter MEM.
//  - JAL redirects from ID (one bubble). Taken branches, JALR and
//    FENCE.I redirect from EX and kill the instructions in IF and ID
//    (two bubbles). Fetch is static not-taken.
//
// FENCE.I refetches the next instruction after every older store has
// reached the data port, which is sufficient while instruction and
// data memory are the same array with no cache in between.
//
// CSR instructions access ts_csr from WB, so a dependent instruction
// right behind one stalls a cycle as it does after a load.
//
// Exceptions are precise and taken in WB. Each stage that can detect
// one marks the instruction and records the cause: ID for illegal
// instructions, ECALL, EBREAK and JAL to a misaligned target, EX for
// branches and JALR to a misaligned target and for misaligned loads and
// stores, WB itself for an illegal CSR access. A marked instruction has
// no effect on the way down: it does not redirect fetch, does not reach
// the data port and does not write rd. When it reaches WB, ts_csr saves
// the pc, cause and tval, every younger instruction is flushed, a store
// in MEM included, and fetch restarts at the mtvec base. MRET leaves WB
// the same way towards mepc. Both cost four bubbles.
//
// Interrupts are taken in WB as well, in place of the instruction
// there, which becomes mepc and runs again after the handler returns.
// A load or store is never interrupted in WB, because it has already
// been to the data port; the interrupt waits for the next instruction.
// Nor is WFI: it completes, so that mepc is the instruction after it.
// WFI with no enabled interrupt pending sends fetch back to itself
// instead of completing, and so waits without stalling anything.
//
// Every instruction that completes or traps appears once on the rvfi_*
// port in WB, in program order, with what it did to the register file
// and memory. The fields follow tsim's retirement record so that the
// two can be compared instruction by instruction.

module ts_core
  import ts_pkg::*;
#(
  parameter logic [31:0] BOOT_ADDR = 32'h0001_0000
) (
  input  logic        clk_i,
  input  logic        rst_ni,

  // Instruction port.
  output logic        imem_req_o,
  output logic [31:0] imem_addr_o,
  input  logic [31:0] imem_rdata_i,

  // Data port. The address is word aligned; dmem_be_o selects bytes.
  output logic        dmem_req_o,
  output logic        dmem_we_o,
  output logic [3:0]  dmem_be_o,
  output logic [31:0] dmem_addr_o,
  output logic [31:0] dmem_wdata_o,
  input  logic [31:0] dmem_rdata_i,

  // Machine timer value for the time CSR, and interrupt lines as they
  // appear in mip. The lines are level sensitive.
  input  logic [63:0] mtime_i,
  input  logic        irq_soft_i,
  input  logic        irq_timer_i,
  input  logic        irq_ext_i,

  // Retirement port.
  output logic        rvfi_valid_o,
  output logic [31:0] rvfi_pc_o,
  output logic [31:0] rvfi_insn_o,
  output logic [31:0] rvfi_next_pc_o,
  output logic [4:0]  rvfi_rd_o,        // 0 if no register is written
  output logic [31:0] rvfi_rd_wdata_o,
  output logic        rvfi_mem_valid_o,
  output logic        rvfi_mem_we_o,
  output logic [2:0]  rvfi_mem_size_o,  // bytes
  output logic [31:0] rvfi_mem_addr_o,
  output logic [31:0] rvfi_mem_data_o,  // stored, or loaded before extension
  output logic        rvfi_trap_o,      // trapped; next_pc is the handler
  output logic        rvfi_intr_o       // the trap is an interrupt
);

  // Pipeline control, driven further down.
  logic        stall;        // load-use: hold IF and ID, bubble into EX
  logic        ex_stall;     // divide busy: hold IF, ID and EX, bubble
                             // into MEM
  logic        hold;         // either: IF and ID do not advance
  logic        id_redirect;  // JAL in ID
  logic [31:0] id_target;
  logic        ex_redirect;  // taken branch, JALR or FENCE.I in EX
  logic [31:0] ex_target;
  logic        wb_flush;     // trap, MRET or WFI wait in WB: kill
                             // everything younger
  logic [31:0] wb_target;

  // ---------------------------------------------------------------------
  // IF
  // ---------------------------------------------------------------------
  logic [31:0] pc_q;

  always_ff @(posedge clk_i or negedge rst_ni) begin
    if (!rst_ni)          pc_q <= BOOT_ADDR;
    else if (wb_flush)    pc_q <= wb_target;
    else if (ex_redirect) pc_q <= ex_target;
    else if (hold)        pc_q <= pc_q;
    else if (id_redirect) pc_q <= id_target;
    else                  pc_q <= pc_q + 32'd4;
  end

  assign hold = stall || ex_stall;

  assign imem_req_o  = 1'b1;
  assign imem_addr_o = pc_q;

  // IF/ID. The instruction itself is not registered here; it is the
  // port's read data in the following cycle, or the skid register after
  // a stall. After a redirect the word arriving next is from the wrong
  // path, so ID is marked empty.
  logic        id_valid_q;
  logic [31:0] id_pc_q;
  logic        id_hold_q;
  logic [31:0] id_hold_inst_q;
  logic [31:0] id_inst;

  always_ff @(posedge clk_i or negedge rst_ni) begin
    if (!rst_ni) begin
      id_valid_q     <= 1'b0;
      id_pc_q        <= '0;
      id_hold_q      <= 1'b0;
      id_hold_inst_q <= '0;
    end else begin
      id_hold_q <= hold;
      if (hold) begin
        id_hold_inst_q <= id_inst;
      end else begin
        id_valid_q <= !(ex_redirect || id_redirect);
        id_pc_q    <= pc_q;
      end
      if (wb_flush)
        id_valid_q <= 1'b0;
    end
  end

  assign id_inst = id_hold_q ? id_hold_inst_q : imem_rdata_i;

  // ---------------------------------------------------------------------
  // ID
  // ---------------------------------------------------------------------
  ctrl_t       id_ctrl;
  logic [31:0] id_rs1_val;
  logic [31:0] id_rs2_val;

  logic        wb_we;
  logic [4:0]  wb_rd;
  logic [31:0] wb_val;

  ts_decoder u_decoder (
    .inst_i (id_inst),
    .ctrl_o (id_ctrl)
  );

  ts_regfile #(
    .BYPASS (1'b1)
  ) u_regfile (
    .clk_i     (clk_i),
    .raddr_a_i (id_ctrl.rs1),
    .rdata_a_o (id_rs1_val),
    .raddr_b_i (id_ctrl.rs2),
    .rdata_b_o (id_rs2_val),
    .we_i      (wb_we),
    .waddr_i   (wb_rd),
    .wdata_i   (wb_val)
  );

  logic        ex_valid_q;
  ctrl_t       ex_ctrl_q;

  // A load's data, a product and a CSR read value are not available for
  // forwarding until WB. rd_we is never set for x0, so no x0 check is
  // needed.
  assign stall = id_valid_q && ex_valid_q &&
                 (ex_ctrl_q.mem_re || ex_ctrl_q.mul || ex_ctrl_q.csr) &&
                 ex_ctrl_q.rd_we &&
                 ((id_ctrl.rs1_re && (id_ctrl.rs1 == ex_ctrl_q.rd)) ||
                  (id_ctrl.rs2_re && (id_ctrl.rs2 == ex_ctrl_q.rd)));

  // JAL needs no register, so its target is known in ID. A redirect
  // from EX in the same cycle is from an older instruction and wins in
  // the PC mux; the JAL itself is then killed on its way into EX. A JAL
  // to a misaligned target traps instead, and does not redirect, so no
  // misaligned address ever reaches the fetch port. The offset is even,
  // so only bit 1 can be set.
  assign id_target   = id_pc_q + id_ctrl.imm;
  assign id_redirect = id_valid_q && id_ctrl.jal && !id_target[1];

  logic       id_exc;
  exc_cause_e id_cause;

  always_comb begin
    id_exc   = 1'b1;
    id_cause = EXC_ILLEGAL;
    if (id_ctrl.illegal)                  id_cause = EXC_ILLEGAL;
    else if (id_ctrl.ecall)               id_cause = EXC_ECALL_M;
    else if (id_ctrl.ebreak)              id_cause = EXC_BREAKPOINT;
    else if (id_ctrl.jal && id_target[1]) id_cause = EXC_INST_MISALIGNED;
    else                                  id_exc   = 1'b0;
  end

  // ID/EX
  logic [31:0] ex_pc_q;
  logic [31:0] ex_inst_q;
  logic [31:0] ex_rs1_q;
  logic [31:0] ex_rs2_q;
  logic        ex_exc_q;
  exc_cause_e  ex_cause_q;

  always_ff @(posedge clk_i or negedge rst_ni) begin
    if (!rst_ni) begin
      ex_valid_q <= 1'b0;
      ex_pc_q    <= '0;
      ex_inst_q  <= '0;
      ex_ctrl_q  <= '0;
      ex_rs1_q   <= '0;
      ex_rs2_q   <= '0;
      ex_exc_q   <= 1'b0;
      ex_cause_q <= EXC_ILLEGAL;
    end else begin
      if (!ex_stall) begin
        ex_valid_q <= id_valid_q && !stall && !ex_redirect;
        ex_pc_q    <= id_pc_q;
        ex_inst_q  <= id_inst;
        ex_ctrl_q  <= id_ctrl;
        ex_rs1_q   <= id_rs1_val;
        ex_rs2_q   <= id_rs2_val;
        ex_exc_q   <= id_exc;
        ex_cause_q <= id_cause;
      end
      if (wb_flush)
        ex_valid_q <= 1'b0;
    end
  end

  // ---------------------------------------------------------------------
  // EX
  // ---------------------------------------------------------------------
  logic        mem_valid_q;
  ctrl_t       mem_ctrl_q;
  logic [31:0] mem_result_q;

  logic        fwd_mem_ok;
  logic [31:0] ex_rs1;
  logic [31:0] ex_rs2;
  logic [31:0] ex_opa;
  logic [31:0] ex_opb;
  logic [31:0] ex_alu;
  logic        ex_br_taken;
  logic [31:0] ex_pc4;
  logic [31:0] ex_result;

  // MEM holds a final result unless it is a load, a multiply or a CSR
  // access. None of these has a dependent in EX because of the stall in
  // ID, so excluding them only keeps a wrong value off the path if that
  // ever changes. MEM is the younger producer, so it wins over WB.
  assign fwd_mem_ok = mem_valid_q && mem_ctrl_q.rd_we &&
                      !mem_ctrl_q.mem_re && !mem_ctrl_q.mul &&
                      !mem_ctrl_q.csr;

  always_comb begin
    if (fwd_mem_ok && (mem_ctrl_q.rd == ex_ctrl_q.rs1))
      ex_rs1 = mem_result_q;
    else if (wb_we && (wb_rd == ex_ctrl_q.rs1))
      ex_rs1 = wb_val;
    else
      ex_rs1 = ex_rs1_q;

    if (fwd_mem_ok && (mem_ctrl_q.rd == ex_ctrl_q.rs2))
      ex_rs2 = mem_result_q;
    else if (wb_we && (wb_rd == ex_ctrl_q.rs2))
      ex_rs2 = wb_val;
    else
      ex_rs2 = ex_rs2_q;
  end

  always_comb begin
    unique case (ex_ctrl_q.opa_sel)
      OPA_PC:   ex_opa = ex_pc_q;
      OPA_ZERO: ex_opa = '0;
      default:  ex_opa = ex_rs1;
    endcase
    ex_opb = (ex_ctrl_q.opb_sel == OPB_RS2) ? ex_rs2 : ex_ctrl_q.imm;
  end

  ts_alu u_alu (
    .op_i (ex_ctrl_q.alu_op),
    .a_i  (ex_opa),
    .b_i  (ex_opb),
    .y_o  (ex_alu)
  );

  ts_branch u_branch (
    .op_i    (ex_ctrl_q.br_op),
    .a_i     (ex_rs1),
    .b_i     (ex_rs2),
    .taken_o (ex_br_taken)
  );

  assign ex_pc4 = ex_pc_q + 32'd4;

  // The divider samples its operands in the first cycle a divide spends
  // in EX, while forwarding is still valid for it; later cycles of the
  // stall see older instructions drain out of MEM and WB.
  logic        div_busy;
  logic        div_done;
  logic [31:0] div_result;
  logic        ex_div;

  assign ex_div   = ex_valid_q && ex_ctrl_q.div;
  assign ex_stall = ex_div && !div_done;

  ts_div u_div (
    .clk_i    (clk_i),
    .rst_ni   (rst_ni),
    .start_i  (ex_div && !div_busy),
    .kill_i   (wb_flush),
    .op_i     (ex_ctrl_q.div_op),
    .a_i      (ex_rs1),
    .b_i      (ex_rs2),
    .busy_o   (div_busy),
    .done_o   (div_done),
    .result_o (div_result)
  );

  // The multiplier takes its operands here and has the result in MEM.
  logic [31:0] mem_mul;

  ts_mul u_mul (
    .clk_i    (clk_i),
    .op_i     (ex_ctrl_q.mul_op),
    .a_i      (ex_rs1),
    .b_i      (ex_rs2),
    .result_o (mem_mul)
  );

  // The ALU computes branch and JALR targets. A transfer to a target
  // with bit 1 set traps instead of redirecting, as JAL does in ID; bit
  // 0 is always clear, from an even branch offset or by JALR's
  // definition.
  logic ex_taken;

  assign ex_taken    = ex_ctrl_q.jalr || ex_ctrl_q.fence_i ||
                       (ex_ctrl_q.branch && ex_br_taken);
  assign ex_target   = ex_ctrl_q.fence_i ? ex_pc4 :
                       {ex_alu[31:1], ex_alu[0] & ~ex_ctrl_q.jalr};
  assign ex_redirect = ex_valid_q && ex_taken && !ex_target[1];

  // Exceptions found here: misaligned targets, and loads and stores not
  // aligned to their size. One marked in ID takes precedence.
  logic       ex_mis_mem;
  logic       ex_exc;
  exc_cause_e ex_cause;

  always_comb begin
    unique case (ex_ctrl_q.mem_size[1:0])
      2'b00:   ex_mis_mem = 1'b0;
      2'b01:   ex_mis_mem = ex_alu[0];
      default: ex_mis_mem = (ex_alu[1:0] != 2'b00);
    endcase
    ex_mis_mem = ex_mis_mem && (ex_ctrl_q.mem_re || ex_ctrl_q.mem_we);

    ex_exc   = 1'b1;
    ex_cause = ex_cause_q;
    if (ex_exc_q)
      ex_cause = ex_cause_q;
    else if (ex_taken && ex_target[1])
      ex_cause = EXC_INST_MISALIGNED;
    else if (ex_mis_mem)
      ex_cause = ex_ctrl_q.mem_we ? EXC_STORE_MISALIGNED : EXC_LOAD_MISALIGNED;
    else
      ex_exc = 1'b0;
  end

  // A CSR instruction carries its write operand, rs1 or the immediate,
  // down to WB in the result register.
  logic [31:0] ex_csr_operand;

  assign ex_csr_operand = ex_ctrl_q.rs1_re ? ex_rs1 : ex_ctrl_q.imm;

  assign ex_result = ex_ctrl_q.div                ? div_result :
                     ex_ctrl_q.csr                ? ex_csr_operand :
                     (ex_ctrl_q.wb_sel == WB_PC4) ? ex_pc4 : ex_alu;

  // Address of the next instruction in program order, for retirement,
  // and the tval of a misaligned target. JAL redirected from ID, but the
  // ALU has its target here as well.
  logic [31:0] ex_next_pc;

  assign ex_next_pc = ex_ctrl_q.jal ? ex_alu :
                      ex_taken      ? ex_target : ex_pc4;

  // EX/MEM
  logic [31:0] mem_rs2_q;
  logic [31:0] mem_pc_q;
  logic [31:0] mem_inst_q;
  logic [31:0] mem_next_pc_q;
  logic        mem_exc_q;
  exc_cause_e  mem_cause_q;

  always_ff @(posedge clk_i or negedge rst_ni) begin
    if (!rst_ni) begin
      mem_exc_q     <= 1'b0;
      mem_cause_q   <= EXC_ILLEGAL;
      mem_valid_q  <= 1'b0;
      mem_ctrl_q   <= '0;
      mem_result_q <= '0;
      mem_rs2_q    <= '0;
      mem_pc_q      <= '0;
      mem_inst_q    <= '0;
      mem_next_pc_q <= '0;
    end else begin
      mem_valid_q  <= ex_valid_q && !ex_stall && !wb_flush;
      mem_exc_q     <= ex_exc;
      mem_cause_q   <= ex_cause;
      mem_ctrl_q   <= ex_ctrl_q;
      mem_result_q <= ex_result;
      mem_rs2_q    <= ex_rs2;
      mem_pc_q      <= ex_pc_q;
      mem_inst_q    <= ex_inst_q;
      mem_next_pc_q <= ex_next_pc;
    end
  end

  // ---------------------------------------------------------------------
  // MEM
  // ---------------------------------------------------------------------
  logic [1:0] mem_off;
  logic [3:0] mem_be;

  assign mem_off = mem_result_q[1:0];

  // Byte enables and store data shifted into the addressed lanes. A
  // misaligned access never gets here, and nothing younger than a trap
  // or MRET in WB may reach memory.
  always_comb begin
    unique case (mem_ctrl_q.mem_size[1:0])
      2'b00:   mem_be = 4'b0001 << mem_off;
      2'b01:   mem_be = 4'b0011 << mem_off;
      default: mem_be = 4'b1111;
    endcase
  end

  assign dmem_req_o   = mem_valid_q && (mem_ctrl_q.mem_re || mem_ctrl_q.mem_we) &&
                        !mem_exc_q && !wb_flush;
  assign dmem_we_o    = mem_ctrl_q.mem_we;
  assign dmem_be_o    = mem_be;
  assign dmem_addr_o  = {mem_result_q[31:2], 2'b00};
  assign dmem_wdata_o = mem_rs2_q << {mem_off, 3'b000};

  // MEM/WB. The whole control word travels to WB, though not every field
  // is used there.
  logic        wb_valid_q;
  /* verilator lint_off UNUSEDSIGNAL */
  ctrl_t       wb_ctrl_q;
  /* verilator lint_on UNUSEDSIGNAL */
  logic [31:0] wb_result_q;
  logic [31:0] wb_pc_q;
  logic [31:0] wb_inst_q;
  logic [31:0] wb_next_pc_q;
  logic [31:0] wb_store_q;   // store data, unshifted, unused bytes zero
  logic        wb_exc_q;
  exc_cause_e  wb_cause_q;

  always_ff @(posedge clk_i or negedge rst_ni) begin
    if (!rst_ni) begin
      wb_valid_q  <= 1'b0;
      wb_exc_q    <= 1'b0;
      wb_cause_q  <= EXC_ILLEGAL;
      wb_ctrl_q   <= '0;
      wb_result_q <= '0;
      wb_pc_q      <= '0;
      wb_inst_q    <= '0;
      wb_next_pc_q <= '0;
      wb_store_q   <= '0;
    end else begin
      wb_valid_q  <= mem_valid_q && !wb_flush;
      wb_exc_q    <= mem_exc_q;
      wb_cause_q  <= mem_cause_q;
      wb_ctrl_q   <= mem_ctrl_q;
      wb_result_q <= mem_ctrl_q.mul ? mem_mul : mem_result_q;
      wb_pc_q      <= mem_pc_q;
      wb_inst_q    <= mem_inst_q;
      wb_next_pc_q <= mem_next_pc_q;
      unique case (mem_ctrl_q.mem_size[1:0])
        2'b00:   wb_store_q <= {24'b0, mem_rs2_q[7:0]};
        2'b01:   wb_store_q <= {16'b0, mem_rs2_q[15:0]};
        default: wb_store_q <= mem_rs2_q;
      endcase
    end
  end

  // ---------------------------------------------------------------------
  // WB
  // ---------------------------------------------------------------------
  logic [15:0] wb_load_raw;
  logic [31:0] wb_load;

  assign wb_load_raw = 16'(dmem_rdata_i >> {wb_result_q[1:0], 3'b000});

  always_comb begin
    unique case (wb_ctrl_q.mem_size)
      F3_B:    wb_load = {{24{wb_load_raw[7]}}, wb_load_raw[7:0]};
      F3_H:    wb_load = {{16{wb_load_raw[15]}}, wb_load_raw[15:0]};
      F3_BU:   wb_load = {24'b0, wb_load_raw[7:0]};
      F3_HU:   wb_load = {16'b0, wb_load_raw[15:0]};
      default: wb_load = dmem_rdata_i;
    endcase
  end

  logic [31:0] csr_rdata;
  logic        csr_illegal;
  // mtvec bit 1 always reads zero.
  /* verilator lint_off UNUSEDSIGNAL */
  logic [31:0] csr_mtvec;
  /* verilator lint_on UNUSEDSIGNAL */
  logic [31:0] csr_mepc;
  logic        irq_wake;
  logic        irq_take;
  logic [3:0]  irq_code;

  // An exception is taken for an instruction marked on the way down, or
  // for an illegal CSR access found here. tval is rebuilt from what WB
  // already holds: the instruction, its pc, the jump target (next pc)
  // or the load/store address (result). An interrupt takes precedence
  // over both, except on a load or store or WFI.
  logic        wb_intr;
  logic        wb_trap;
  logic        wb_mret;
  logic        wb_wait;
  exc_cause_e  wb_cause;
  logic [31:0] wb_tval;
  logic [31:0] wb_mcause;
  logic [31:0] wb_vector;

  assign wb_intr  = wb_valid_q && irq_take && !wb_ctrl_q.wfi &&
                    !(wb_ctrl_q.mem_re || wb_ctrl_q.mem_we);
  assign wb_trap  = wb_intr ||
                    (wb_valid_q && (wb_exc_q || (wb_ctrl_q.csr && csr_illegal)));
  assign wb_mret  = wb_valid_q && wb_ctrl_q.mret && !wb_intr;
  assign wb_wait  = wb_valid_q && wb_ctrl_q.wfi && !irq_wake;
  assign wb_cause = wb_exc_q ? wb_cause_q : EXC_ILLEGAL;

  always_comb begin
    unique case (wb_cause)
      EXC_ILLEGAL:          wb_tval = wb_inst_q;
      EXC_BREAKPOINT:       wb_tval = wb_pc_q;
      EXC_INST_MISALIGNED:  wb_tval = wb_next_pc_q;
      EXC_LOAD_MISALIGNED,
      EXC_STORE_MISALIGNED: wb_tval = wb_result_q;
      default:              wb_tval = '0;  // ECALL
    endcase
  end

  // Vectored mode sends interrupts to base + 4 * code.
  assign wb_mcause = wb_intr ? {1'b1, 27'b0, irq_code} : 32'(wb_cause);
  assign wb_vector = {csr_mtvec[31:2], 2'b00} +
                     ((wb_intr && csr_mtvec[0]) ? 32'({irq_code, 2'b00}) : '0);

  assign wb_flush  = wb_trap || wb_mret || wb_wait;
  assign wb_target = wb_trap ? wb_vector :
                     wb_mret ? csr_mepc : wb_pc_q;

  ts_csr u_csr (
    .clk_i       (clk_i),
    .rst_ni      (rst_ni),
    .valid_i     (wb_valid_q && wb_ctrl_q.csr && !wb_intr),
    .addr_i      (wb_ctrl_q.csr_addr),
    .op_i        (wb_ctrl_q.csr_op),
    .we_i        (wb_ctrl_q.csr_we),
    .operand_i   (wb_result_q),
    .rdata_o     (csr_rdata),
    .illegal_o   (csr_illegal),
    .retire_i    (wb_valid_q && !wb_trap && !wb_wait),
    .mtime_i     (mtime_i),
    .irq_soft_i  (irq_soft_i),
    .irq_timer_i (irq_timer_i),
    .irq_ext_i   (irq_ext_i),
    .trap_i      (wb_trap),
    .trap_cause_i(wb_mcause),
    .trap_pc_i   (wb_pc_q[31:2]),
    .trap_tval_i (wb_intr ? 32'd0 : wb_tval),
    .mret_i      (wb_mret),
    .mtvec_o     (csr_mtvec),
    .mepc_o      (csr_mepc),
    .irq_wake_o  (irq_wake),
    .irq_take_o  (irq_take),
    .irq_code_o  (irq_code)
  );

  // A trapping instruction writes nothing, rd included.
  assign wb_we  = wb_valid_q && wb_ctrl_q.rd_we && !wb_trap;
  assign wb_rd  = wb_ctrl_q.rd;
  assign wb_val = wb_ctrl_q.mem_re ? wb_load :
                  wb_ctrl_q.csr    ? csr_rdata : wb_result_q;

  // ---------------------------------------------------------------------
  // Retirement
  // ---------------------------------------------------------------------
  logic [31:0] wb_load_unext;

  always_comb begin
    unique case (wb_ctrl_q.mem_size[1:0])
      2'b00:   wb_load_unext = {24'b0, wb_load_raw[7:0]};
      2'b01:   wb_load_unext = {16'b0, wb_load_raw};
      default: wb_load_unext = dmem_rdata_i;
    endcase

    unique case (wb_ctrl_q.mem_size[1:0])
      2'b00:   rvfi_mem_size_o = 3'd1;
      2'b01:   rvfi_mem_size_o = 3'd2;
      default: rvfi_mem_size_o = 3'd4;
    endcase
  end

  // A waiting WFI goes round again and is reported when it completes.
  assign rvfi_valid_o     = wb_valid_q && !wb_wait;
  assign rvfi_pc_o        = wb_pc_q;
  assign rvfi_insn_o      = wb_inst_q;
  assign rvfi_next_pc_o   = wb_flush ? wb_target : wb_next_pc_q;
  assign rvfi_rd_o        = wb_we ? wb_rd : 5'd0;
  assign rvfi_rd_wdata_o  = wb_we ? wb_val : 32'd0;
  assign rvfi_mem_valid_o = (wb_ctrl_q.mem_re || wb_ctrl_q.mem_we) && !wb_trap;
  assign rvfi_mem_we_o    = wb_ctrl_q.mem_we;
  assign rvfi_mem_addr_o  = wb_result_q;
  assign rvfi_mem_data_o  = wb_ctrl_q.mem_we ? wb_store_q : wb_load_unext;
  assign rvfi_trap_o      = wb_trap;
  assign rvfi_intr_o      = wb_intr;

endmodule
