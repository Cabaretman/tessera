// Minimal shared harness for Verilator unit testbenches.
//
// Each testbench constructs a tb::Test, draws stimulus from its RNG,
// and reports mismatches through check(). The process exit status is
// the pass/fail signal consumed by make and CI.
//
// The seed defaults to a fixed value so that a plain `make test` is
// reproducible. Override with the TB_SEED environment variable or a
// +seed=<n> plusarg; the seed in use is always printed.

#ifndef TESSERA_TB_H
#define TESSERA_TB_H

#include <cinttypes>
#include <cstdarg>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <random>

#include "verilated.h"

namespace tb {

class Test {
public:
  Test(const char *name, int argc, char **argv)
      : name_(name), seed_(pick_seed(argc, argv)), rng_(seed_) {
    Verilated::commandArgs(argc, argv);
    std::printf("[%s] seed=%" PRIu64 "\n", name_, seed_);
  }

  uint32_t u32() { return static_cast<uint32_t>(rng_()); }
  uint32_t below(uint32_t n) { return u32() % n; }
  bool coin() { return (rng_() & 1) != 0; }

  // Operand generator biased towards boundary values; uniform random
  // words almost never exercise overflow and sign edges.
  uint32_t operand() {
    static const uint32_t edges[] = {
        0x00000000u, 0x00000001u, 0x00000002u, 0x0000001fu,
        0x00000020u, 0x7ffffffeu, 0x7fffffffu, 0x80000000u,
        0x80000001u, 0xfffffffeu, 0xffffffffu, 0x0000ffffu,
        0xffff0000u, 0x55555555u, 0xaaaaaaaau,
    };
    switch (below(4)) {
    case 0:
      return edges[below(sizeof(edges) / sizeof(edges[0]))];
    case 1:
      return u32() & 0xffu;
    default:
      return u32();
    }
  }

  bool check(bool ok, const char *fmt, ...) {
    ++checks_;
    if (ok)
      return true;
    ++errors_;
    if (errors_ <= kMaxReported) {
      std::va_list ap;
      va_start(ap, fmt);
      std::printf("[%s] FAIL: ", name_);
      std::vprintf(fmt, ap);
      std::printf("\n");
      va_end(ap);
    }
    return false;
  }

  bool check_eq(uint32_t got, uint32_t exp, const char *what) {
    return check(got == exp, "%s: got 0x%08x expected 0x%08x", what, got, exp);
  }

  int finish() const {
    if (errors_ == 0) {
      std::printf("[%s] PASS (%" PRIu64 " checks)\n", name_, checks_);
      return EXIT_SUCCESS;
    }
    std::printf("[%s] FAILED: %" PRIu64 " of %" PRIu64 " checks (seed=%" PRIu64
                ")\n",
                name_, errors_, checks_, seed_);
    return EXIT_FAILURE;
  }

private:
  static constexpr uint64_t kMaxReported = 20;

  static uint64_t pick_seed(int argc, char **argv) {
    for (int i = 1; i < argc; ++i)
      if (std::strncmp(argv[i], "+seed=", 6) == 0)
        return std::strtoull(argv[i] + 6, nullptr, 0);
    if (const char *env = std::getenv("TB_SEED"))
      return std::strtoull(env, nullptr, 0);
    return 1;
  }

  const char *name_;
  uint64_t seed_;
  std::mt19937_64 rng_;
  uint64_t checks_ = 0;
  uint64_t errors_ = 0;
};

} // namespace tb

#endif
