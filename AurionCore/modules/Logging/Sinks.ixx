module;

#include <Aurion/Export.h>

export module Aurion.Log:Sinks;

import :Interface;

export namespace Aurion
{
  class AURION_API SysConsoleSink : public ISink
  {
  public:
    SysConsoleSink(Flags<LogLevel> levels = LogLevel::ALL);
    ~SysConsoleSink() override = default;

    void Log(const LogMessage& message) override;
    void Enable(const LogLevel& level) override;
    void Disable(const LogLevel& level) override;
    bool ShouldLog(const LogLevel& level) override;

  private:
    Flags<LogLevel> m_levels;
  };
}
