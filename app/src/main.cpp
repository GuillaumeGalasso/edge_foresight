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

constexpr std::uint16_t kSampleRateHz = 1000;
constexpr std::uint8_t kRangeG = 2;
constexpr float kThresholdMg = 20.0F;
constexpr std::uint16_t kWindowLength = 1024;
constexpr std::uint16_t kWindowHop = 512;
constexpr std::uint8_t kSilencePeriods = 100;

/// Pause of the processing loop: far below the 256 samples one collect() reads at most.
constexpr std::int32_t kLoopPeriodMs = 10;

constexpr core::ApplicationConfig kAppConfig = {
    .acquisition = {.sensor = SensorConfig{.frequency_hz = kSampleRateHz, .range_g = kRangeG},
                    .window = {.length = kWindowLength, .hop = kWindowHop},
                    .silence_periods = kSilencePeriods},
    .threshold_mg = kThresholdMg};

LOG_MODULE_REGISTER(main);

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
        while (true)
        {
            app.step();
            system_transport.flush();
            k_msleep(kLoopPeriodMs);
        }
    }
    else
    {
        LOG_ERR("start failed: %d", static_cast<int>(status));
    }

    return 0;
}
