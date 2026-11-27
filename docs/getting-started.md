# Getting started

> Draft — completed as the build and test scripts are written.

## Bench setup

```mermaid
flowchart TB
    acc["Accelerometer click board<br/>(mikroBUS, SPI/I2C)"] --> mcu["FRDM-MCXN947"]
    mcu -- "Ethernet, UDP 8888" --> host["Host computer<br/>Docker: micro-ROS agent, ROS 2 tools"]
    mcu -- "USB: MCU-Link<br/>flash, console" --> host
    host --- gw["FRDM-IMX93<br/>gateway (later)"]
```

## Hardware

- NXP FRDM-MCXN947
- MikroE Accel 4 Click or Accel 14 Click (one at a time on the mikroBUS socket)
- Short Ethernet cable, USB-C data cable

## Software on the host

- Git, Docker, GitHub CLI (`gh`)
- The flashing tool for the board (LinkServer or pyOCD)

## Steps

TODO: open in the development container, set up the workspace, build and run in simulation, flash the board.
