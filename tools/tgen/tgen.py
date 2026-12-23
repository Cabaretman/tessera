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
  weights   relative frequency of ALU, memory, branch, jump, loop and
            CSR blocks

Register-register ALU instructions include the M extension, multiplies
and divides, unless --no-m is given. Divisors are whatever the
registers hold, so division by zero and signed overflow come up from
the edge values.

Reserved registers: x28 loop counter, x30 address scratch, x31 base of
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

# CSRs that random code may read and write freely: no traps or
# interrupts are enabled, so none of these changes control flow.
CSR_RW = ["mscratch", "mepc", "mcause", "mtval", "mtvec", "mie", "mstatus",
          "minstret", "mcountinhibit"]
# Read-only, or read and compared through cosim's handling of timing
# CSRs.
CSR_RO = ["misa", "mhartid", "mip", "instret", "cycle", "mcycle", "time"]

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
        for r in FREE_REGS:
            self.emit(f"li\tx{r}, 0x{self.value():08x}")

        kinds = list(self.weights)
        w = [self.weights[k] for k in kinds]
        start = len(self.out)
        while len(self.out) - start < length:
            getattr(self, rng.choices(kinds, weights=w)[0])()

        self.emit("j\ttest_pass")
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
