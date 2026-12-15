module;

#include <Aurion/Export.h>

#include <format>
#include <string>
#include <thread>
#include <chrono>
#include <memory>

export module Aurion.Log:Interface;

import Aurion.Utility;
import Aurion.Memory;
import Aurion.Types;

export namespace Aurion
{
  enum class AURION_API LogLevel : u8
  {
    Trace     = 1 << 0,
    Info      = 1 << 1,
    Warning   = 1 << 2,
    Error     = 1 << 3,
    Critical  = 1 << 4,
    ALL       = Trace | Info | Warning | Error | Critical
  };

  constexpr const char* ToString(LogLevel level) noexcept
  {
    switch (level)
    {
      case LogLevel::Trace:    return "Trace";
      case LogLevel::Info:     return "Info";
      case LogLevel::Warning:  return "Warning";
      case LogLevel::Error:    return "Error";
      case LogLevel::Critical: return "Critical";
      case LogLevel::ALL:      return "All";
    }
    return "Unknown";
  }


  // Enables bit-wise flag conversion and comparison for LogLevel
  template<> struct EnableBitwiseFlags<LogLevel> : std::true_type {};
  template struct Flags<LogLevel>;

  struct AURION_API LogMessage
  {
    std::thread::id thread_id = std::this_thread::get_id();
    std::chrono::system_clock::time_point timestamp = std::chrono::system_clock::now();
    std::string_view logger = {};
    std::string_view payload = {};
    LogLevel level = LogLevel::Trace;
  };

  struct AURION_API ISink
  {
    virtual ~ISink() = default;

    virtual bool ShouldLog(const LogLevel& level) = 0;
    virtual void Log(const LogMessage& message) = 0;

    virtual void Enable(const LogLevel& level) = 0;
    virtual void Disable(const LogLevel& level) = 0;
  };

  class AURION_API Logger
  {
  public:
    Logger(std::string_view name = "Basic Logger", Flags<LogLevel> levels = LogLevel::ALL);
    ~Logger() = default;;

    void Enable(const LogLevel& level);
    void Disable(const LogLevel& level);

    void Register(const std::shared_ptr<ISink>& sink);
    void UnRegister(const std::shared_ptr<ISink>& sink);

    template<LogLevel Level, typename... Args>
    void Log(std::format_string<Args...> format, Args&&... args)
    {
      // Don't log messages for disabled log levels
      if (!m_levels.Contains(Level))
        return;

      // Construct the message payload
      const std::string payload = std::format(format, std::forward<Args>(args)...);

      // Attach some metadata
      LogMessage message = {
        .thread_id = std::this_thread::get_id(),
        .timestamp = std::chrono::system_clock::now(),
        .logger = m_name,
        .payload = payload,
        .level = Level
      };

      // Then let each sink decide what to do with it
      for (auto& sink : m_sinks)
        if (sink->ShouldLog(Level))
          sink->Log(message);
    };

  private:
    Vector<std::shared_ptr<ISink>> m_sinks;
    std::string m_name;
    Flags<LogLevel> m_levels;
  };
}
