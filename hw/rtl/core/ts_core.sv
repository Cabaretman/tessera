// ts_core: five-stage in-order RV32I pipeline.
//
//   IF   PC register drives the instruction port
//   ID   instruction arrives from the port; decode, register read
//   EX   ALU, branch compare, redirect
//   MEM  data port request
//   WB   load data arrives; alignment, extension, register write
//
// Both memory ports are synchronous: the read data for an address
// presented in cycle n is on the rdata input in cycle n+1. This is the
// timing of a single-cycle SRAM and of a cache hit, so the stages that
// consume memory data (ID for fetch, WB for loads) do not change when
// caches replace the SRAMs.
//
// This version has no hazard handling. There is no forwarding apart
// from the register file write bypass, no stall, and no flush:
//
//  - a consumer must issue at least three instructions after its
//    producer (two independent instructions in between);
//  - a taken branch or jump redirects fetch from EX, and the two
//    instructions after it still execute.
//
// Code for this version must be scheduled with NOPs accordingly. CSR
// and system instructions decode but do nothing, illegal instructions
// are ignored, and there are no traps.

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
  input  logic [31:0] dmem_rdata_i
);

  // ---------------------------------------------------------------------
  // IF
  // ---------------------------------------------------------------------
  logic [31:0] pc_q;
  logic        redirect;
  logic [31:0] redirect_pc;

  always_ff @(posedge clk_i or negedge rst_ni) begin
    if (!rst_ni) pc_q <= BOOT_ADDR;
    else         pc_q <= redirect ? redirect_pc : pc_q + 32'd4;
  end

  assign imem_req_o  = 1'b1;
  assign imem_addr_o = pc_q;

  // IF/ID. The instruction itself is not registered here; it is the
  // port's read data in the following cycle.
  logic        id_valid_q;
  logic [31:0] id_pc_q;

  always_ff @(posedge clk_i or negedge rst_ni) begin
    if (!rst_ni) begin
      id_valid_q <= 1'b0;
      id_pc_q    <= '0;
    end else begin
      id_valid_q <= 1'b1;
      id_pc_q    <= pc_q;
    end
  end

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
    .inst_i (imem_rdata_i),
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

  // ID/EX
  logic        ex_valid_q;
  logic [31:0] ex_pc_q;
  ctrl_t       ex_ctrl_q;
  logic [31:0] ex_rs1_q;
  logic [31:0] ex_rs2_q;

  always_ff @(posedge clk_i or negedge rst_ni) begin
    if (!rst_ni) begin
      ex_valid_q <= 1'b0;
      ex_pc_q    <= '0;
      ex_ctrl_q  <= '0;
      ex_rs1_q   <= '0;
      ex_rs2_q   <= '0;
    end else begin
      ex_valid_q <= id_valid_q;
      ex_pc_q    <= id_pc_q;
      ex_ctrl_q  <= id_ctrl;
      ex_rs1_q   <= id_rs1_val;
      ex_rs2_q   <= id_rs2_val;
    end
  end

  // ---------------------------------------------------------------------
  // EX
  // ---------------------------------------------------------------------
  logic [31:0] ex_opa;
  logic [31:0] ex_opb;
  logic [31:0] ex_alu;
  logic        ex_br_taken;
  logic [31:0] ex_pc4;
  logic [31:0] ex_result;

  always_comb begin
    unique case (ex_ctrl_q.opa_sel)
      OPA_PC:   ex_opa = ex_pc_q;
      OPA_ZERO: ex_opa = '0;
      default:  ex_opa = ex_rs1_q;
    endcase
    ex_opb = (ex_ctrl_q.opb_sel == OPB_RS2) ? ex_rs2_q : ex_ctrl_q.imm;
  end

  ts_alu u_alu (
    .op_i (ex_ctrl_q.alu_op),
    .a_i  (ex_opa),
    .b_i  (ex_opb),
    .y_o  (ex_alu)
  );

  ts_branch u_branch (
    .op_i    (ex_ctrl_q.br_op),
    .a_i     (ex_rs1_q),
    .b_i     (ex_rs2_q),
    .taken_o (ex_br_taken)
  );

  // For JAL, JALR and branches the ALU computes the target.
  assign redirect    = ex_valid_q &&
                       (ex_ctrl_q.jal || ex_ctrl_q.jalr ||
                        (ex_ctrl_q.branch && ex_br_taken));
  assign redirect_pc = {ex_alu[31:1], ex_alu[0] & ~ex_ctrl_q.jalr};

  assign ex_pc4    = ex_pc_q + 32'd4;
  assign ex_result = (ex_ctrl_q.wb_sel == WB_PC4) ? ex_pc4 : ex_alu;

  // EX/MEM
  logic        mem_valid_q;
  ctrl_t       mem_ctrl_q;
  logic [31:0] mem_result_q;
  logic [31:0] mem_rs2_q;

  always_ff @(posedge clk_i or negedge rst_ni) begin
    if (!rst_ni) begin
      mem_valid_q  <= 1'b0;
      mem_ctrl_q   <= '0;
      mem_result_q <= '0;
      mem_rs2_q    <= '0;
    end else begin
      mem_valid_q  <= ex_valid_q;
      mem_ctrl_q   <= ex_ctrl_q;
      mem_result_q <= ex_result;
      mem_rs2_q    <= ex_rs2_q;
    end
  end

  // ---------------------------------------------------------------------
  // MEM
  // ---------------------------------------------------------------------
  logic [1:0] mem_off;
  logic [3:0] mem_be;

  assign mem_off = mem_result_q[1:0];

  // Byte enables and store data shifted into the addressed lanes.
  // Misaligned accesses are not detected yet.
  always_comb begin
    unique case (mem_ctrl_q.mem_size[1:0])
      2'b00:   mem_be = 4'b0001 << mem_off;
      2'b01:   mem_be = 4'b0011 << mem_off;
      default: mem_be = 4'b1111;
    endcase
  end

  assign dmem_req_o   = mem_valid_q && (mem_ctrl_q.mem_re || mem_ctrl_q.mem_we);
  assign dmem_we_o    = mem_ctrl_q.mem_we;
  assign dmem_be_o    = mem_be;
  assign dmem_addr_o  = {mem_result_q[31:2], 2'b00};
  assign dmem_wdata_o = mem_rs2_q << {mem_off, 3'b000};

  // MEM/WB. The whole control word travels to WB; most of it is not
  // needed there until traps and CSRs are added.
  logic        wb_valid_q;
  /* verilator lint_off UNUSEDSIGNAL */
  ctrl_t       wb_ctrl_q;
  /* verilator lint_on UNUSEDSIGNAL */
  logic [31:0] wb_result_q;

  always_ff @(posedge clk_i or negedge rst_ni) begin
    if (!rst_ni) begin
      wb_valid_q  <= 1'b0;
      wb_ctrl_q   <= '0;
      wb_result_q <= '0;
    end else begin
      wb_valid_q  <= mem_valid_q;
      wb_ctrl_q   <= mem_ctrl_q;
      wb_result_q <= mem_result_q;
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

  assign wb_we  = wb_valid_q && wb_ctrl_q.rd_we;
  assign wb_rd  = wb_ctrl_q.rd;
  assign wb_val = wb_ctrl_q.mem_re ? wb_load : wb_result_q;

endmodule
