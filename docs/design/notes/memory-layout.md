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
