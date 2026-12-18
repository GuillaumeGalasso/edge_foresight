/*
 * Copyright (c) 2026 Guillaume Galasso
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file main.cpp
 * @brief Composition root of the device firmware: builds the adapters, the
 * application and the health component, creates the four threads (acquisition,
 * processing, communication, health) in all cases, attaches the diagnostic
 * commands (development configuration), then starts the application. After a
 * failed start-up, the acquisition and the processing do nothing until a
 * recovery, which the acquisition thread runs (concurrency note).
 *
 * @relation(SW-APP-001, scope=file)
 * @relation(SW-APP-007, scope=file)
 * @relation(SW-HLTH-004, scope=file)
 */

#include <zephyr/app_version.h>
#include <zephyr/kernel.h>
#include <zephyr/logging/log.h>
#include <zephyr/sys/printk.h>
#include <zephyr/toolchain.h>

#include "adapters/replay/recording.hpp"
#include "adapters/replay/replay_sensor.hpp"
#include "adapters/zephyr/console_transport.hpp"
#include "adapters/zephyr/zephyr_clock.hpp"
#include "adapters/zephyr/zephyr_log.hpp"
#include "core/application.hpp"
#include "core/health_monitor.hpp"
#include "ports/sensor.hpp"
#include "recordings/anomaly.hpp"
#include "recordings/gap.hpp"
#include "recordings/normal.hpp"

#if defined(CONFIG_SHELL)
#include "adapters/zephyr/diag_shell.hpp"
#endif /* CONFIG_SHELL */

using namespace ef;

LOG_MODULE_REGISTER(main);

namespace
{

// Application constants for sensor acquisition and processing
constexpr std::uint16_t kSampleRateHz = 1000;
constexpr std::uint8_t kRangeG = 2;
constexpr float kThresholdMg = 20.0F;
constexpr std::uint16_t kWindowLength = 1024;
constexpr std::uint16_t kWindowHop = 512;
constexpr std::uint8_t kSilencePeriods = 100;

/// Period of the acquisition: 10 samples at 1 kHz, far below the 256 one collect() reads at most
constexpr std::int32_t kAcquisitionPeriodMs = 10;

/// Pause of the communication thread: at most one detection record waits between two flushes
constexpr std::int32_t kCommunicationPeriodMs = 50;

/// Pause of the health thread between two records (Kconfig EF_HEALTH_PERIOD_S). k_msleep()
/// waits at least this long: the period drifts by up to one tick per record, harmless here
constexpr std::int32_t kHealthMonitoringPeriodMs = (CONFIG_EF_HEALTH_PERIOD_S * MSEC_PER_SEC);

constexpr core::ApplicationConfig kAppConfig = {
    .acquisition = {.sensor = SensorConfig{.frequency_hz = kSampleRateHz, .range_g = kRangeG},
                    .window = {.length = kWindowLength, .hop = kWindowHop},
                    .silence_periods = kSilencePeriods},
    .threshold_mg = kThresholdMg};

// Replay sensor, from the build configuration (app/Kconfig, "Replay sensor"): which recording,
// what at its end, which fault. The integration tests build the firmware with other values.
constexpr adapter::replay::Recording kRecording =
    IS_ENABLED(CONFIG_EF_REPLAY_RECORDING_ANOMALY) ? recordings::kAnomaly
    : IS_ENABLED(CONFIG_EF_REPLAY_RECORDING_GAP)   ? recordings::kGap
                                                   : recordings::kNormal;

constexpr adapter::replay::ReplayConfig kReplayConfig{
    .at_end = IS_ENABLED(CONFIG_EF_REPLAY_STOP_AT_END) ? adapter::replay::AtEnd::Stop
                                                       : adapter::replay::AtEnd::Restart,
    .fault = IS_ENABLED(CONFIG_EF_REPLAY_FAULT_ABSENT) ? adapter::replay::Fault::Absent
             : IS_ENABLED(CONFIG_EF_REPLAY_FAULT_STOPS_RESPONDING)
                 ? adapter::replay::Fault::StopsResponding
                 : adapter::replay::Fault::None,
    .respond_samples = CONFIG_EF_REPLAY_RESPOND_SAMPLES};

// Threads: priority (smaller is higher, main is 0) and stack, measured on the board, peak at
// most 70 % (memory layout note)

// Acquisition thread
constexpr std::size_t kAcquisitionThreadStackSize = 1792;
constexpr int kAcquisitionThreadPriority = 2;

// Processing thread
constexpr std::size_t kProcessingThreadStackSize = 1280;
constexpr int kProcessingThreadPriority = 5;

// Communication thread
constexpr std::size_t kCommunicationThreadStackSize = 1280;
constexpr int kCommunicationThreadPriority = 8;

// Health Monitoring thread
constexpr std::size_t kHealthMonitoringThreadStackSize = 512;
constexpr int kHealthMonitoringThreadPriority = 9;

} // namespace

// Kernel objects: Zephyr macros, at file scope
K_THREAD_STACK_DEFINE(acquisition_stack, kAcquisitionThreadStackSize);
static struct k_thread acquisition_thread;

K_THREAD_STACK_DEFINE(processing_stack, kProcessingThreadStackSize);
static struct k_thread processing_thread;

