#include <gtest/gtest.h>
#include <memory>
#include <string>
#include <thread>
#include <vector>

import Aurion.Types;
import Aurion.Utility;
import Aurion.Log;

using namespace Aurion;

namespace
{
  // Test sink that records every message it receives. LogMessage holds string_views
  //  into the logger's temporaries, so copy them out here.
  struct CapturedMessage
  {
    std::string logger;
    std::string payload;
    LogLevel level;
    std::thread::id thread_id;
  };

  class CaptureSink : public ISink
  {
  public:
    explicit CaptureSink(Flags<LogLevel> levels = LogLevel::ALL) : m_levels(levels) {}

    bool ShouldLog(const LogLevel& level) override { return m_levels.Contains(level); }
    void Enable(const LogLevel& level) override { m_levels |= level; }
    void Disable(const LogLevel& level) override { m_levels &= ~Flags<LogLevel>(level); }

    void Log(const LogMessage& message) override
    {
      messages.push_back({
        std::string(message.logger),
        std::string(message.payload),
        message.level,
        message.thread_id
      });
    }

    std::vector<CapturedMessage> messages;

  private:
    Flags<LogLevel> m_levels;
  };

  // Logs one message at every level, in ascending order
  void LogEveryLevel(Logger& logger)
  {
    logger.Log<LogLevel::Trace>("trace");
    logger.Log<LogLevel::Info>("info");
    logger.Log<LogLevel::Warning>("warning");
    logger.Log<LogLevel::Error>("error");
    logger.Log<LogLevel::Critical>("critical");
  }
}

// ---------------------------------------------------------------------------
// ----- Logger --------------------------------------------------------------
// ---------------------------------------------------------------------------

TEST(LoggerTest, DeliversMessageToRegisteredSink)
{
  Logger logger("TestLogger");
  auto sink = std::make_shared<CaptureSink>();
  logger.Register(sink);

  logger.Log<LogLevel::Info>("hello");

  ASSERT_EQ(sink->messages.size(), 1u);
  EXPECT_EQ(sink->messages[0].payload, "hello");
  EXPECT_EQ(sink->messages[0].level, LogLevel::Info);
}

TEST(LoggerTest, FormatsArguments)
{
  Logger logger("TestLogger");
  auto sink = std::make_shared<CaptureSink>();
  logger.Register(sink);

  logger.Log<LogLevel::Warning>("{} + {} = {}, {}", 1, 2, 3, std::string("ok"));

  ASSERT_EQ(sink->messages.size(), 1u);
  EXPECT_EQ(sink->messages[0].payload, "1 + 2 = 3, ok");
}

TEST(LoggerTest, AttachesMetadata)
{
  Logger logger("Metadata");
  auto sink = std::make_shared<CaptureSink>();
  logger.Register(sink);

  logger.Log<LogLevel::Error>("x");

  ASSERT_EQ(sink->messages.size(), 1u);
  EXPECT_EQ(sink->messages[0].logger, "Metadata");
  EXPECT_EQ(sink->messages[0].thread_id, std::this_thread::get_id());
}

TEST(LoggerTest, DefaultEnablesAllLevels)
{
  Logger logger("TestLogger");
  auto sink = std::make_shared<CaptureSink>();
  logger.Register(sink);

  LogEveryLevel(logger);

  EXPECT_EQ(sink->messages.size(), 5u);
}

TEST(LoggerTest, OnlyLogsEnabledLevels)
{
  // Non-contiguous set: levels are flags now, not a minimum threshold
  Logger logger("TestLogger", LogLevel::Trace | LogLevel::Error);
  auto sink = std::make_shared<CaptureSink>();
  logger.Register(sink);

  LogEveryLevel(logger);

  ASSERT_EQ(sink->messages.size(), 2u);
  EXPECT_EQ(sink->messages[0].level, LogLevel::Trace);
  EXPECT_EQ(sink->messages[1].level, LogLevel::Error);
}

TEST(LoggerTest, NoLevelsLogsNothing)
{
  Logger logger("TestLogger", Flags<LogLevel>());
  auto sink = std::make_shared<CaptureSink>();
  logger.Register(sink);

  LogEveryLevel(logger);

  EXPECT_TRUE(sink->messages.empty());
}

