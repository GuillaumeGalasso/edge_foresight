// TODO: logic of the ticket steps; these bodies only make the tests build.

#include "core/windower.hpp"

namespace ef::core
{

Windower::Windower(SampleRing& /*ring*/) {}

Status Windower::start(WindowConfig /*config*/, std::uint32_t /*frequency_hz*/,
                       std::chrono::microseconds /*start_us*/)
{
    return Status::Ok;
}

void Windower::stop() {}

Status Windower::next_window(std::span<Sample> /*window*/, WindowInfo& /*info*/, bool& ready)
{
    ready = false;
    return Status::Ok;
}

} // namespace ef::core
