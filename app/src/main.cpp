/*
 * Copyright (c) 2026 Guillaume Galasso
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file main.cpp
 * @brief Composition root of the device firmware: builds the adapters and the
 * application, then runs the processing loop.
 *
 * @relation(SW-APP-001, scope=file)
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
#include "ports/sensor.hpp"
#include "recordings/normal.hpp"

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

/// Acquisition timer
constexpr std::int32_t kAcquisitionPeriodMs = 10;

/// Pause of the communication loop
constexpr std::int32_t kCommunicationPeriodMs = 50;

constexpr core::ApplicationConfig kAppConfig = {
    .acquisition = {.sensor = SensorConfig{.frequency_hz = kSampleRateHz, .range_g = kRangeG},
                    .window = {.length = kWindowLength, .hop = kWindowHop},
                    .silence_periods = kSilencePeriods},
    .threshold_mg = kThresholdMg};

// Thread definition constants

// Acquisition thread
constexpr std::size_t kAcquisitionThreadStackSize = 1536;
constexpr int kAcquisitionThreadPriority = 2;

// Processing thread
constexpr std::size_t kProcessingThreadStackSize = 2048;
constexpr int kProcessingThreadPriority = 5;

// Communication thread
constexpr std::size_t kCommunicationThreadStackSize = 1536;
constexpr int kCommunicationThreadPriority = 8;

} // namespace

K_THREAD_STACK_DEFINE(acquisition_stack, kAcquisitionThreadStackSize);
static struct k_thread acquisition_thread;

K_THREAD_STACK_DEFINE(processing_stack, kProcessingThreadStackSize);
static struct k_thread processing_thread;

K_THREAD_STACK_DEFINE(communication_stack, kCommunicationThreadStackSize);
static struct k_thread communication_thread;

K_TIMER_DEFINE(acquisition_timer, nullptr, nullptr);

K_SEM_DEFINE(sample_ready, 0, 1);

namespace
{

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
    static adapter::replay::ReplaySensor replay_sensor{
        system_clock,
        recordings::kNormal,
        {adapter::replay::AtEnd::Restart, adapter::replay::Fault::None, 0}};
    static core::Application app{replay_sensor, system_clock, system_log, system_transport};

    const Status status = app.start(kAppConfig);

    // TODO: ton code (ticket 12, step 4): three threads replace this loop.
    if (status == Status::Ok)
    {
        // Threads creation
        k_thread_create(&acquisition_thread, acquisition_stack,
                        K_THREAD_STACK_SIZEOF(acquisition_stack), acquisition_entry, &app, nullptr,
                        nullptr, kAcquisitionThreadPriority, 0, K_NO_WAIT);
        k_thread_name_set(&acquisition_thread, "acquisition");

        k_thread_create(&processing_thread, processing_stack,
                        K_THREAD_STACK_SIZEOF(processing_stack), processing_entry, &app, nullptr,
                        nullptr, kProcessingThreadPriority, 0, K_NO_WAIT);
        k_thread_name_set(&processing_thread, "processing");

        k_thread_create(&communication_thread, communication_stack,
                        K_THREAD_STACK_SIZEOF(communication_stack), communication_entry,
                        &system_transport, nullptr, nullptr, kCommunicationThreadPriority, 0,
                        K_NO_WAIT);
        k_thread_name_set(&communication_thread, "communication");
    }
    else
    {
        LOG_ERR("start failed: %d", static_cast<int>(status));
    }

    return 0;
}
