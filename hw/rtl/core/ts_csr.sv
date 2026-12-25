// ts_csr: machine-mode control and status registers.
//
// The core only has M-mode so far, so the CSRs that exist only with S or
// U mode (medeleg, mideleg, mcounteren, the S-mode set, satp) are not
// implemented and read as non-existent.
//
// Accesses are made from WB by the retiring instruction, which keeps
// them in program order with respect to the counters: a read of
// minstret sees exactly the instructions retired before it.
//
//   address     name           behaviour
//   0x300       mstatus        MIE, MPIE writable; MPP reads M, fixed
//   0x301       misa           RV32IM, writes ignored
//   0x304       mie            MSIE, MTIE, MEIE writable
//   0x305       mtvec          BASE writable; MODE direct or vectored,
//                              MODE[1] reads 0
//   0x310       mstatush       reads 0, writes ignored
//   0x320       mcountinhibit  CY and IR writable
//   0x323-33f   mhpmevent3-31  read 0, writes ignored
//   0x340       mscratch       read/write
//   0x341       mepc           bits [1:0] read 0
//   0x342       mcause         read/write
//   0x343       mtval          read/write
//   0x344       mip            MSIP, MTIP, MEIP from the interrupt
//                              inputs, writes ignored
//   0xb00/b80   mcycle(h)      read/write, counts unless inhibited
//   0xb02/b82   minstret(h)    read/write, counts unless inhibited
//   0xb03-b1f   mhpmcounter3-31 and the matching 0xb83-b9f high
//               halves: read 0, writes ignored
//   0xc00/c80   cycle(h)       read-only copies of mcycle
//   0xc01/c81   time(h)        read-only, from mtime_i
//   0xc02/c82   instret(h)     read-only copies of minstret
//   0xc03-c1f   hpmcounter3-31 and high halves: read 0
//   0xf11-f15   mvendorid, marchid, mimpid, mhartid, mconfigptr: 0
//
// An access is illegal if the CSR does not exist, or if it writes a CSR
// whose address marks it read-only (bits [11:10] = 11). An illegal
// access changes nothing.
//
// A write to a counter takes effect after the writing instruction: the
// next read returns the written value, with no increment for the
// writing instruction itself. A write to mcountinhibit likewise only
// affects counting from the next cycle, so the writing instruction is
// counted or not according to the old setting.
//
// trap_i takes an exception for the instruction in WB: mepc, mcause and
// mtval are written, MIE moves to MPIE and is cleared. mret_i returns:
// MIE takes MPIE and MPIE is set. MPP is always M, so neither touches
// it. mtvec_o and mepc_o give the core the trap and return targets; a
// write to either by one instruction is seen by the next one in WB.
//
// irq_wake_o is set while any interrupt is both pending and enabled in
// mie, which is what ends a WFI. irq_take_o further needs mstatus.MIE
// and means an interrupt is due; irq_code_o is the one to take, MEI
// before MSI before MTI.

module ts_csr
  import ts_pkg::*;
