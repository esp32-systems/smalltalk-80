# Benchmarks

The image's own suite, `Benchmark testStandardToFile:` (class Benchmark, Kim
McCall, "The Smalltalk-80 Benchmarks", *Smalltalk-80: Bits of History,
Words of Advice*, chapter 9), run on 21 December 2026 on both builds, and
compared with McCall's Table 9.1 (raw times, seconds, for the whole test).

- **Board:** ESP32-P4-PC, the Smalltalk screen 1280 × 720, image with
  HostFiles (results to `board.timing` on the SD card).
- **PC:** the SDL3 runtime, headless, 640 × 480 (results to `pc.timing`).
- **Dolphin:** McCall's column A (Xerox, microcode, 40 MHz Dolphin).
- **Dorado:** McCall's column C (Xerox, microcode, Dorado), the fastest
  machine in 1983.

## Summary

| | Macro tests, geometric mean | Activation and return |
| --- | --- | --- |
| Board vs Dorado | **2.7× faster** | 3.4× faster |
| Board vs Dolphin | 23× faster | |
| PC vs Dorado | 79× faster | 31× faster |
| PC vs board | 29× faster | |

McCall finds activation and return the best single predictor of overall
speed, and the board's figure for it (3.4×) agrees with its macro mean.

## Notes

- Times are block time minus the time of an empty loop, from the
  millisecond clock. The PC's micro-test times are only a few
  milliseconds, so they are rough (some are 0); its macro figures are
  better, and the macro tests are the meaningful ones.
- On the board, testShortBranch first gave −4.8 s: the empty loop was held
  up by about 5 s (a pause in the VM, not yet explained). Run again three
  times it gave 0.109, 0.106 and 0.109 s; 0.108 is used.
- The keyboard tests time waiting for typed input and are not meaningful
  here.
- † McCall's figures are from an OCR of the scanned book; where the OCR
  lost a decimal point the value was read by its magnitude, and these
  marked ones are uncertain.
- The VM allocates a new context for every send and nothing reuses them,
  so even when idle it collects several times a second: reusing contexts
  is the first speed-up to try (plan stage 9).

## Results (seconds)

