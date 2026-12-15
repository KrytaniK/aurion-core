module;

#include <Aurion/Export.h>

#include <memory>
#include <format>

export module Aurion.Log:Defaults;

import :Interface;
import :Sinks;

export namespace Aurion
{
  Logger& DefaultLogger()
  {
    static std::unique_ptr<Logger> s_default_logger = nullptr;
    static std::shared_ptr<ISink> s_default_sink = nullptr;

    if (!s_default_logger)
    {
      s_default_logger = std::make_unique<Logger>("Aurion");
      s_default_sink = std::make_shared<SysConsoleSink>();
      s_default_logger->Register(s_default_sink);
    }

    return *s_default_logger;
  }

  // Static default logger
  template <LogLevel Level, typename ... Args>
  void Log(std::format_string<Args...> format, Args&&... args)
  {
    DefaultLogger().Log<Level>(format, std::forward<Args>(args)...);
  }
}