TEST(LoggerTest, EnableAddsLevel)
{
  Logger logger("TestLogger", LogLevel::Error);
  auto sink = std::make_shared<CaptureSink>();
  logger.Register(sink);

  logger.Enable(LogLevel::Info);
  LogEveryLevel(logger);

  // Enabling Info must not disable the existing Error level
  ASSERT_EQ(sink->messages.size(), 2u);
  EXPECT_EQ(sink->messages[0].level, LogLevel::Info);
  EXPECT_EQ(sink->messages[1].level, LogLevel::Error);
}

TEST(LoggerTest, DisableRemovesOnlyThatLevel)
{
  Logger logger("TestLogger");
  auto sink = std::make_shared<CaptureSink>();
  logger.Register(sink);

  logger.Disable(LogLevel::Warning);
  LogEveryLevel(logger);

  ASSERT_EQ(sink->messages.size(), 4u);
  for (const auto& message : sink->messages)
    EXPECT_NE(message.level, LogLevel::Warning);
}

TEST(LoggerTest, DisableThenEnableRestoresLevel)
{
  Logger logger("TestLogger");
  auto sink = std::make_shared<CaptureSink>();
  logger.Register(sink);

  logger.Disable(LogLevel::Info);
  logger.Log<LogLevel::Info>("dropped");
  logger.Enable(LogLevel::Info);
  logger.Log<LogLevel::Info>("kept");

  ASSERT_EQ(sink->messages.size(), 1u);
  EXPECT_EQ(sink->messages[0].payload, "kept");
}

TEST(LoggerTest, SinkLevelsFilterIndependently)
{
  Logger logger("TestLogger");
  auto verbose = std::make_shared<CaptureSink>(LogLevel::ALL);
  auto errors_only = std::make_shared<CaptureSink>(LogLevel::Error | LogLevel::Critical);
  logger.Register(verbose);
  logger.Register(errors_only);

  LogEveryLevel(logger);

  EXPECT_EQ(verbose->messages.size(), 5u);
  ASSERT_EQ(errors_only->messages.size(), 2u);
  EXPECT_EQ(errors_only->messages[0].level, LogLevel::Error);
  EXPECT_EQ(errors_only->messages[1].level, LogLevel::Critical);
}

TEST(LoggerTest, LoggerFilterAppliesBeforeSinks)
{
  // The sink accepts everything, but the logger has Info disabled
  Logger logger("TestLogger");
  auto sink = std::make_shared<CaptureSink>(LogLevel::ALL);
  logger.Register(sink);

  logger.Disable(LogLevel::Info);
  logger.Log<LogLevel::Info>("dropped");

  EXPECT_TRUE(sink->messages.empty());
}

TEST(LoggerTest, BroadcastsToAllSinks)
{
  Logger logger("TestLogger");
  auto a = std::make_shared<CaptureSink>();
  auto b = std::make_shared<CaptureSink>();
  logger.Register(a);
  logger.Register(b);

  logger.Log<LogLevel::Info>("both");

  EXPECT_EQ(a->messages.size(), 1u);
  EXPECT_EQ(b->messages.size(), 1u);
}

TEST(LoggerTest, UnRegisterStopsDelivery)
{
  Logger logger("TestLogger");
  auto a = std::make_shared<CaptureSink>();
  auto b = std::make_shared<CaptureSink>();
  logger.Register(a);
  logger.Register(b);

  logger.UnRegister(a);
  logger.Log<LogLevel::Info>("only b");

  EXPECT_TRUE(a->messages.empty());
  EXPECT_EQ(b->messages.size(), 1u);
}

TEST(LoggerTest, UnRegisterUnknownSinkIsHarmless)
{
  Logger logger("TestLogger");
  auto registered = std::make_shared<CaptureSink>();
  auto stranger = std::make_shared<CaptureSink>();
  logger.Register(registered);

  logger.UnRegister(stranger);
  logger.Log<LogLevel::Info>("still here");

  EXPECT_EQ(registered->messages.size(), 1u);
}

TEST(LoggerTest, LogsWithNoSinks)
{
  Logger logger("TestLogger");
  EXPECT_NO_THROW(logger.Log<LogLevel::Info>("nobody listening"));
}

