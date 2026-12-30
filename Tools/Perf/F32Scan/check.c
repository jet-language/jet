/* The MPFR half of the exhaustive binary32 scan (see run.sh). It reads the
   little-endian 32-bit result words scan.jet writes for the binary32 inputs
   whose bits lie in [LO, HI), in order, and compares each with the binary32
   MPFR rounds the exact result to: precision 24, round to nearest, exponent
   range [-148, 128], then mpfr_check_range and mpfr_subnormalize. A NaN
   matches any NaN, and a NaN input expects a NaN.

   A function of two operands (the table `pairs`) takes the scanned input first
   and the second operand `second` derives from it, the law scan.jet applies
   too. That covers every first operand once, not every pair: 2^64 pairs are
   out of reach of any scan. A signaling NaN operand expects a NaN (IEEE
   754-2019 6.2; MPFR has only one NaN).

   One convention differs from MPFR's and follows IEEE 754-2019 (9.2):
   rSqrt(-0) is -inf, where mpfr_rec_sqrt gives +inf.

   usage: check FUNCTION LO HI   prints one MISROUNDED line per differing
                                 input (the first 100), then one summary line
          check --version        prints the MPFR and GMP versions
   Exit: 0 every input correctly rounded, 1 some misrounded, 2 usage,
         3 fewer result words than inputs. */
#include <gmp.h>
#include <mpfr.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef int (*unary)(mpfr_ptr, mpfr_srcptr, mpfr_rnd_t);
typedef int (*binary)(mpfr_ptr, mpfr_srcptr, mpfr_srcptr, mpfr_rnd_t);

static int lgamma_value(mpfr_ptr y, mpfr_srcptr x, mpfr_rnd_t r) {
    int sign;
    return mpfr_lgamma(y, &sign, x, r);
}

static const struct {
    const char *name;
    unary fn;
} functions[] = {
    {"exp", mpfr_exp},         {"exp2", mpfr_exp2},       {"exp10", mpfr_exp10},
    {"expm1", mpfr_expm1},     {"exp2m1", mpfr_exp2m1},   {"exp10m1", mpfr_exp10m1},
    {"log", mpfr_log},         {"log2", mpfr_log2},       {"log10", mpfr_log10},
    {"log1p", mpfr_log1p},     {"log2p1", mpfr_log2p1},   {"log10p1", mpfr_log10p1},
    {"rsqrt", mpfr_rec_sqrt},  {"cbrt", mpfr_cbrt},       {"sin", mpfr_sin},
    {"cos", mpfr_cos},         {"tan", mpfr_tan},         {"asin", mpfr_asin},
    {"acos", mpfr_acos},       {"atan", mpfr_atan},       {"sinpi", mpfr_sinpi},
    {"cospi", mpfr_cospi},     {"tanpi", mpfr_tanpi},     {"asinpi", mpfr_asinpi},
    {"acospi", mpfr_acospi},   {"atanpi", mpfr_atanpi},   {"sinh", mpfr_sinh},
    {"cosh", mpfr_cosh},       {"tanh", mpfr_tanh},       {"asinh", mpfr_asinh},
    {"acosh", mpfr_acosh},     {"atanh", mpfr_atanh},     {"erf", mpfr_erf},
    {"erfc", mpfr_erfc},       {"tgamma", mpfr_gamma},    {"lgamma", lgamma_value},
    {"sqrt", mpfr_sqrt},
};

/* The functions with a whole second operand, which its exact binary32 value
   carries: `second` gives them one of magnitude under 2^24. */
static int pow_n(mpfr_ptr y, mpfr_srcptr x, mpfr_srcptr n, mpfr_rnd_t r) {
    return mpfr_pow_si(y, x, mpfr_get_si(n, MPFR_RNDN), r);
}
static int root_n(mpfr_ptr y, mpfr_srcptr x, mpfr_srcptr n, mpfr_rnd_t r) {
    return mpfr_rootn_si(y, x, mpfr_get_si(n, MPFR_RNDN), r);
}
/* (1 + x)^n from an exact 1 + x (300 bits hold it for every binary32 x) and
   mpfr_pow_si. MPFR 4.2.2's mpfr_compound_si misrounds: for x = 0x5074cd56 and
   n = -1 it gives 0x2e85dae5, 0.5023 ulp from 1/(1 + x); 0x2e85dae6 is nearer. */
static int compound_n(mpfr_ptr y, mpfr_srcptr x, mpfr_srcptr n, mpfr_rnd_t r) {
    if (!mpfr_nan_p(x) && mpfr_cmp_si(x, -1) < 0) {
        mpfr_set_nan(y);
        return 0;
    }
    mpfr_t base;
    mpfr_init2(base, 300);
    if (mpfr_add_ui(base, x, 1, MPFR_RNDN) != 0) abort();
    int t = mpfr_pow_si(y, base, mpfr_get_si(n, MPFR_RNDN), r);
    mpfr_clear(base);
    return t;
}

/* How `second` picks: near the first operand, or for a power. */
enum { NEAR, POWER, WHOLE };
static const struct {
    const char *name;
    binary fn;
    int law;
} pairs[] = {
    {"pow", mpfr_pow, POWER},      {"powr", mpfr_powr, POWER},
    {"hypot", mpfr_hypot, NEAR},   {"atan2", mpfr_atan2, NEAR},
    {"atan2pi", mpfr_atan2pi, NEAR},
    {"pown", pow_n, WHOLE},        {"rootn", root_n, WHOLE},
    {"compoundn", compound_n, WHOLE},
};

static int is_nan_word(uint32_t w) { return (w & 0x7fffffffu) > 0x7f800000u; }
static int is_signaling(uint32_t w) { return is_nan_word(w) && !(w & 0x400000u); }

