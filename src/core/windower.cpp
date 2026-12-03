#include "windower.hpp"

#include "ports/status.hpp"

namespace ef::core
{

Status Windower::start(WindowConfig config, std::uint32_t frequency_hz,
                       std::chrono::microseconds start_us)
{
    return Status::Ok;
}

void Windower::stop()
{
    return;
}
Status Windower::next_window(std::span<Sample> window, WindowInfo& info, bool& ready)
{
    return Status::Ok;
}

} // namespace ef::core