// ---------------------------------------------------------------------------
// ----- SysConsoleSink ------------------------------------------------------
// ---------------------------------------------------------------------------

TEST(SysConsoleSinkTest, DefaultAcceptsAllLevels)
{
  SysConsoleSink sink;

  EXPECT_TRUE(sink.ShouldLog(LogLevel::Trace));
  EXPECT_TRUE(sink.ShouldLog(LogLevel::Info));
  EXPECT_TRUE(sink.ShouldLog(LogLevel::Warning));
  EXPECT_TRUE(sink.ShouldLog(LogLevel::Error));
  EXPECT_TRUE(sink.ShouldLog(LogLevel::Critical));
}

TEST(SysConsoleSinkTest, ShouldLogMatchesEnabledFlags)
{
  SysConsoleSink sink(LogLevel::Info | LogLevel::Critical);

  EXPECT_FALSE(sink.ShouldLog(LogLevel::Trace));
  EXPECT_TRUE(sink.ShouldLog(LogLevel::Info));
  EXPECT_FALSE(sink.ShouldLog(LogLevel::Warning));
  EXPECT_FALSE(sink.ShouldLog(LogLevel::Error));
  EXPECT_TRUE(sink.ShouldLog(LogLevel::Critical));
}

TEST(SysConsoleSinkTest, EnableAndDisable)
{
  SysConsoleSink sink(LogLevel::Error);

  sink.Enable(LogLevel::Warning);
  EXPECT_TRUE(sink.ShouldLog(LogLevel::Warning));
  EXPECT_TRUE(sink.ShouldLog(LogLevel::Error));

  sink.Disable(LogLevel::Error);
  EXPECT_TRUE(sink.ShouldLog(LogLevel::Warning));
  EXPECT_FALSE(sink.ShouldLog(LogLevel::Error));
}

// Only Trace and Info are logged here: with bit-valued levels, indexing the 5-entry
//  name table by the raw value reads out of bounds for Error/Critical.
TEST(SysConsoleSinkTest, WritesFormattedLineToStdout)
{
  Logger logger("ConsoleTest");
  logger.Register(std::make_shared<SysConsoleSink>());

  testing::internal::CaptureStdout();
  logger.Log<LogLevel::Trace>("value={}", 42);
  const std::string out = testing::internal::GetCapturedStdout();

  EXPECT_NE(out.find("ConsoleTest: value=42"), std::string::npos);
}

TEST(SysConsoleSinkTest, PrintsCorrectLevelName)
{
  Logger logger("ConsoleTest");
  logger.Register(std::make_shared<SysConsoleSink>());

  testing::internal::CaptureStdout();
  logger.Log<LogLevel::Trace>("a");
  logger.Log<LogLevel::Info>("b");
  logger.Log<LogLevel::Warning>("c");
  logger.Log<LogLevel::Error>("d");
  logger.Log<LogLevel::Critical>("e");
  const std::string out = testing::internal::GetCapturedStdout();

  EXPECT_NE(out.find("[Trace] ConsoleTest: a"), std::string::npos) << out;
  EXPECT_NE(out.find("[Info] ConsoleTest: b"), std::string::npos) << out;
  EXPECT_NE(out.find("[Warning] ConsoleTest: c"), std::string::npos) << out;
  EXPECT_NE(out.find("[Error] ConsoleTest: d"), std::string::npos) << out;
  EXPECT_NE(out.find("[Critical] ConsoleTest: e"), std::string::npos) << out;
}

// ---------------------------------------------------------------------------
// ----- Defaults ------------------------------------------------------------
// ---------------------------------------------------------------------------

TEST(DefaultLoggerTest, ReturnsSameInstance)
{
  EXPECT_EQ(&DefaultLogger(), &DefaultLogger());
}

TEST(DefaultLoggerTest, FreeLogForwardsToDefaultLogger)
{
  auto sink = std::make_shared<CaptureSink>();
  DefaultLogger().Register(sink);

  Log<LogLevel::Trace>("via free function {}", 7);

  DefaultLogger().UnRegister(sink);

  ASSERT_EQ(sink->messages.size(), 1u);
  EXPECT_EQ(sink->messages[0].logger, "Aurion");
  EXPECT_EQ(sink->messages[0].payload, "via free function 7");
}
