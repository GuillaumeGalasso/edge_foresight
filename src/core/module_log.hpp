#ifndef CORE_MODULE_LOG_HPP
#define CORE_MODULE_LOG_HPP

#include <cstdint>
#include <string_view>

#include "ports/log.hpp"

namespace ef::core
{

enum class LogModule : std::uint8_t
{
    Acquisition
};

[[nodiscard]] constexpr std::string_view module_name(LogModule module)
{
    switch (module)
    {
        case LogModule::Acquisition:
            return "acquisition";
    }
    return "unknown";
}

class ModuleLog
{
  public:
    ModuleLog(const ModuleLog&) = delete;
    ModuleLog& operator=(const ModuleLog&) = delete;

    ModuleLog(Log& log, LogModule module);
    void error(std::string_view message);
    void warning(std::string_view message);
    void info(std::string_view message);
    void debug(std::string_view message);

  private:
    Log& log_;
    LogModule module_;
};

} // namespace ef::core

#endif /* CORE_MODULE_LOG_HPP */
