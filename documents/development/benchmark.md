# Benchmarks

The image's own suite, `Benchmark testStandardToFile:` (class Benchmark, Kim
McCall, "The Smalltalk-80 Benchmarks", *Smalltalk-80: Bits of History,
Words of Advice*, chapter 9), run on 21 December 2026 on both builds (first, then after the speed-ups below), and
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
| Board vs Dorado | **6.1× faster** (first run 2.7×) | 6.5× faster (first 3.4×) |
| Board vs Dolphin | 52× faster | |
| PC vs Dorado | 220× faster (first 79×) | 202× faster |
| PC vs board | 36× faster | |

McCall finds activation and return the best single predictor of overall
speed, and the board's figures for it follow its macro means.

## Speed-ups (21 December 2026)

Measured with a time breakdown in the 5-second progress log (`ms : run,
collect, screen, io, idle`). At first, busy, the board spent about 23% of
its time collecting, and even idle it collected 3.5 times a second
(55 ms each).

| Change | Board, macro mean vs Dorado |
| --- | --- |
| First run | 2.7× |
| Reuse method contexts that nothing else can refer to | |
| + collect without compacting unless space is short | 5.5× |
| + 256 KB L2 cache in front of the PSRAM (was 128 KB) | 5.7× |
| + the screen drawn on core 1, a byte at a time through a table | 6.1× |

- **Context reuse** (interp.c). A MethodContext that returns goes on a
  free list and is used for the next send, unless something else may
  refer to it: it was pushed as `thisContext` (which also makes every
  block), it called a block, it was stored in a Process at a switch, or it
  came with the image. Such contexts, and their senders, are marked
  *exposed* (an object table bit, not saved) and left to the collector.
  The lists are emptied before each collection. Most sends now reuse a
  context (about 180,000 per 5 seconds when idle), and the PC's macro
  tests ran 2.8× faster.
- **Collecting without compacting.** With 16-bit OOPs the object table
  (32,768 entries) runs out long before the 1M words do, so most
  collections now only mark and free OOPs; the heap is compacted (moving
  objects in PSRAM, after sorting them) only when fewer than 256K words
  are free, and always before a snapshot.
- **Core 1.** The interpreter's core works out what changed each frame (a
  job: the bits, up to three areas, the cursor) and the screen task on
  core 1 (priority 6, above USB) draws it, a line at a time in internal
  RAM, which the display's DMA copies to the frame buffer. If it is
  still busy the frame is skipped and the areas wait. The object memory
  calls a hook (`omBeforeMove`) that waits for it before compacting or
  loading. The runtime draws the same job at once.
- Already set: `-O2` (performance), 360 MHz, PSRAM hex mode at 200 MHz.

Now the board is 85% idle when idle; when busy, the interpreter itself is
about 90% of the time, so the next gains are in it (the bytecode
dispatch, and keeping hot objects out of PSRAM).

## Notes

- Times are block time minus the time of an empty loop, from the
  millisecond clock. The PC's times are now mostly a few milliseconds or
  less, so its figures are rough; the macro tests are the meaningful ones.
- On the board, testShortBranch in the first run gave −4.8 s: the empty
  loop was held up by about 5 s. Run again it gave 0.108 s, used above.
- A run where `control.py get` read the results file while the suite was
  still writing it stopped partway; reading it after the suite finishes
  is fine (to be looked into).
- The keyboard tests time simulated typing.
- † McCall's figures are from an OCR of the scanned book; where the OCR
  lost a decimal point the value was read by its magnitude, and these
  marked ones are uncertain.

## Results (seconds)

