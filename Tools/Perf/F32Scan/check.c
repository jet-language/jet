/* The MPFR half of the exhaustive binary32 scan (see run.sh). It reads the
   little-endian 32-bit result words scan.jet writes for the binary32 inputs
   whose bits lie in [LO, HI), in order, and compares each with the binary32
   MPFR rounds the exact result to: precision 24, round to nearest, exponent
   range [-148, 128], then mpfr_check_range and mpfr_subnormalize. A NaN
   matches any NaN, and a NaN input expects a NaN.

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
};

static int is_nan_word(uint32_t w) { return (w & 0x7fffffffu) > 0x7f800000u; }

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
    if (!fn) {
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
    mpfr_t x, y;
    mpfr_init2(x, 24);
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
            if (is_nan_word(input)) {
                want_word = 0x7fc00000u;
            } else if (rsqrt && input == 0x80000000u) {
                want_word = 0xff800000u;
            } else {
                float in, out;
                memcpy(&in, &input, 4);
                mpfr_set_flt(x, in, MPFR_RNDN);
                int inexact = fn(y, x, MPFR_RNDN);
                inexact = mpfr_check_range(y, inexact, MPFR_RNDN);
                mpfr_subnormalize(y, inexact, MPFR_RNDN);
                out = mpfr_get_flt(y, MPFR_RNDN);
                memcpy(&want_word, &out, 4);
            }
            if (jet != want_word && !(is_nan_word(jet) && is_nan_word(want_word))) {
                if (misrounded < 100)
                    printf("MISROUNDED %s %08x jet %08x mpfr %08x\n", argv[1], input, jet, want_word);
                misrounded++;
            }
        }
    }
    printf("%s %llu %llu %llu %llu\n", argv[1], (unsigned long long)lo, (unsigned long long)hi,
           (unsigned long long)(hi - lo), (unsigned long long)misrounded);
    return misrounded ? 1 : 0;
}
