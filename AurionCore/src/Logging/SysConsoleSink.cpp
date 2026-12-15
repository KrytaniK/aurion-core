module;

#include <iostream>

module Aurion.Log;

namespace Aurion
{
  SysConsoleSink::SysConsoleSink(Flags<LogLevel> levels)
    : m_levels(levels)
  {

  }

  void SysConsoleSink::Log(const LogMessage& message)
  {
    std::cout << std::format(
      "[{:%H:%M:%S}] [{}] {}: {}\n",
      message.timestamp,
      ToString(message.level),
      message.logger,
      message.payload
    );
  }

  bool SysConsoleSink::ShouldLog(const LogLevel& level)
  {
    // Only allow messages for enabled log levels
    return m_levels.Contains(level);
  }

  void SysConsoleSink::Enable(const LogLevel& level)
  {
    m_levels |= level;
  }

  void SysConsoleSink::Disable(const LogLevel& level)
  {
    m_levels &= ~Flags<LogLevel>(level);
  }


}