static int bit_length(uint32_t v) {
    int n = 0;
    for (; v; v >>= 1) n++;
    return n;
}

static uint32_t float_word(float f) {
    uint32_t w;
    memcpy(&w, &f, 4);
    return w;
}

/* The second operand's bits for the first operand's bits i (scan.jet's
   `second`). WHOLE: a whole number of 1 to 24 bits, either sign, its length
   uniform. The others: any word at all one time in 16, else NEAR an exponent
   within 15 of the first operand's, and POWER one that keeps x^y mostly in
   range: |y| under 2^8 / |log2 x|, a small whole y for a negative x. */
static uint32_t second(int law, uint32_t i) {
    uint32_t h = i * 1103515245u + 12345u;
    h ^= h >> 15;
    h *= 1597334677u;
    h ^= h >> 16;
    int ex = (i >> 23) & 255, pick = (h >> 23) & 255, ey;
    uint32_t sign = h & 0x80000000u;
    if (law == WHOLE) {
        int bits = (int)(h % 24u);
        return float_word((float)((1u << bits) | ((h >> 7) & ((1u << bits) - 1u)))) | sign;
    }
    if ((h & 15) == 0) return h * 1103515245u + 12345u;
    if (law == NEAR) {
        ey = ex + (pick & 31) - 15;
    } else if (i >> 31) {
        int d = ex > 127 ? ex - 127 : 127 - ex;
        return float_word((float)(1 + (int)((h >> 4) % (uint32_t)(150 / (d + 1) + 1)))) | sign;
    } else if (ex == 126 || ex == 127) {
        ey = 157 - bit_length(i > 0x3f800000u ? i - 0x3f800000u : 0x3f800000u - i) - (pick & 15);
    } else {
        ey = 134 - bit_length((uint32_t)(ex > 127 ? ex - 127 : 127 - ex)) - (pick & 15);
    }
    if (ey < 0) ey = 0;
    if (ey > 254) ey = 254;
    return (h & 0x807fffffu) | ((uint32_t)ey << 23);
}

#define WORDS (1u << 20)
static uint32_t results[WORDS];

int main(int argc, char **argv) {
    if (argc == 2 && !strcmp(argv[1], "--version")) {
        printf("MPFR %s, GMP %s\n", mpfr_get_version(), gmp_version);
        return 0;
    }
    if (argc != 4) {
        fprintf(stderr, "usage: check FUNCTION LO HI | check --version\n");
        return 2;
    }
    unary fn = NULL;
    for (size_t i = 0; i < sizeof functions / sizeof functions[0]; i++)
        if (!strcmp(functions[i].name, argv[1])) fn = functions[i].fn;
    binary two = NULL;
    int law = NEAR;
    for (size_t i = 0; i < sizeof pairs / sizeof pairs[0]; i++)
        if (!strcmp(pairs[i].name, argv[1])) two = pairs[i].fn, law = pairs[i].law;
    if (!fn && !two) {
        fprintf(stderr, "no checked function %s\n", argv[1]);
        return 2;
    }
    char *end;
    uint64_t lo = strtoull(argv[2], &end, 10), hi = strtoull(argv[3], &end, 10);
    if (hi < lo || hi > (1ull << 32)) {
        fprintf(stderr, "need 0 <= LO <= HI <= 2^32\n");
        return 2;
    }
    int rsqrt = fn == mpfr_rec_sqrt;
    mpfr_set_emin(-148);
    mpfr_set_emax(128);
    mpfr_t x, y, z;
    mpfr_init2(x, 24);
    mpfr_init2(z, 24);
    mpfr_init2(y, 24);
    uint64_t at = lo, misrounded = 0;
    while (at < hi) {
        size_t want = hi - at < WORDS ? (size_t)(hi - at) : WORDS;
        size_t got = fread(results, 4, want, stdin);
        if (got != want) {
            fprintf(stderr, "%s: result words end at input %#010llx\n", argv[1],
                    (unsigned long long)(at + got));
            return 3;
        }
        for (size_t k = 0; k < got; k++, at++) {
            uint32_t input = (uint32_t)at, jet = results[k], want_word;
            uint32_t other = two ? second(law, input) : 0;
            if (two ? is_signaling(input) || is_signaling(other) : is_nan_word(input)) {
                want_word = 0x7fc00000u;
            } else if (rsqrt && input == 0x80000000u) {
                want_word = 0xff800000u;
            } else {
                float in, out;
                memcpy(&in, &input, 4);
                mpfr_set_flt(x, in, MPFR_RNDN);
                if (two) {
                    memcpy(&in, &other, 4);
                    mpfr_set_flt(z, in, MPFR_RNDN);
                }
                int inexact = two ? two(y, x, z, MPFR_RNDN) : fn(y, x, MPFR_RNDN);
                inexact = mpfr_check_range(y, inexact, MPFR_RNDN);
                mpfr_subnormalize(y, inexact, MPFR_RNDN);
                out = mpfr_get_flt(y, MPFR_RNDN);
                memcpy(&want_word, &out, 4);
            }
            if (jet != want_word && !(is_nan_word(jet) && is_nan_word(want_word))) {
                if (misrounded < 100 && two)
                    printf("MISROUNDED %s %08x %08x jet %08x mpfr %08x\n", argv[1], input, other, jet, want_word);
                else if (misrounded < 100)
                    printf("MISROUNDED %s %08x jet %08x mpfr %08x\n", argv[1], input, jet, want_word);
                misrounded++;
            }
        }
    }
    printf("%s %llu %llu %llu %llu\n", argv[1], (unsigned long long)lo, (unsigned long long)hi,
           (unsigned long long)(hi - lo), (unsigned long long)misrounded);
    return misrounded ? 1 : 0;
}
