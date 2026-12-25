#!/usr/bin/env python3
"""tgen: constrained-random RV32I test programs.

Each program is a self-contained assembly file that links against
sw/tests/common (crt0, link.ld). It sets every register to a random
value, runs a random body and jumps to test_pass. There is no expected
result in the file: the program is meant to run under cosim, where tsim
is the reference for every instruction.

Every program gets its own profile, drawn from the seed:

  pool      how many registers the body uses (3 to all 28 free ones)
  recent    probability that a source register is one of the last
            few destinations, which sets how often each forwarding
            distance is exercised
  weights   relative frequency of ALU, memory, branch, jump, loop, CSR,
            trap and interrupt blocks

Register-register ALU instructions include the M extension, multiplies
and divides, unless --no-m is given. Divisors are whatever the
registers hold, so division by zero and signed overflow come up from
the edge values.

Trap blocks raise every synchronous exception the core implements:
ECALL, EBREAK, illegal encodings with random fields, illegal CSR
accesses, misaligned loads and stores, jumps and taken branches to a
misaligned target. They also return through MRET from a random mepc.
The handler reads mcause, mtval, mstatus and mepc into x30, so cosim
compares all four, and resumes after the trapping instruction.

Interrupt blocks raise or lower random interrupt lines through the
system controller. Random CSR writes to mstatus and mie decide when, if
ever, one is taken, so interrupts land on whatever instruction is in
flight. For an interrupt the handler lowers every line and returns to
the interrupted instruction.

Reserved registers: x28 loop counter (also a scratch register outside
loops), x30 address scratch, x31 base of
the sandbox, a 2 KiB data region that every load and store stays in.
The one exception is self-modifying code: a store into the text
segment, followed by FENCE.I, replaces a NOP with a random ADDI.

Usage:
  tgen.py [--seed N] [--length N] [--count N] [--no-m]
          [-o FILE | --outdir DIR]

With --count, programs p000.S, p001.S, ... are written to --outdir;
program i uses seed (seed << 16) + i.
"""

import argparse
import os
import random
import sys

SANDBOX_SIZE = 2048

REG_LOOP = 28
REG_TMP = 30
REG_BASE = 31
FREE_REGS = [r for r in range(1, 32) if r not in (REG_LOOP, REG_TMP, REG_BASE)]

RR_OPS = ["add", "sub", "sll", "slt", "sltu", "xor", "srl", "sra", "or", "and"]
M_OPS = ["mul", "mulh", "mulhsu", "mulhu", "div", "divu", "rem", "remu"]
IMM_OPS = ["addi", "slti", "sltiu", "xori", "ori", "andi"]
SHIFT_IMM_OPS = ["slli", "srli", "srai"]
LOADS = [("lb", 1), ("lbu", 1), ("lh", 2), ("lhu", 2), ("lw", 4)]
STORES = [("sb", 1), ("sh", 2), ("sw", 4)]
BRANCHES = ["beq", "bne", "blt", "bge", "bltu", "bgeu"]

# CSRs that random code may read and write freely. None of them
# changes control flow while there are no interrupts: the trap CSRs are
# rewritten on every trap. mtvec stays pointed at the handler.
CSR_RW = ["mscratch", "mepc", "mcause", "mtval", "mie", "mstatus",
          "minstret", "mcountinhibit"]
# Only read; the timing CSRs are compared through cosim's handling.
CSR_RO = ["misa", "mhartid", "mip", "mtvec", "instret", "cycle", "mcycle",
          "time"]

SYSCON_IRQ = 0x10004008
IRQ_LINES = [0x008, 0x080, 0x800]

# Addresses in the CSR space with nothing behind them.
CSR_ABSENT = [0x7c0, 0x302, 0x303, 0x306, 0x34a, 0x100, 0x180, 0xf10,
              0xf16, 0xb01, 0xc20, 0xfff]