(
  input  logic        clk_i,
  input  logic        rst_ni,

  // Access by the instruction in WB.
  input  logic        valid_i,     // a CSR instruction retires
  input  logic [11:0] addr_i,
  input  csr_op_e     op_i,
  input  logic        we_i,        // writes (ctrl.csr_we)
  input  logic [31:0] operand_i,   // rs1 or the zero-extended immediate
  output logic [31:0] rdata_o,
  output logic        illegal_o,

  // Counters and interrupt state.
  input  logic        retire_i,    // an instruction retires this cycle
  input  logic [63:0] mtime_i,
  input  logic        irq_soft_i,
  input  logic        irq_timer_i,
  input  logic        irq_ext_i,

  // Trap entry and return for the instruction in WB. At most one of
  // trap_i, mret_i and a legal write is set in a cycle.
  input  logic        trap_i,
  input  logic [31:0] trap_cause_i,
  input  logic [31:2] trap_pc_i,
  input  logic [31:0] trap_tval_i,
  input  logic        mret_i,
  output logic [31:0] mtvec_o,
  output logic [31:0] mepc_o,

  // Interrupts due, from mip, mie and mstatus.MIE.
  output logic        irq_wake_o,
  output logic        irq_take_o,
  output logic [3:0]  irq_code_o
);

  localparam logic [31:0] MISA = 32'h4000_1100;  // MXL=1, I, M

  // Bit positions shared by mstatus, mie and mip.
  localparam int unsigned MIE_BIT  = 3;
  localparam int unsigned MPIE_BIT = 7;
  localparam logic [31:0] MIP_MASK = 32'h0000_0888;  // MSI, MTI, MEI

  logic        mstatus_mie_q, mstatus_mpie_q;
  logic [31:0] mie_q;
  logic [31:0] mtvec_q;
  logic [1:0]  mcountinhibit_q;  // {IR, CY}
  logic [31:0] mscratch_q, mepc_q, mcause_q, mtval_q;
  logic [63:0] mcycle_q, minstret_q;

  // ---------------------------------------------------------------------
  // Read
  // ---------------------------------------------------------------------
  logic        exists;
  logic [31:0] rdata;
  logic [31:0] mstatus, mip;

  assign mstatus = (32'(mstatus_mie_q) << MIE_BIT) |
                   (32'(mstatus_mpie_q) << MPIE_BIT) |
                   32'h0000_1800;  // MPP = M
  assign mip     = (32'(irq_soft_i) << 3) | (32'(irq_timer_i) << 7) |
                   (32'(irq_ext_i) << 11);

  always_comb begin
    exists = 1'b1;
    rdata  = '0;
    unique casez (addr_i)
      12'h300: rdata = mstatus;
      12'h301: rdata = MISA;
      12'h304: rdata = mie_q;
      12'h305: rdata = mtvec_q;
      12'h310: rdata = '0;
      12'h320: rdata = {29'b0, mcountinhibit_q[1], 1'b0, mcountinhibit_q[0]};
      12'h340: rdata = mscratch_q;
      12'h341: rdata = mepc_q;
      12'h342: rdata = mcause_q;
      12'h343: rdata = mtval_q;
      12'h344: rdata = mip;
      12'hb00, 12'hc00: rdata = mcycle_q[31:0];
      12'hb80, 12'hc80: rdata = mcycle_q[63:32];
      12'hb02, 12'hc02: rdata = minstret_q[31:0];
      12'hb82, 12'hc82: rdata = minstret_q[63:32];
      12'hc01: rdata = mtime_i[31:0];
      12'hc81: rdata = mtime_i[63:32];
      12'hf11, 12'hf12, 12'hf13, 12'hf14, 12'hf15: rdata = '0;
      default: begin
        // The unimplemented performance counters and event selectors
        // read zero: 3-31 in the 0x323, 0xb03/0xb83 and 0xc03/0xc83
        // blocks. Anything else does not exist.
        exists = 1'b0;
        if (addr_i[4:0] >= 5'd3 &&
            ((addr_i[11:5] == 7'b0011_001) ||    // mhpmevent
             (addr_i[11:5] == 7'b1011_000) ||    // mhpmcounter
             (addr_i[11:5] == 7'b1011_100) ||    // mhpmcounterh
             (addr_i[11:5] == 7'b1100_000) ||    // hpmcounter
             (addr_i[11:5] == 7'b1100_100)))     // hpmcounterh
          exists = 1'b1;
      end
    endcase
  end

  assign illegal_o = !exists || (we_i && (addr_i[11:10] == 2'b11));
  assign rdata_o   = rdata;
  assign mtvec_o   = mtvec_q;
  assign mepc_o    = mepc_q;

  logic [31:0] irq_due;

  assign irq_due    = mip & mie_q;
  assign irq_wake_o = |irq_due;
  assign irq_take_o = mstatus_mie_q && irq_wake_o;
  assign irq_code_o = irq_due[11] ? 4'd11 :
                      irq_due[3]  ? 4'd3  : 4'd7;

  // ---------------------------------------------------------------------
  // Write
  // ---------------------------------------------------------------------
  logic        do_write;
  logic [31:0] wdata;

  always_comb begin
    unique case (op_i)
      CSR_RS:  wdata = rdata | operand_i;
      CSR_RC:  wdata = rdata & ~operand_i;
      default: wdata = operand_i;
    endcase
  end

  assign do_write = valid_i && we_i && !illegal_o;

  function automatic logic wr(input logic [11:0] a);
    return do_write && (addr_i == a);
  endfunction

  always_ff @(posedge clk_i or negedge rst_ni) begin
    if (!rst_ni) begin
      mstatus_mie_q   <= 1'b0;
      mstatus_mpie_q  <= 1'b0;
      mie_q           <= '0;
      mtvec_q         <= '0;
      mcountinhibit_q <= '0;
      mscratch_q      <= '0;
      mepc_q          <= '0;
      mcause_q        <= '0;
      mtval_q         <= '0;
      mcycle_q        <= '0;
      minstret_q      <= '0;
    end else begin
      if (wr(12'h300)) begin
        mstatus_mie_q  <= wdata[MIE_BIT];
        mstatus_mpie_q <= wdata[MPIE_BIT];
      end
      if (wr(12'h304)) mie_q    <= wdata & MIP_MASK;
      if (wr(12'h305)) mtvec_q  <= {wdata[31:2], 1'b0, wdata[0]};
      if (wr(12'h320)) mcountinhibit_q <= {wdata[2], wdata[0]};
      if (wr(12'h340)) mscratch_q <= wdata;
      if (wr(12'h341)) mepc_q   <= {wdata[31:2], 2'b00};
      if (wr(12'h342)) mcause_q <= wdata;
      if (wr(12'h343)) mtval_q  <= wdata;

      if (trap_i) begin
        mepc_q         <= {trap_pc_i, 2'b00};
        mcause_q       <= trap_cause_i;
        mtval_q        <= trap_tval_i;
        mstatus_mpie_q <= mstatus_mie_q;
        mstatus_mie_q  <= 1'b0;
      end else if (mret_i) begin
        mstatus_mie_q  <= mstatus_mpie_q;
        mstatus_mpie_q <= 1'b1;
      end

      if (wr(12'hb00))
        mcycle_q[31:0] <= wdata;
      else if (wr(12'hb80))
        mcycle_q[63:32] <= wdata;
      else if (!mcountinhibit_q[0])
        mcycle_q <= mcycle_q + 64'd1;

      if (wr(12'hb02))
        minstret_q[31:0] <= wdata;
      else if (wr(12'hb82))
        minstret_q[63:32] <= wdata;
      else if (retire_i && !mcountinhibit_q[1])
        minstret_q <= minstret_q + 64'd1;
    end
  end

endmodule