| Test | Dolphin | Dorado | Board | PC | Board vs Dorado | PC vs Dorado |
| --- | --- | --- | --- | --- | --- | --- |
| **Micro** | | | | | | |
| testLoadInstVar | 4.47 | 0.28 | 0.108 | 0.017 | 2.6× | 16.5× |
| testLoadTempNRef | 4.37 | 0.28 | 0.105 | 0.019 | 2.7× | 14.7× |
| testLoadTempRef | 6.42 | 0.4 | 0.106 | 0.02 | 3.8× | 20.0× |
| testLoadQuickConstant | 7.31 | 0.5 | 0.229 | 0.023 | 2.2× | 21.7× |
| testLoadLiteralNRef | 4.46 | 0.28 | 0.112 | 0.003 | 2.5× | 93.3× |
| testLoadLiteralIndirect | 7.33 | 0.49 | 0.118 | 0.004 | 4.2× | 122.5× |
| testPopStoreInstVar | 3.12 | 0.18 | 0.1 | 0.005 | 1.8× | 36.0× |
| testPopStoreTemp | 3.58 | 0.18 | 0.103 | 0.012 | 1.7× | 15.0× |
| test3plus4 | 3.48 | 0.16 | 0.115 | 0.023 | 1.4× | 7.0× |
| test3lessThan4 | 3.47 | 0.18 | 0.117 | 0.021 | 1.5× | 8.6× |
| test3times4 | 6.58 | 0.4 | 0.115 | 0.012 | 3.5× | 33.3× |
| test3div4 | 4.22 | 0.57 | 0.012 | 0.001 | 47.5× | 570.0× |
| test16bitArith | 5.55 | 0.65 | 1.25 | 0.219 | 0.5× | 3.0× |
| testLargeIntArith † | 6.38 | 0.08 | 0.089 | 0.012 | 0.9× | 6.7× |
| testActivationReturn | 11.07 | 1.01 | 0.3 | 0.033 | 3.4× | 30.6× |
| testShortBranch | 2.04 | 0.12 | 0.108 | 0.056 | 1.1× | 2.1× |
| testWhileLoop | 7.04 | 0.44 | 0.434 | 0.077 | 1.0× | 5.7× |
| testArrayAt | 2.48 | 0.19 | 0.057 | 0.007 | 3.3× | 27.1× |
| testArrayAtPut | 2.93 | 0.22 | 0.067 | 0.009 | 3.3× | 24.4× |
| testStringAt | 2.45 | 0.19 | 0.055 | 0.007 | 3.5× | 27.1× |
| testStringAtPut | 3.16 | 0.23 | 0.071 | 0.007 | 3.2× | 32.9× |
| testSize | 1.79 | 0.15 | 0.043 | 0.006 | 3.5× | 25.0× |
| testPointCreation † | 1.66 | 0.38 | 0.079 | 0.014 | 4.8× | 27.1× |
| testStreamNext | 10.15 | 0.91 | 0.068 | 0.009 | 13.4× | 101.1× |
| testStreamNextPut | 12.32 | 1.05 | 0.152 | 0.009 | 6.9× | 116.7× |
| testEQ | 5.71 | 0.37 | 0.17 | 0.018 | 2.2× | 20.6× |
| testClass | 1.62 | 0.13 | 0.022 | 0.003 | 5.9× | 43.3× |
| testBlockCopy † | 15.59 | 0.53 | 0.209 | 0.035 | 2.5× | 15.1× |
| testValue | 4.25 | 0.25 | 0.089 | 0.004 | 2.8× | 62.5× |
| testCreation | 4.03 | 0.35 | 0.113 | 0.01 | 3.1× | 35.0× |
| testPointX | 4.84 | 0.35 | 0.187 | 0.004 | 1.9× | 87.5× |
| testLoadThisContext | 6.04 | 0.4 | 0.164 | 0.004 | 2.4× | 100.0× |
| testBasicAt | 2.31 | 0.19 | 0.061 | 0.001 | 3.1× | 190.0× |
| testBasicAtPut | 2.79 | 0.22 | 0.064 | 0.002 | 3.4× | 110.0× |
| testPerform | 2.02 | 0.3 | 0.078 | 0.004 | 3.8× | 75.0× |
| testStringReplace † | 0.88 | 0.106 | 0.469 | 0.013 | 0.2× | 8.2× |
| testAsFloat † | 2.40 | 0.26 | 0.005 | 0 | 52.0× | – |
| testFloatingPointAddition | 2.81 | 0.25 | 0.006 | 0.004 | 41.7× | 62.5× |
| testBitBLT | 2.32 | 0.4 | 0.101 | 0.006 | 4.0× | 66.7× |
| testTextScanning | 1.65 | 0.32 | 0.079 | 0.003 | 4.1× | 106.7× |
| **Macro** | | | | | | |
| testClassOrganizer | 12.30 | 1.25 | 0.348 | 0.014 | 3.6× | 89.3× |
| testPrintDefinition | 8.49 | 0.84 | 0.276 | 0.011 | 3.0× | 76.4× |
| testPrintHierarchy | 8.28 | 1.00 | 0.314 | 0.012 | 3.2× | 83.3× |
| testAllCallsOn | 19.06 | 1.57 | 0.555 | 0.019 | 2.8× | 82.6× |
| testAllImplementors | 6.13 | 0.61 | 0.206 | 0.007 | 3.0× | 87.1× |
| testInspect | 15.55 | 1.83 | 0.286 | 0.008 | 6.4× | 228.8× |
| testCompiler | 19.90 | 2.17 | 0.65 | 0.025 | 3.3× | 86.8× |
| testDecompiler | 12.29 | 1.34 | 0.411 | 0.016 | 3.3× | 83.8× |
| testKeyboardLookAhead | 3.37 | 0.49 | 0.406 | 0.01 | 1.2× | 49.0× |
| testKeyboardSingle | 10.12 | 1.47 | 1.13 | 0.028 | 1.3× | 52.5× |
| testTextDisplay | 9.28 | 1.20 | 0.656 | 0.015 | 1.8× | 80.0× |
| testTextFormatting | 8.64 | 1.11 | 0.439 | 0.024 | 2.5× | 46.2× |
| testTextEditing | 24.83 | 4.07 | 1.31 | 0.057 | 3.1× | 71.4× |
