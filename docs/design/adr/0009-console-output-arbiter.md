# ADR-0009: One arbiter for the console output

| | |
|---|---|
| **Status** | Accepted |
| **Date** | 2026-12-18 |
| **Refines** | [ADR-0001](0001-rtos.md) (logging and shell of the RTOS) |
| **Supersedes** | The rule "records go to the console straight from `printk`" (testing note, `app/prj.conf`) |

## Context

The console UART of the board has three writers, each with its own path:

| Writer | Writes | Path until #19 |
|---|---|---|
| Communication thread (priority 8) | Detection and health records | `printk`, straight to the UART, character by character |
| Log thread of Zephyr (priority 14) | Log lines | Deferred log, UART backend |
| Shell of Zephyr (priority 10, development only) | Replies, prompt | Its own serial backend |

No lock spans a line across the three: a higher-priority writer cuts the line of a lower one. On the board (#19), a `detection` record landed in the middle of the reply to `kernel thread list`. The records stayed whole (highest-priority writer); the shell replies and the logs did not. On native_sim the cut never shows: a thread is never switched in the middle of a write of the host.

Constraints:

- The writers of records are never blocked: no wait that could reach the real-time threads.
- A loss is allowed, but must show.
- No diagnostic interface in production (SYS-SEC-014): the shell exists only in development.
- As little code to maintain as possible.

## Options considered

| Option | Arbiter | Code | Drawbacks |
|---|---|---|---|
| A. Mutex around each console line | None (lock) | Transport and a log backend of our own | Couples the timing of the writers; priority inversion; the shell writes outside the lock anyway |
| B. Second channel for the shell (UART, USB CDC ACM) | None needed in production | Devicetree, Kconfig | Takes a resource of the board, which a customer product would want; records and logs still two writers |
| C. Our transport as the arbiter, logs through a log backend of our own | Communication thread | Log backend adapter, transport (lossy class for logs, panic path) | Most code; the shell still writes on its own in development |
| D. Shell log backend only | Shell (logs) | None | Does not fix the bug: the records bypass both the log and the shell |
| **E. `printk` through the deferred log; the shell prints the log in development** | **Queue of the deferred log, in both builds** | **None** | Records lossy like logs; their output waits for the log thread |

## Decision

**Option E**, configuration only:

- `CONFIG_LOG_PRINTK=y`: `printk`, so every record, goes into the queue of the deferred log. That queue is the single arbiter of the console in development and in production. Zephyr logs `printk` messages unconditionally and raw: the production log level (warnings) does not filter the records, and their format does not change.
- Development: `CONFIG_SHELL_LOG_BACKEND=y`. The shell is the output of the log: it prints each record and log line between its own replies, and redraws its prompt after it. Production: no shell, the UART backend of Zephyr is the output.
- One output at a time: Zephyr turns its UART backend off with the serial shell; `app/Kconfig` turns the stdout backend of native_sim off when the shell prints the log (`configdefault`).
- Writers never blocked: no `CONFIG_LOG_BLOCK_IN_THREAD`. `printk` copies the line into the queue and returns.
- Latency: `CONFIG_LOG_PROCESS_TRIGGER_THRESHOLD=1`, the log thread runs at each message instead of every 10 messages or 1 s. It stays the lowest priority: only the output of a record waits, and the record carries its own time (`end_us`, `uptime_us`).
- Losses: the log buffer (4 KB) and the shell queue (4 KB, 512 bytes by default) hold the worst burst of records (16 detections and 4 health records waiting in the transport, about 3.5 KB). A drop by the log shows in the health record (`log_messages_dropped`); a drop by the shell queue, which counts apart, shows as a `--- N messages dropped ---` line. Both are checked by the integration tests.

## Limits

- **Records can be lost**, like log lines, if the queues overflow: sized for the worst burst of the transport, not guaranteed beyond.
- **The output of a record waits** for the log thread, the lowest priority: under a long load of the higher threads, records come out late (never out of order).
- **A drop by the shell queue is not in `log_messages_dropped`**: it shows only on the console.
- **A crash**: in panic mode, Zephyr prints the queued messages synchronously; not tested yet.
- **The cut lines are checked on the board only** (`scripts/board_probe.py`); native_sim cannot show them.
- **RAM**: about 3 KB more in production (log buffer), about 7 KB in development (log buffer and shell queue).

## Consequences

- No product code changed; `app/prj.conf`, `app/Kconfig` and the board configuration change.
- The integration tests check that no line is cut and nothing is dropped, under shell commands (`test_shell_replies_and_records_stay_whole_lines`) and over ten minutes (endurance).
- `scripts/board_probe.py` counts the cut lines of a board run.
- The rule "records never go through the deferred log" of the first implementation is replaced by: "the writers of records never wait; only the output is deferred".

## When to revisit

- A requirement bounds the latency of a record on the console: measure it on the board (tracing), or give the records their own channel.
- A record must never be lost: a transport of its own (option C, or a second channel, option B).
- The robotics transport carries the records: the console keeps the logs and the development records only.