# Values biased to edges: uniform words rarely hit overflow or sign
# boundaries.
EDGES = [0, 1, 2, 31, 32, 0x7ff, 0x800, 0xfff, 0x7fffffff, 0x80000000,
         0x80000001, 0xfffffffe, 0xffffffff, 0x0000ffff, 0xffff0000,
         0x55555555, 0xaaaaaaaa]


class Gen:
    def __init__(self, seed, m_ext=True):
        self.rng = random.Random(seed)
        self.seed = seed
        self.out = []
        self.label = 0
        rng = self.rng

        self.pool_size = rng.choice([3, 4, 6, 8, 12, len(FREE_REGS)])
        self.pool = rng.sample(FREE_REGS, self.pool_size)
        self.recent_bias = rng.choice([0.0, 0.3, 0.6, 0.9])
        self.weights = {
            "alu": rng.randint(4, 10),
            "mem": rng.randint(0, 6),
            "branch": rng.randint(0, 4),
            "jump": rng.randint(0, 2),
            "loop": rng.randint(0, 2),
            "csr": rng.randint(0, 2),
            "trap": rng.randint(0, 2),
            "irq": rng.randint(0, 2),
            "misc": 1,
        }
        self.recent = []
        self.m_ext = m_ext

    # -- helpers ---------------------------------------------------------

    def emit(self, line):
        self.out.append("\t" + line)

    def new_label(self):
        self.label += 1
        return f".Lt{self.label}"

    def value(self):
        rng = self.rng
        k = rng.randrange(4)
        if k == 0:
            return rng.choice(EDGES)
        if k == 1:
            return rng.randrange(256)
        return rng.getrandbits(32)

    def imm12(self):
        if self.rng.randrange(4) == 0:
            return self.rng.choice([-2048, -1, 0, 1, 2047])
        return self.rng.randint(-2048, 2047)

    def dest(self):
        if self.rng.randrange(32) == 0:
            return 0
        rd = self.rng.choice(self.pool)
        self.recent.append(rd)
        del self.recent[:-3]
        return rd

    def src(self):
        rng = self.rng
        if rng.randrange(32) == 0:
            return 0
        if self.recent and rng.random() < self.recent_bias:
            return rng.choice(self.recent)
        return rng.choice(self.pool)

    # -- blocks ----------------------------------------------------------

    def alu(self):
        rng = self.rng
        k = rng.randrange(10)
        if k < 5:
            ops = RR_OPS + M_OPS if self.m_ext else RR_OPS
            op = rng.choice(ops)
            rs1, rs2 = self.src(), self.src()
            self.emit(f"{op}\tx{self.dest()}, x{rs1}, x{rs2}")
        elif k < 7:
            op = rng.choice(IMM_OPS)
            rs1 = self.src()
            self.emit(f"{op}\tx{self.dest()}, x{rs1}, {self.imm12()}")
        elif k < 9:
            op = rng.choice(SHIFT_IMM_OPS)
            rs1 = self.src()
            self.emit(f"{op}\tx{self.dest()}, x{rs1}, {rng.randrange(32)}")
        else:
            op = rng.choice(["lui", "auipc"])
            self.emit(f"{op}\tx{self.dest()}, 0x{rng.getrandbits(20):05x}")

    def mem(self):
        rng = self.rng
        store = rng.randrange(3) == 0
        name, size = rng.choice(STORES if store else LOADS)
        if rng.randrange(3) == 0:
            # Address computed from data, so the address itself goes
            # through the forwarding paths.
            mask = (SANDBOX_SIZE - 1) & ~(size - 1)
            self.emit(f"andi\tx{REG_TMP}, x{self.src()}, {mask}")
            self.emit(f"add\tx{REG_TMP}, x{REG_BASE}, x{REG_TMP}")
            base, off = REG_TMP, 0
        else:
            base = REG_BASE
            off = rng.randrange(0, SANDBOX_SIZE, size)
        if store:
            self.emit(f"{name}\tx{self.src()}, {off}(x{base})")
        else:
            self.emit(f"{name}\tx{self.dest()}, {off}(x{base})")

    def straight(self, n):
        for _ in range(n):
            if self.rng.randrange(4) == 0:
                self.mem()
            else:
                self.alu()

    def branch(self):
        rng = self.rng
        op = rng.choice(BRANCHES)
        rs1, rs2 = self.src(), self.src()
        target = self.new_label()
        self.emit(f"{op}\tx{rs1}, x{rs2}, {target}")
        self.straight(rng.randint(0, 3))
        self.out.append(f"{target}:")

    def jump(self):
        rng = self.rng
        target = self.new_label()
        if rng.randrange(2):
            self.emit(f"jal\tx{self.dest()}, {target}")
        else:
            # Bit 0 of the JALR target must be ignored.
            self.emit(f"la\tx{REG_TMP}, {target}")
            self.emit(f"jalr\tx{self.dest()}, {rng.randrange(2)}(x{REG_TMP})")
        self.straight(rng.randint(0, 3))
        self.out.append(f"{target}:")

    def loop(self):
        rng = self.rng
        top = self.new_label()
        self.emit(f"li\tx{REG_LOOP}, {rng.randint(1, 8)}")
        self.out.append(f"{top}:")
        self.straight(rng.randint(1, 6))
        self.emit(f"addi\tx{REG_LOOP}, x{REG_LOOP}, -1")
        self.emit(f"bnez\tx{REG_LOOP}, {top}")

    def patch(self):
        """Self-modifying code: overwrite the instruction two slots ahead
        with a random ADDI, then FENCE.I so that the new one runs."""
        rng = self.rng
        rd, rs1, imm = self.dest(), self.src(), self.imm12()
        word = ((imm & 0xfff) << 20) | (rs1 << 15) | (rd << 7) | 0x13
        slot = self.new_label()
        self.emit(f"la\tx{REG_TMP}, {slot}")
        self.emit(f"li\tx{REG_LOOP}, 0x{word:08x}")
        self.emit(f"sw\tx{REG_LOOP}, 0(x{REG_TMP})")
        self.emit("fence.i")
        self.out.append(f"{slot}:")
        self.emit("nop")

    def csr(self):
        rng = self.rng
        if rng.randrange(4) == 0:
            self.emit(f"csrr\tx{self.dest()}, {rng.choice(CSR_RO)}")
            return
        name = rng.choice(CSR_RW)
        op = rng.choice(["csrrw", "csrrs", "csrrc"])
        if rng.randrange(2):
            self.emit(f"{op}i\tx{self.dest()}, {name}, {rng.randrange(32)}")
        else:
            src = self.src()
            self.emit(f"{op}\tx{self.dest()}, {name}, x{src}")

    def illegal_word(self):
        """An encoding that is reserved in RV32IM_Zicsr_Zifencei, with
        every field the reservation does not fix drawn at random."""
        rng = self.rng
        r = rng.getrandbits(32)
        k = rng.randrange(9)
        if k == 0:
            return rng.choice([0x00000000, 0xffffffff])
        if k == 1:                      # 16-bit encodings
            return r & ~3 | rng.randrange(3)
        if k == 2:                      # custom-0..3
            return r & ~0x7f | rng.choice([0x0b, 0x2b, 0x5b, 0x7b])
        if k == 3:                      # OP with an unused funct7
            f7 = rng.choice([0x02, 0x10, 0x21, 0x40, 0x7f])
            return r & 0x01fff000 | f7 << 25 | rng.randrange(32) << 7 | 0x33
        if k == 4:                      # LOAD funct3 3, 6, 7
            f3 = rng.choice([3, 6, 7])
            return r & ~0x707f | f3 << 12 | 0x03
        if k == 5:                      # STORE funct3 3-7
            return r & ~0x707f | rng.randint(3, 7) << 12 | 0x23
        if k == 6:                      # BRANCH funct3 2, 3
            return r & ~0x707f | rng.choice([2, 3]) << 12 | 0x63
        if k == 7:                      # SYSTEM funct3 4
            return r & ~0x707f | 4 << 12 | 0x73
        # SYSTEM funct3 0 that is not ECALL, EBREAK, MRET or WFI
        while True:
            w = r & ~0x707f | 0x73
            if w not in (0x00000073, 0x00100073, 0x30200073, 0x10500073):
                return w
            r = rng.getrandbits(32)

    def trap(self):
        rng = self.rng
        k = rng.randrange(10)
        if k == 0:
            self.emit(rng.choice(["ecall", "ebreak"]))
        elif k in (1, 2):
            self.emit(f".word	0x{self.illegal_word():08x}")
        elif k == 3:
            addr = rng.choice(CSR_ABSENT)
            self.emit(f"csrrs	x{self.dest()}, 0x{addr:03x}, x{self.src()}")
        elif k == 4:
            # A write to a read-only CSR. rs1 is never x0, so it writes.
            name = rng.choice(["cycle", "time", "instret", "mhartid",
                               "mvendorid"])
            op = rng.choice(["csrrw", "csrrs", "csrrc"])
            self.emit(f"li	x{REG_TMP}, {rng.randint(1, 31)}")
            self.emit(f"{op}	x{self.dest()}, {name}, x{REG_TMP}")
        elif k in (5, 6):
            # Misaligned load or store: the address is base + an offset
            # that is not a multiple of the size.
            store = k == 6
            name, size = rng.choice(STORES[1:] if store else LOADS[2:])
            off = rng.randrange(0, SANDBOX_SIZE - 8, size) + \
                rng.randrange(1, size)
            self.emit(f"addi	x{REG_TMP}, x{REG_BASE}, {off}")
            if store:
                self.emit(f"{name}	x{self.src()}, 0(x{REG_TMP})")
            else:
                self.emit(f"{name}	x{self.dest()}, 0(x{REG_TMP})")
        elif k == 7:
            # JALR, JAL or a branch to pc + 6 or pc - 2. The branch may
            # not be taken, in which case nothing happens.
            j = rng.randrange(3)
            if j == 0:
                target = self.new_label()
                self.emit(f"la	x{REG_TMP}, {target}")
                self.emit(f"jalr	x{self.dest()}, {rng.choice([2, 3])}"
                          f"(x{REG_TMP})")
                self.out.append(f"{target}:")
            elif j == 1:
                off = rng.choice([6, -2])
                imm = off & 0x1fffff
                word = ((imm >> 20) & 1) << 31 | ((imm >> 1) & 0x3ff) << 21 | \
                    ((imm >> 11) & 1) << 20 | ((imm >> 12) & 0xff) << 12 | \
                    self.dest() << 7 | 0x6f
                self.emit(f".word	0x{word:08x}")
            else:
                off = rng.choice([6, -2])
                imm = off & 0x1fff
                f3 = rng.choice([0, 1, 4, 5, 6, 7])
                word = ((imm >> 12) & 1) << 31 | ((imm >> 5) & 0x3f) << 25 | \
                    self.src() << 20 | self.src() << 15 | f3 << 12 | \
                    ((imm >> 1) & 0xf) << 8 | ((imm >> 11) & 1) << 7 | 0x63
                self.emit(f".word	0x{word:08x}")
        else:
            # MRET to a label past an instruction that must not run.
            target = self.new_label()
            self.emit(f"la	x{REG_TMP}, {target}")
            self.emit(f"csrw	mepc, x{REG_TMP}")
            self.emit("mret")
            self.emit(f"li	x{self.dest()}, 0x{self.value():08x}")
            self.out.append(f"{target}:")

    def irq(self):
        """Raise some interrupt lines, or lower them all, and perhaps
        enable interrupts."""
        rng = self.rng
        lines = 0
        if rng.randrange(4):
            for bit in IRQ_LINES:
                if rng.randrange(2):
                    lines |= bit
        self.emit(f"li\tx{REG_LOOP}, 0x{lines:03x}")
        self.emit(f"li\tx{REG_TMP}, 0x{SYSCON_IRQ:08x}")
        self.emit(f"sw\tx{REG_LOOP}, 0(x{REG_TMP})")
        # Often enable some of them too, or random CSR writes would
        # rarely line everything up.
        if rng.randrange(2):
            enable = 0
            for bit in IRQ_LINES:
                if rng.randrange(4):
                    enable |= bit
            self.emit(f"li\tx{REG_LOOP}, 0x{enable:03x}")
            self.emit(f"csrw\tmie, x{REG_LOOP}")
            self.emit("csrsi\tmstatus, 8")

    def misc(self):
        k = self.rng.randrange(5)
        if k == 0:
            self.emit("fence")
        elif k == 1:
            self.emit("fence.i")
        elif k == 2:
            self.patch()
        else:
            self.emit("nop")

    # -- program ---------------------------------------------------------

    def program(self, length):
        rng = self.rng
        self.out.append(f"/* tgen seed={self.seed} pool={self.pool_size} "
                        f"recent={self.recent_bias} "
                        + " ".join(f"{k}={v}" for k, v in self.weights.items())
                        + " */")
        self.out.append("")
        self.out.append("\t.text")
        self.out.append("\t.globl\ttest_entry")
        self.out.append("test_entry:")
        self.emit(f"la\tx{REG_BASE}, sandbox")
        self.emit(f"la\tx{REG_TMP}, tgen_trap")
        self.emit(f"csrw\tmtvec, x{REG_TMP}")
        for r in FREE_REGS:
            self.emit(f"li\tx{r}, 0x{self.value():08x}")

        kinds = list(self.weights)
        w = [self.weights[k] for k in kinds]
        start = len(self.out)
        while len(self.out) - start < length:
            getattr(self, rng.choices(kinds, weights=w)[0])()

        self.emit("j\ttest_pass")
        self.out.append("")
        self.emit(".balign\t4")
        self.out.append("tgen_trap:")
        self.emit(f"csrr\tx{REG_TMP}, mcause")
        self.emit(f"bltz\tx{REG_TMP}, tgen_irq")
        for name in ("mtval", "mstatus", "mepc"):
            self.emit(f"csrr\tx{REG_TMP}, {name}")
        self.emit(f"addi\tx{REG_TMP}, x{REG_TMP}, 4")
        self.emit(f"csrw\tmepc, x{REG_TMP}")
        self.emit("mret")
        self.out.append("tgen_irq:")
        for name in ("mtval", "mstatus", "mepc"):
            self.emit(f"csrr\tx{REG_TMP}, {name}")
        self.emit(f"li\tx{REG_TMP}, 0x{SYSCON_IRQ:08x}")
        self.emit(f"sw\tzero, 0(x{REG_TMP})")
        self.emit("mret")
        self.out.append("")
        self.out.append("\t.data")
        self.out.append("\t.balign\t16")
        self.out.append("sandbox:")
        for _ in range(SANDBOX_SIZE // 4):
            self.emit(f".word\t0x{self.value():08x}")
        return "\n".join(self.out) + "\n"


def main():
    ap = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    ap.add_argument("--seed", type=int, default=1)
    ap.add_argument("--length", type=int, default=400,
                    help="approximate body length in instructions")
    ap.add_argument("--count", type=int, default=0)
    ap.add_argument("--no-m", action="store_true",
                    help="leave out the M extension")
    ap.add_argument("-o", "--output")
    ap.add_argument("--outdir")
    args = ap.parse_args()

    if args.count:
        if not args.outdir:
            ap.error("--count needs --outdir")
        os.makedirs(args.outdir, exist_ok=True)
        for i in range(args.count):
            text = Gen((args.seed << 16) + i, not args.no_m).program(
                args.length)
            path = os.path.join(args.outdir, f"p{i:03d}.S")
            # Leave an unchanged file alone so make does not rebuild it.
            try:
                with open(path) as f:
                    if f.read() == text:
                        continue
            except FileNotFoundError:
                pass
            with open(path, "w") as f:
                f.write(text)
        return 0

    text = Gen(args.seed, not args.no_m).program(args.length)
    if args.output:
        with open(args.output, "w") as f:
            f.write(text)
    else:
        sys.stdout.write(text)
    return 0


if __name__ == "__main__":
    sys.exit(main())
