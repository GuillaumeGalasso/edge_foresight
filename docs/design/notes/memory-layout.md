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

Sizes are defined in the board devicetree overlay and checked by `scripts/build-board.sh` against the 80 % budget.

## RAM

- Static allocation only; the tensor arena is sized at build time.
- Reference point: the Zephyr `tflm_neutron` sample uses about 55 % of the RAM of the board, mostly because the model is copied to RAM (≈ 95 KB) next to a ≈ 60 KB tensor arena. Executing the model from flash removes the copy.
- Stack usage of each thread is measured with the Zephyr thread analyzer and recorded here.

### Measured (M1, FRDM-MCXN947)

| Build | Flash | RAM |
|---|---|---|
| `dev` (with the diagnostic shell) | 98 188 B (4.7 %) | 93 048 B (28.4 %) |
| `prod` (no shell) | ≈ 71 KB (3.4 %) | ≈ 89 KB (27 %) |

Production measured just before the recovery request; it adds a few bytes. The shell costs about 27 KB of flash and 4 KB of RAM, in development only. Most of the RAM is the sample buffers of the application, on purpose: the ring buffer (≈ 48 KB, two windows ahead, so the processing may lag without loss) and the window buffer (≈ 24 KB, the window in progress, contiguous). The rest (≈ 17 KB) is the kernel, the thread stacks, the log and the console queues.

Levers, should the model need the room (tensor arena, M2): process a window in place in the ring buffer when it is contiguous (up to 24 KB); a compact sample (three 16-bit axes and a short sequence number, 8 bytes instead of 12; about 24 KB); a smaller ring (one window and a half), at the cost of margin against loss.