K_THREAD_STACK_DEFINE(communication_stack, kCommunicationThreadStackSize);
static struct k_thread communication_thread;

K_THREAD_STACK_DEFINE(health_monitoring_stack, kHealthMonitoringThreadStackSize);
static struct k_thread health_monitoring_thread;

// Pace of the acquisition thread; waited for by the thread itself, no expiry callback
K_TIMER_DEFINE(acquisition_timer, nullptr, nullptr);

// Given by the acquisition after each acquire(), taken by the processing; binary: a late
// processing finds every sample in the ring buffer anyway
K_SEM_DEFINE(sample_ready, 0, 1);

namespace
{

/// Acquisition thread: on each tick of its timer, acquire(), then wakes the processing.
/// @param p1 Application.
void acquisition_entry(void* p1, void* p2, void* p3)
{
    auto& app = *static_cast<core::Application*>(p1);
    (void)p2;
    (void)p3;

    k_timer_start(&acquisition_timer, K_MSEC(kAcquisitionPeriodMs), K_MSEC(kAcquisitionPeriodMs));

    while (true)
    {
        (void)k_timer_status_sync(&acquisition_timer);
        app.acquire();
        k_sem_give(&sample_ready);
    }
}

/// Processing thread: process() each time the acquisition gives the semaphore.
/// @param p1 Application.
void processing_entry(void* p1, void* p2, void* p3)
{
    auto& app = *static_cast<core::Application*>(p1);
    (void)p2;
    (void)p3;

    while (true)
    {
        k_sem_take(&sample_ready, K_FOREVER);
        app.process();
    }
}

/// Communication thread: prints what waits in the console transport, then pauses.
/// @param p1 Console transport.
void communication_entry(void* p1, void* p2, void* p3)
{
    auto& transport = *static_cast<adapter::zephyr::ConsoleTransport*>(p1);
    (void)p2;
    (void)p3;

    while (true)
    {
        transport.flush();
        k_msleep(kCommunicationPeriodMs);
    }
}

/// Health thread: publishes the health record built from the status of the application, then
/// pauses. Runs in all cases, also when the start failed: the record then reports the failure.
/// @param p1 Application.
/// @param p2 Health component.
void health_monitoring_entry(void* p1, void* p2, void* p3)
{
    auto& app = *static_cast<core::Application*>(p1);
    auto& health = *static_cast<core::HealthMonitor*>(p2);
    (void)p3;

    while (true)
    {
        health.publish(app.status());
        k_msleep(kHealthMonitoringPeriodMs);
    }
}

} // namespace

int main(void)
{
    printk("Edge Foresight %s (%s) %s on %s.\n", APP_VERSION_STRING, STRINGIFY(APP_BUILD_VERSION),
           CONFIG_EF_BUILD_CONFIG_NAME, CONFIG_BOARD_TARGET);

    // Static storage, built here in dependency order: the application holds about 72 KB
    // (ring buffer and window buffer), far above the stack of the main thread.
    static adapter::zephyr::ZephyrClock system_clock;
    static adapter::zephyr::ZephyrLog system_log;
    static adapter::zephyr::ConsoleTransport system_transport;
    static adapter::replay::ReplaySensor replay_sensor{system_clock, kRecording, kReplayConfig};
    static core::Application app{replay_sensor, system_clock, system_log, system_transport};
    static core::HealthMonitor health_monitor(system_clock, system_log, system_transport);

    // Threads: ready at once, but none runs before main returns (priority 0, higher)
    k_thread_create(&acquisition_thread, acquisition_stack,
                    K_THREAD_STACK_SIZEOF(acquisition_stack), acquisition_entry, &app, nullptr,
                    nullptr, kAcquisitionThreadPriority, 0, K_NO_WAIT);
    k_thread_name_set(&acquisition_thread, "acquisition");

    k_thread_create(&processing_thread, processing_stack, K_THREAD_STACK_SIZEOF(processing_stack),
                    processing_entry, &app, nullptr, nullptr, kProcessingThreadPriority, 0,
                    K_NO_WAIT);
    k_thread_name_set(&processing_thread, "processing");

    k_thread_create(&communication_thread, communication_stack,
                    K_THREAD_STACK_SIZEOF(communication_stack), communication_entry,
                    &system_transport, nullptr, nullptr, kCommunicationThreadPriority, 0,
                    K_NO_WAIT);
    k_thread_name_set(&communication_thread, "communication");

    k_thread_create(&health_monitoring_thread, health_monitoring_stack,
                    K_THREAD_STACK_SIZEOF(health_monitoring_stack), health_monitoring_entry, &app,
                    &health_monitor, nullptr, kHealthMonitoringThreadPriority, 0, K_NO_WAIT);
    k_thread_name_set(&health_monitoring_thread, "health");

#if defined(CONFIG_SHELL)
    // Before start(): the shell thread already runs (it starts with the kernel), so the commands
    // see the application from its initialization, and a failed start-up can be recovered.
    adapter::zephyr::diag_shell_attach(app, health_monitor, APP_VERSION_STRING);
#endif /* CONFIG_SHELL */

    const Status status = app.start(kAppConfig);

    if (status != Status::Ok)
    {
        LOG_ERR("start failed: %d", static_cast<int>(status));
    }

    // The main thread ends here; the objects are static and outlive it
    return 0;
}
