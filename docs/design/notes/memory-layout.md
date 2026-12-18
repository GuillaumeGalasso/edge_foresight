# Design note — Memory layout (FRDM-MCXN947)

| | |
|---|---|
| **Status** | Draft — sizes fixed when the first model and the bootloader are integrated |
| **Requirements** | SYS-PERF-004, SYS-SEC-010, SYS-SEC-011, SYS-FUNC-031 |
| **Decisions** | ADR-0004 (model artifacts, storage and update) |
| **Architecture** | [Deployment view](../architecture.md#7-deployment-view) |

## Flash partitions (initial proposal)

| Partition | Content | Size |
|---|---|---|
| `boot_partition` | MCUboot | TBD (≈ 64 KB) |
| `slot0_partition` | Active application image | TBD |
| `slot1_partition` | Update image (swap) | Same as slot0 |
| `model_a` / `model_b` | Active / staged model artifact | TBD (model ≈ 100 KB today) |
| `storage_partition` | Settings, crash dump | TBD |

Sizes will be defined in the board devicetree overlay and checked against the 80 % budget of SYS-PERF-004 (check to automate in the CI).

## RAM

- Static allocation only; the tensor arena is sized at build time.
- Reference point: the Zephyr `tflm_neutron` sample uses about 55 % of the RAM of the board, mostly because the model is copied to RAM (≈ 95 KB) next to a ≈ 60 KB tensor arena. Executing the model from flash removes the copy.
- Stack usage of each thread is measured on the board and recorded below.

### Measured (FRDM-MCXN947)

| Build | Flash | RAM |
|---|---|---|
| `dev` (with the diagnostic shell) | 102 432 B (4.9 %) | 98 696 B (30.1 %) |
| `prod` (no shell) | 72 248 B (3.4 %) | 90 304 B (27.6 %) |

Built from scratch, after the stack sizing below (acquisition at 1792 bytes) and the console arbiter ([ADR-0009](../adr/0009-console-output-arbiter.md)): the stack sizing removed 1 792 B of RAM from both builds, against the first sizing; the arbiter adds 3 072 B in production (log buffer, 4 KB instead of 1 KB) and about 7 KB in development (log buffer and shell queue). The shell costs about 30 KB of flash and 8 KB of RAM (its log queue included), in development only. Most of the RAM is the sample buffers of the application, on purpose: the ring buffer (≈ 48 KB, two windows ahead, so the processing may lag without loss) and the window buffer (≈ 24 KB, the window in progress, contiguous). The rest (≈ 17 KB) is the kernel, the thread stacks, the log and the console queues.

Levers, should the model need the room (tensor arena): process a window in place in the ring buffer when it is contiguous (up to 24 KB); a compact sample (three 16-bit axes and a short sequence number, 8 bytes instead of 12; about 24 KB); a smaller ring (one window and a half), at the cost of margin against loss.

### Thread stacks (measured)

**Method.** Measured by the tests on the board (`scripts/hw-test.sh`, [testing note](testing.md)): after each test of each scenario, the stack peak of every thread (`kernel thread stacks`); the run keeps the highest peak of each thread over every test, and fails when one goes above 75 % of the size. Zephyr fills each stack with a known pattern when the thread is created; "usage" is the deepest byte overwritten since the boot, the **peak observed** on the paths that ran, not a worst case. Each test starts from a reset, so a peak belongs to one test.

**Rule.** Size = peak ÷ 0.7, rounded up to a multiple of 256 bytes: at least 30 % margin over the peak observed. The check fails above 75 %, so a few bytes of variation do not break it while a drift shows.

| Thread | Peak | Size | Peak / size | Highest in |
|---|---|---|---|---|
| Shell (Zephyr) | 1416 | 2048 | 69 % | Diagnostic commands while running |
| Acquisition | 1096 | 1792 | 61 % | Read errors, then silence (`sensor_stops_responding`) |
| Communication | 844 | 1280 | 66 % | Every scenario |
| Processing | 784 | 1280 | 61 % | Sensor falling silent (`end_of_recording`) |
| Logging (Zephyr) | 248 | 768 | 32 % | Every scenario |
| Health | 248 | 512 | 48 % | Every scenario |
| Interrupts (`IRQ 00`) | 264 | 2048 | 13 % | Every scenario |
| Idle | 64 | 320 | 20 % | Every scenario |

Bytes, FRDM-MCXN947, Zephyr v4.5.0, development build, every scenario but the endurance one. The first automated run found the acquisition at 1096 bytes of 1280 (86 %) on the path of the read errors, which the measurements by hand had not run (normal run, sensor falling silent): its stack went from 1280 to 1792 bytes. The other application stacks came from the first sizing (1536, 2048, 1536 and 1536 bytes) down to the measured sizes. The shell, logging, interrupt and idle stacks keep the Zephyr defaults; the logging thread only copies the messages for the shell, which prints them ([ADR-0009](../adr/0009-console-output-arbiter.md)); the interrupt stack is the next lever (about 1.5 KB) once the interrupts of the real sensor are measured.

**Limits of the measurement.**
- Only the paths that ran: an error branch, a time-out or a recovery during a burst that no scenario provokes is not in the peak (the read errors were missing until the tests on the board ran them).
- Development build only: the production build has no shell, other log levels and may inline differently; it is not measured (no shell to ask).
- A change of compiler, optimisation or Zephyr version invalidates the figures: measure again.
- On the Cortex-M33, the interrupts run on their own stack, but each exception first saves the interrupted context on the stack of the thread (32 bytes, 104 when the thread uses the floating-point unit): a peak reached just as an interrupt arrives goes a little higher.

**CPU.** During the normal run, the idle thread holds 97 to 99 % of the cycles since the boot, the communication about 1 %. It is an average since the boot: it says the mean load is low, not that deadlines are met, nor what a short burst costs. Latency and peaks need a trace over time (tracing, see the [roadmap](../../../ROADMAP.md)).

