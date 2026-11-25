# ADR-0005: Robotics integration

| | |
|---|---|
| **Status** | Accepted |
| **Date** | 2026-11-25 |

## Context

The device delivers its results to an upper application layer dedicated to robotics (SYS-FUNC-020 to SYS-FUNC-023). The microcontroller cannot run a full DDS stack.

## Options considered

| Option | Strengths | Weaknesses |
|---|---|---|
| ROS 2 through micro-ROS (XRCE-DDS client, agent on the host or gateway) | Standard ROS 2 topics, official embedded client, Zephyr module available | Needs an agent; Zephyr module tested on older Zephyr versions |
| ROS 2 through Zenoh-pico (rmw_zenoh) | No agent with a Zenoh router, growing support | Younger embedded ecosystem |
| MQTT or a custom protocol | Simple | Not native to robotics stacks; integration left to the consumer |

## Decision

Results reach ROS 2 through micro-ROS, with the XRCE-DDS client over UDP and an agent on the host or the gateway. Zenoh-pico is reassessed if the agent becomes a constraint.

## Consequences

- Detections and health appear as standard ROS 2 topics; message types live in a dedicated package.
- Supporting recent Zephyr versions in the micro-ROS module is a planned upstream contribution.
- XRCE-DDS does not secure the link by itself: the secure communications decision is still to come.
