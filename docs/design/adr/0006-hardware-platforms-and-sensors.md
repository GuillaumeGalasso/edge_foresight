# ADR-0006: Hardware platforms and sensors

| | |
|---|---|
| **Status** | Accepted |
| **Date** | 2026-11-25 |

## Context

The project needs a microcontroller with an NPU supported by the RTOS, a heterogeneous multi-core processor for the gateway, a three-axis accelerometer for bring-up and a vibration-grade sensor for the dataset, at a cost compatible with a personal project (SYS-FUNC-002, SYS-CON-002, SYS-CON-005).

## Options considered

| Option | Strengths | Weaknesses |
|---|---|---|
| NXP FRDM-MCXN947 | eIQ Neutron NPU, Ethernet, mikroBUS, TrustZone, Zephyr NPU sample builds for it, low cost (≈ 25 $) | Smaller memory than high-end parts |
| NXP MIMXRT700-EVK | More performance and memory | About ten times the price |
| NXP FRDM-IMX93 | Cortex-A55 + Cortex-M33, Arm Ethos-U65 NPU, Linux and Zephyr support, documented inter-core communication | Older NPU generation |
| NXP FRDM-IMX95 | Newer NPU (Neutron) | About twice the price, long lead times, no Zephyr support for this board at the time |
| FXLS8974CF (MikroE Accel 4 Click) | Zephyr shield available, low cost, up to 3.2 kHz output data rate | Limited bandwidth for vibration analysis |
| IIS3DWB (MikroE Accel 14 Click) | Vibration-grade: flat bandwidth up to about 6 kHz, 26.7 kHz output data rate, low noise | No Zephyr shield yet; higher cost |

## Decision

Main microcontroller: NXP FRDM-MCXN947. Heterogeneous processor and gateway: NXP FRDM-IMX93. Accelerometers: FXLS8974CF for bring-up and first integration, IIS3DWB for the vibration dataset, one at a time on the mikroBUS socket.

## Consequences

- Two NPU families (eIQ Neutron, Ethos-U) exercise the inference port.
- Switching sensors only changes the sensor adapter and the board configuration, which demonstrates the ports and adapters design.
- A Zephyr shield for the Accel 14 Click is a planned upstream contribution.
- Everything is reproducible with off-the-shelf boards, without irreversible provisioning.