| Test | Dolphin | Dorado | Board (first) | Board (now) | PC (now) | Board vs Dorado | PC vs Dorado |
| --- | --- | --- | --- | --- | --- | --- | --- |
| **Micro** | | | | | | | |
| testLoadInstVar | 4.47 | 0.28 | 0.108 | 0.108 | 0.002 | 2.6× | 140.0× |
| testLoadTempNRef | 4.37 | 0.28 | 0.105 | 0.108 | 0.002 | 2.6× | 140.0× |
| testLoadTempRef | 6.42 | 0.4 | 0.106 | 0.108 | 0.002 | 3.7× | 200.0× |
| testLoadQuickConstant | 7.31 | 0.5 | 0.229 | 0.235 | 0.004 | 2.1× | 125.0× |
| testLoadLiteralNRef | 4.46 | 0.28 | 0.112 | 0.108 | 0.002 | 2.6× | 140.0× |
| testLoadLiteralIndirect | 7.33 | 0.49 | 0.118 | 0.115 | 0.002 | 4.3× | 245.0× |
| testPopStoreInstVar | 3.12 | 0.18 | 0.1 | 0.101 | 0.002 | 1.8× | 90.0× |
| testPopStoreTemp | 3.58 | 0.18 | 0.103 | 0.103 | 0.002 | 1.7× | 90.0× |
| test3plus4 | 3.48 | 0.16 | 0.115 | 0.117 | 0.002 | 1.4× | 80.0× |
| test3lessThan4 | 3.47 | 0.18 | 0.117 | 0.116 | 0.002 | 1.6× | 90.0× |
| test3times4 | 6.58 | 0.4 | 0.115 | 0.114 | 0.002 | 3.5× | 200.0× |
| test3div4 | 4.22 | 0.57 | 0.012 | 0.012 | 0.001 | 47.5× | 570.0× |
| test16bitArith | 5.55 | 0.65 | 1.25 | 0.695 | 0.019 | 0.9× | 34.2× |
| testLargeIntArith † | 6.38 | 0.08 | 0.089 | 0.08 | 0.002 | 1.0× | 40.0× |
| testActivationReturn | 11.07 | 1.01 | 0.3 | 0.155 | 0.005 | 6.5× | 202.0× |
| testShortBranch | 2.04 | 0.12 | 0.108 | 0.113 | 0.002 | 1.1× | 60.0× |
| testWhileLoop | 7.04 | 0.44 | 0.434 | 0.286 | 0.006 | 1.5× | 73.3× |
| testArrayAt | 2.48 | 0.19 | 0.057 | 0.041 | 0 | 4.6× | – |
| testArrayAtPut | 2.93 | 0.22 | 0.067 | 0.048 | 0.001 | 4.6× | 220.0× |
| testStringAt | 2.45 | 0.19 | 0.055 | 0.04 | 0 | 4.8× | – |
| testStringAtPut | 3.16 | 0.23 | 0.071 | 0.048 | 0.001 | 4.8× | 230.0× |
| testSize | 1.79 | 0.15 | 0.043 | 0.032 | -0.001 | 4.7× | – |
| testPointCreation † | 1.66 | 0.38 | 0.079 | 0.04 | 0.001 | 9.5× | 380.0× |
| testStreamNext | 10.15 | 0.91 | 0.068 | 0.046 | 0.001 | 19.8× | 910.0× |
| testStreamNextPut | 12.32 | 1.05 | 0.152 | 0.061 | 0.001 | 17.2× | 1050.0× |
| testEQ | 5.71 | 0.37 | 0.17 | 0.114 | 0.003 | 3.2× | 123.3× |
| testClass | 1.62 | 0.13 | 0.022 | 0.018 | 0 | 7.2× | – |
| testBlockCopy † | 15.59 | 0.53 | 0.209 | 0.137 | 0.001 | 3.9× | 530.0× |
| testValue | 4.25 | 0.25 | 0.089 | 0.066 | 0.002 | 3.8× | 125.0× |
| testCreation | 4.03 | 0.35 | 0.113 | 0.084 | 0.002 | 4.2× | 175.0× |
| testPointX | 4.84 | 0.35 | 0.187 | 0.124 | 0.003 | 2.8× | 116.7× |
| testLoadThisContext | 6.04 | 0.4 | 0.164 | 0.126 | 0.002 | 3.2× | 200.0× |
| testBasicAt | 2.31 | 0.19 | 0.061 | 0.04 | 0.001 | 4.8× | 190.0× |
| testBasicAtPut | 2.79 | 0.22 | 0.064 | 0.048 | 0.001 | 4.6× | 220.0× |
| testPerform | 2.02 | 0.3 | 0.078 | 0.056 | 0.001 | 5.4× | 300.0× |
| testStringReplace † | 0.88 | 0.106 | 0.469 | 0.314 | 0.009 | 0.3× | 11.8× |
| testAsFloat † | 2.40 | 0.26 | 0.005 | 0.004 | 0 | 65.0× | – |
| testFloatingPointAddition | 2.81 | 0.25 | 0.006 | 0.027 | 0.001 | 9.3× | 250.0× |
| testBitBLT | 2.32 | 0.4 | 0.101 | 0.099 | 0.003 | 4.0× | 133.3× |
| testTextScanning | 1.65 | 0.32 | 0.079 | 0.053 | 0.001 | 6.0× | 320.0× |
| **Macro** | | | | | | | |
| testClassOrganizer | 12.30 | 1.25 | 0.348 | 0.185 | 0.005 | 6.8× | 250.0× |
| testPrintDefinition | 8.49 | 0.84 | 0.276 | 0.139 | 0.006 | 6.0× | 140.0× |
| testPrintHierarchy | 8.28 | 1.00 | 0.314 | 0.161 | 0.004 | 6.2× | 250.0× |
| testAllCallsOn | 19.06 | 1.57 | 0.555 | 0.379 | 0.007 | 4.1× | 224.3× |
| testAllImplementors | 6.13 | 0.61 | 0.206 | 0.083 | 0.002 | 7.3× | 305.0× |
| testInspect | 15.55 | 1.83 | 0.286 | 0.107 | 0.004 | 17.1× | 457.5× |
| testCompiler | 19.90 | 2.17 | 0.65 | 0.252 | 0.009 | 8.6× | 241.1× |
| testDecompiler | 12.29 | 1.34 | 0.411 | 0.184 | 0.005 | 7.3× | 268.0× |
| testKeyboardLookAhead | 3.37 | 0.49 | 0.406 | 0.137 | 0.005 | 3.6× | 98.0× |
| testKeyboardSingle | 10.12 | 1.47 | 1.13 | 0.477 | 0.01 | 3.1× | 147.0× |
| testTextDisplay | 9.28 | 1.20 | 0.656 | 0.209 | 0.005 | 5.7× | 240.0× |
| testTextFormatting | 8.64 | 1.11 | 0.439 | 0.184 | 0.005 | 6.0× | 222.0× |
| testTextEditing | 24.83 | 4.07 | 1.31 | 0.734 | 0.02 | 5.5× | 203.5× |
