# Math

Numbers, exact arithmetic, operators, randomness and numeric compute.

Run a lesson from the repository root, for example `jet run Examples/Math/<Lesson>.jet`. Each lesson's expected output sits beside it as `<Lesson>.out`.

## Lessons

- [ApproxIntoFloat](ApproxIntoFloat.jet) — A whole number that meets a Float converts with an exact check, so a value no Float holds stops.
- [BitNot](BitNot.jet) — Integer `~` flips bits; `!` only negates Bool.
- [Combinatorics](Combinatorics.jet) — core.math.combinatorics generates over any element type; list methods cover the sequence work.
- [Complex32](Complex32.jet) — Single-precision complex numbers sharing the same operations at F32 precision, with lossless widening and fallible narrowing.
- [ComplexConjugate](ComplexConjugate.jet) — Complex.conj() and Complex32.conj() return the conjugate at the value's own precision.
- [Constants](Constants/) — core.math constants: PI, E, TAU, INFINITY and NAN are comptime values, read as `math.PI`, never called.
- [CoreMathReferenceValues](CoreMathReferenceValues.jet) — sqrt, floor, ceil, trunc, fabs, fmod, fma, cmp, the class tests and the bit casts at signed zeros, infinities, NaNs, subnormals and huge arguments, each within one ulp of MPFR's correctly rounded result.
- [CoreNominalIdentity](CoreNominalIdentity.jet) — A Core type has one nominal identity: bare `Complex`, `math.Complex` and a second module alias name one declaration, so values pass between them.
- [Decimal](Decimal.jet) — Decimal literals use exact base-10 arithmetic.
- [ExpMinusOne](ExpMinusOne.jet) — 2^x - 1 and 10^x - 1, correctly rounded: the same bits on every tier, and full precision for small x, where exp2(x) - 1 cancels.
- [F32CorrectlyRounded](F32CorrectlyRounded.jet) — An all-F32 call of a correctly rounded function returns the correctly rounded F32, never the Float result rounded a second time.
- [F32SameWidth](F32SameWidth.jet) — Elementary `core.math` functions accept `F32` and return `F32` at the same width with no widening.
- [FloatExactOps](FloatExactOps.jet) — IEEE 754 exact operations: ties-to-even rounding, rounding into a fixed width, the IEEE remainder, signed-zero min and max, total order and NaN payloads.
- [FloatToInt](FloatToInt.jet) — An integer head converts a Float exactly: a whole, finite value in the head's range becomes that integer, and any other value stops.
- [FloatToIntStop](FloatToIntStop.jet) — An integer head stops on a Float that isn't whole; it never rounds.
- [FloorDiv](FloorDiv.jet) — Floor division: infix `/%` divides and rounds the answer down, and `/%=` divides a mutable binding in place.
- [Fraction](Fraction.jet)
- [HalfTurnTrig](HalfTurnTrig.jet) — sin, cos and tan of pi * x, correctly rounded. They give the same bits on every tier, and exact answers stay exact.
- [IntDiv](IntDiv.jet) — What `/` answers: the true quotient, always.
- [IntExact](IntExact.jet) — Default Int is exact, with a machine-word fast path and spill.
- [IntPowNegativeStop](IntPowNegativeStop.jet) — A negative runtime exponent stops; it never returns a sentinel.
- [InverseHalfTurnTrig](InverseHalfTurnTrig.jet) — asin, acos, atan and atan2 divided by pi, correctly rounded: angles in half-turns, with the same bits on every tier and exact angles exact.
- [LogOnePlus](LogOnePlus.jet) — log2(1 + x) and log10(1 + x), correctly rounded: the same bits on every tier, and full precision for small x, where 1 + x rounds x away.
- [LowFloats](LowFloats.jet) — F16 and BF16 numbers round every operation once to nearest-even; F8E4M3 and F8E5M2 are 8-bit storage formats whose arithmetic widens to F32 and rounds back once.
- [MathAudit](MathAudit.jet) — core.math owns libm breadth, integer safety, and the remaining high-witness float/decompose gaps.
- [MixedTypes](MixedTypes.jet)
- [Modulo](Modulo.jet) — Two remainders.
- [MoreMath](MoreMath.jet)
- [NumericFloor](NumericFloor.jet) — Numeric floor flagship for Examples/Math/.
- [NumericMethods](NumericMethods.jet) — One numeric meaning on AOT, run, and compile time.
- [PowerOperator](PowerOperator.jet) — Power is a numeric method; ^ only hands over ownership.
- [Powers](Powers.jet) — x^n for a whole n and e^(y ln x), correctly rounded: the same bits on every tier, exact powers exact, and every Int exponent taken exactly.
- [PreludeMinMaxClamp](PreludeMinMaxClamp.jet) — `min`, `max` and `clamp` are prelude names over one ordered type, with no import.
- [RandomAudit](RandomAudit.jet)
- [RandomSampling](RandomSampling.jet) — core.math.random keeps every draw on an explicit seeded state.
- [RandomSeededSequence](RandomSeededSequence.jet)
- [ReciprocalSquareRoot](ReciprocalSquareRoot.jet) — 1/sqrt(x) correctly rounded, and powers of ten. Both give the same bits on every tier.
- [Roots](Roots.jet) — The nth root of x and (1 + x)^n for a whole n, correctly rounded: the same bits on every tier, exact roots exact, and 1 + x never rounded first.
- [Roundings](Roundings.jet) — math.trunc, floor, ceil, round and round_even keep the type they are given, for every number type and both tie rules.
- [Spaceship](Spaceship.jet) — Primitive `<=>`, Ordering combinators, and a user comparator.
- [SplittableRandom](SplittableRandom.jet) — Keyed splittable `RNG` (`rng.split(key…)` and `random.rng(seed, key…)`): child streams depend only on parent seed and keys across split orders, concurrent tasks, and tiers.
- [TypedAbs](TypedAbs.jet)
- [XorOperator](XorOperator.jet) — Bitwise exclusive-or: infix `~` keeps a bit where exactly one side has it — the exclusive variant of `|`.

## Compute

- [ComputeAutoDiff](Compute/ComputeAutoDiff.jet)
- [ComputeCapabilities](Compute/ComputeCapabilities.jet)
- [ComputeDevice](Compute/ComputeDevice.jet)
- [ComputeErrorDetail](Compute/ComputeErrorDetail.jet) — A handled `ComputeError` shows its caller-facing sentence, its `:Debug` case and its matchable case.
- [ComputeKernel](Compute/ComputeKernel.jet)
- [ComputeLinalg](Compute/ComputeLinalg.jet)
- [ComputeNDArray](Compute/ComputeNDArray.jet)
- [ComputeSIMD](Compute/ComputeSIMD.jet)
- [ComputeSerialize](Compute/ComputeSerialize.jet) — A tensor round-trips its canonical text form with shape, values and profile; a damaged payload is refused.
- [ComputeTensor](Compute/ComputeTensor.jet)
- [ComputeViews](Compute/ComputeViews.jet) — Bracket windows read and write whole first-axis slabs of a tensor.
- [ComputeVulkanWebGPU](Compute/ComputeVulkanWebGPU.jet)
- [Fft](Compute/Fft.jet) — The rank-1 FFT on empty, singleton, power-of-two, prime and composite lengths.
- [KernelHelper](Compute/KernelHelper.jet) — A `#Kernel(.parallel)` calls its module's ordinary helpers; sema proves each one it reaches under the kernel's obligations.
