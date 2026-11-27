# Design note — Robotics interface (ROS 2)

| | |
|---|---|
| **Status** | Draft — refined when the robotics integration is implemented |
| **Requirements** | SYS-FUNC-020 to SYS-FUNC-023, SYS-PERF-005, SYS-SEC-015, SYS-SEC-019 |
| **Decisions** | ADR-0005 (robotics integration) |
| **Architecture** | [Data view](../architecture.md#8-data-view) |

## Topics

| Topic | Type | Content | Rate |
|---|---|---|---|
| `/edgeforesight/detection` | `edge_foresight_msgs/Detection` | Timestamp, decision, score, detector, model version | One per window |
| `/edgeforesight/health` | `edge_foresight_msgs/Health` | State, uptime, counters, model version | [TBD-08] |

Message definitions live in the ROS 2 package `edge_foresight_msgs`. Quality of service settings are defined with the implementation.

## Transport

- The device runs a micro-ROS client (XRCE-DDS) over UDP; an agent on the host or the gateway bridges to the ROS 2 DDS network.
- Development agent: `docker run --rm -it --net=host microros/micro-ros-agent:jazzy udp4 --port 8888 -v6`.
- When the agent is unreachable, the device keeps detecting, counts the dropped or queued messages and reconnects automatically.
