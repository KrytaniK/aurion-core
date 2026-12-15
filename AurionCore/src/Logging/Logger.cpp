module;

#include <string>
#include <memory>

module Aurion.Log;

namespace Aurion
{
  Logger::Logger(std::string_view name, Flags<LogLevel> levels)
    : m_name(name), m_levels(levels)
  {
  }

  void Logger::Enable(const LogLevel& level)
  {
    m_levels |= level;
  }

  void Logger::Disable(const LogLevel& level)
  {
    m_levels &= ~Flags<LogLevel>(level);
  }

  void Logger::Register(const std::shared_ptr<ISink>& sink)
  {
    m_sinks.PushBack(sink);
  }

  void Logger::UnRegister(const std::shared_ptr<ISink>& sink)
  {
    size_t i = 0;
    for (; i < m_sinks.Size(); i++)
      if (m_sinks[i] == sink)
        break;

    m_sinks.Erase(i);
  }
}
