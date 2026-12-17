#include <gtest/gtest.h>
#include <GLFW/glfw3.h>
#include <string>
#include <string_view>
#include <type_traits>

import Aurion.Types;
import Aurion.Utility;
import Aurion.Window;
import Aurion.GLFW;

using namespace Aurion;

// GLFW initialization is the application's responsibility, so every test that needs GLFW
//  initializes it first. The null platform keeps these tests headless: no display server is
//  required, and it emulates a single 1920x1080 monitor.

// ---------------------------------------------------------------------------
// ----- Lifecycle -----------------------------------------------------------
// ---------------------------------------------------------------------------

TEST(GLFWWindowTest, DefaultConstructedIsClosed)
{
  GLFW_Window window;

  EXPECT_FALSE(window.IsOpen());
  EXPECT_EQ(window.GetNativeHandle(), nullptr);
}

TEST(GLFWWindowTest, IsNotCopyable)
{
  // A copy would share the native handle, and both destructors would destroy it
  EXPECT_FALSE(std::is_copy_constructible_v<GLFW_Window>);
  EXPECT_FALSE(std::is_copy_assignable_v<GLFW_Window>);
}

TEST(GLFWWindowTest, ConstructWithDescriptionOpensWindow)
{
  glfwInitHint(GLFW_PLATFORM, GLFW_PLATFORM_NULL);
  ASSERT_EQ(glfwInit(), GLFW_TRUE);
  glfwWindowHint(GLFW_CLIENT_API, GLFW_NO_API);

  GLFW_Window window({ .title = "Test", .rect = { { 640, 480 }, 100, 50 }, .properties = WindowProperty::Windowed | WindowProperty::Resizable });
  ASSERT_TRUE(window.IsOpen());
  auto* handle = static_cast<GLFWwindow*>(window.GetNativeHandle());

  int x, y, width, height;
  glfwGetWindowPos(handle, &x, &y);
  glfwGetWindowSize(handle, &width, &height);

  EXPECT_EQ(x, 100);
  EXPECT_EQ(y, 50);
  EXPECT_EQ(width, 640);
  EXPECT_EQ(height, 480);
  EXPECT_STREQ(glfwGetWindowTitle(handle), "Test");
  EXPECT_EQ(glfwGetWindowUserPointer(handle), &window);
  EXPECT_EQ(glfwGetWindowMonitor(handle), nullptr);
  EXPECT_TRUE(glfwGetWindowAttrib(handle, GLFW_RESIZABLE));
  EXPECT_FALSE(glfwGetWindowAttrib(handle, GLFW_DECORATED));
}

TEST(GLFWWindowTest, OpenReportsDescription)
{
  glfwInitHint(GLFW_PLATFORM, GLFW_PLATFORM_NULL);
  ASSERT_EQ(glfwInit(), GLFW_TRUE);
  glfwWindowHint(GLFW_CLIENT_API, GLFW_NO_API);

  GLFW_Window window;
  window.Open({
    .title = "Test",
    .rect = { { 640, 480 }, 100, 50 },
    .properties = WindowProperty::Windowed | WindowProperty::Decorated
  });
  ASSERT_TRUE(window.IsOpen());

  const WindowRect rect = window.GetRect();
  EXPECT_EQ(rect.width, 640);
  EXPECT_EQ(rect.height, 480);
  EXPECT_EQ(rect.x, 100);
  EXPECT_EQ(rect.y, 50);
  EXPECT_TRUE(window.IsEnabled(WindowProperty::Windowed));
  EXPECT_TRUE(window.IsEnabled(WindowProperty::Decorated));
  EXPECT_FALSE(window.IsEnabled(WindowProperty::Resizable));
}

TEST(GLFWWindowTest, OpenWhileOpenIsIgnored)
{
  glfwInitHint(GLFW_PLATFORM, GLFW_PLATFORM_NULL);
  ASSERT_EQ(glfwInit(), GLFW_TRUE);
  glfwWindowHint(GLFW_CLIENT_API, GLFW_NO_API);

  GLFW_Window window({ .title = "Test", .rect = { { 640, 480 }, 100, 50 }, .properties = WindowProperty::Windowed });
  ASSERT_TRUE(window.IsOpen());
  void* handle = window.GetNativeHandle();

  window.Open({ .title = "Other", .rect = { { 800, 600 }, 0, 0 }, .properties = WindowProperty::Windowed });

  EXPECT_EQ(window.GetNativeHandle(), handle);
  EXPECT_EQ(window.GetRect().width, 640);
}

TEST(GLFWWindowTest, WindowsAreIndependent)
{
  glfwInitHint(GLFW_PLATFORM, GLFW_PLATFORM_NULL);
  ASSERT_EQ(glfwInit(), GLFW_TRUE);
  glfwWindowHint(GLFW_CLIENT_API, GLFW_NO_API);

  GLFW_Window first({ .title = "First", .rect = { { 640, 480 }, 0, 0 }, .properties = WindowProperty::Windowed });
  {
    GLFW_Window second({ .title = "Second", .rect = { { 800, 600 }, 0, 0 }, .properties = WindowProperty::Windowed });
    ASSERT_TRUE(first.IsOpen());
    ASSERT_TRUE(second.IsOpen());
    EXPECT_NE(first.GetNativeHandle(), second.GetNativeHandle());
  }

  EXPECT_TRUE(first.IsOpen());
  EXPECT_STREQ(glfwGetWindowTitle(static_cast<GLFWwindow*>(first.GetNativeHandle())), "First");
}

TEST(GLFWWindowTest, CloseResetsHandle)
{
  glfwInitHint(GLFW_PLATFORM, GLFW_PLATFORM_NULL);
  ASSERT_EQ(glfwInit(), GLFW_TRUE);
  glfwWindowHint(GLFW_CLIENT_API, GLFW_NO_API);

  GLFW_Window window({ .title = "Test", .rect = { { 640, 480 }, 100, 50 }, .properties = WindowProperty::Windowed });
  ASSERT_TRUE(window.IsOpen());

  window.Close();

  EXPECT_FALSE(window.IsOpen());
  EXPECT_EQ(window.GetNativeHandle(), nullptr);
}

TEST(GLFWWindowTest, CanReopenAfterClose)
{
  glfwInitHint(GLFW_PLATFORM, GLFW_PLATFORM_NULL);
  ASSERT_EQ(glfwInit(), GLFW_TRUE);
  glfwWindowHint(GLFW_CLIENT_API, GLFW_NO_API);

  GLFW_Window window({ .title = "Test", .rect = { { 640, 480 }, 100, 50 }, .properties = WindowProperty::Windowed });
  ASSERT_TRUE(window.IsOpen());

  window.Close();
  window.Open({ .title = "Reopened", .rect = { { 800, 600 }, 0, 0 }, .properties = WindowProperty::Windowed });

  ASSERT_TRUE(window.IsOpen());
  EXPECT_EQ(window.GetRect().width, 800);
  EXPECT_STREQ(glfwGetWindowTitle(static_cast<GLFWwindow*>(window.GetNativeHandle())), "Reopened");
}

TEST(GLFWWindowTest, PollEventsKeepsWindowOpen)
{
  glfwInitHint(GLFW_PLATFORM, GLFW_PLATFORM_NULL);
  ASSERT_EQ(glfwInit(), GLFW_TRUE);
  glfwWindowHint(GLFW_CLIENT_API, GLFW_NO_API);

  GLFW_Window window({ .title = "Test", .rect = { { 640, 480 }, 100, 50 }, .properties = WindowProperty::Windowed });
  ASSERT_TRUE(window.IsOpen());

  window.PollEvents(false);

  EXPECT_TRUE(window.IsOpen());
}

TEST(GLFWWindowTest, PollEventsClosesWhenRequested)
{
  glfwInitHint(GLFW_PLATFORM, GLFW_PLATFORM_NULL);
  ASSERT_EQ(glfwInit(), GLFW_TRUE);
  glfwWindowHint(GLFW_CLIENT_API, GLFW_NO_API);

  GLFW_Window window({ .title = "Test", .rect = { { 640, 480 }, 100, 50 }, .properties = WindowProperty::Windowed });
  ASSERT_TRUE(window.IsOpen());
  auto* handle = static_cast<GLFWwindow*>(window.GetNativeHandle());

  glfwSetWindowShouldClose(handle, GLFW_TRUE);
  window.PollEvents(false);

  EXPECT_FALSE(window.IsOpen());
  EXPECT_EQ(window.GetNativeHandle(), nullptr);
}

TEST(GLFWWindowTest, ClosedWindowIgnoresOperations)
{
  glfwInitHint(GLFW_PLATFORM, GLFW_PLATFORM_NULL);
  ASSERT_EQ(glfwInit(), GLFW_TRUE);
  glfwWindowHint(GLFW_CLIENT_API, GLFW_NO_API);

  GLFW_Window window;

  window.PollEvents(true);
  window.SetTitle("Test");
  window.SetPosition(10, 10);
  window.SetPositionRelative(10, 10);
  window.Resize(640, 480);
  window.SetRect({ { 640, 480 }, 10, 10 });
  window.Close();

  EXPECT_FALSE(window.IsOpen());
}

TEST(GLFWWindowTest, ClosedWindowIgnoresPropertyChanges)
{
  glfwInitHint(GLFW_PLATFORM, GLFW_PLATFORM_NULL);
  ASSERT_EQ(glfwInit(), GLFW_TRUE);
  glfwWindowHint(GLFW_CLIENT_API, GLFW_NO_API);

  GLFW_Window window;

  window.Enable(WindowProperty::Windowed);
  window.Toggle(WindowProperty::Decorated);
  window.Disable(WindowProperty::Resizable);

  EXPECT_FALSE(window.IsOpen());
}

TEST(GLFWWindowTest, ClosedWindowIgnoresDisplayModeChanges)
{
  glfwInitHint(GLFW_PLATFORM, GLFW_PLATFORM_NULL);
  ASSERT_EQ(glfwInit(), GLFW_TRUE);
  glfwWindowHint(GLFW_CLIENT_API, GLFW_NO_API);

  GLFW_Window window;

  window.SetResolution({ 1280, 720 });
  window.SetRefreshRate(60);

  EXPECT_FALSE(window.IsOpen());
}

// ---------------------------------------------------------------------------
// ----- Title ---------------------------------------------------------------
// ---------------------------------------------------------------------------

TEST(GLFWWindowTest, SetTitleUpdatesNativeTitle)
{
  glfwInitHint(GLFW_PLATFORM, GLFW_PLATFORM_NULL);
  ASSERT_EQ(glfwInit(), GLFW_TRUE);
  glfwWindowHint(GLFW_CLIENT_API, GLFW_NO_API);

  GLFW_Window window({ .title = "Test", .rect = { { 640, 480 }, 100, 50 }, .properties = WindowProperty::Windowed });
  ASSERT_TRUE(window.IsOpen());
  auto* handle = static_cast<GLFWwindow*>(window.GetNativeHandle());

  window.SetTitle("Renamed");

  EXPECT_STREQ(glfwGetWindowTitle(handle), "Renamed");
}

TEST(GLFWWindowTest, SetTitleRespectsViewLength)
{
  glfwInitHint(GLFW_PLATFORM, GLFW_PLATFORM_NULL);
  ASSERT_EQ(glfwInit(), GLFW_TRUE);
  glfwWindowHint(GLFW_CLIENT_API, GLFW_NO_API);

  GLFW_Window window({ .title = "Test", .rect = { { 640, 480 }, 100, 50 }, .properties = WindowProperty::Windowed });
  ASSERT_TRUE(window.IsOpen());
  auto* handle = static_cast<GLFWwindow*>(window.GetNativeHandle());

  // string_views aren't guaranteed to be null-terminated
  const std::string title = "Aurion Engine";
  window.SetTitle(std::string_view(title).substr(0, 6));

  EXPECT_STREQ(glfwGetWindowTitle(handle), "Aurion");
}

TEST(GLFWWindowTest, OpensWithoutTitle)
{
  glfwInitHint(GLFW_PLATFORM, GLFW_PLATFORM_NULL);
  ASSERT_EQ(glfwInit(), GLFW_TRUE);
  glfwWindowHint(GLFW_CLIENT_API, GLFW_NO_API);

  GLFW_Window window({ .rect = { { 640, 480 }, 0, 0 }, .properties = WindowProperty::Windowed });

  ASSERT_TRUE(window.IsOpen());
  EXPECT_STREQ(glfwGetWindowTitle(static_cast<GLFWwindow*>(window.GetNativeHandle())), "");
}

// ---------------------------------------------------------------------------
// ----- Position & Size -----------------------------------------------------
// ---------------------------------------------------------------------------

TEST(GLFWWindowTest, SetPositionMovesWindow)
{
  glfwInitHint(GLFW_PLATFORM, GLFW_PLATFORM_NULL);
  ASSERT_EQ(glfwInit(), GLFW_TRUE);
  glfwWindowHint(GLFW_CLIENT_API, GLFW_NO_API);

  GLFW_Window window({ .title = "Test", .rect = { { 640, 480 }, 100, 50 }, .properties = WindowProperty::Windowed });
  ASSERT_TRUE(window.IsOpen());
  auto* handle = static_cast<GLFWwindow*>(window.GetNativeHandle());

  window.SetPosition(200, 150);

  int x, y;
  glfwGetWindowPos(handle, &x, &y);
  EXPECT_EQ(x, 200);
  EXPECT_EQ(y, 150);
  EXPECT_EQ(window.GetRect().x, 200);
  EXPECT_EQ(window.GetRect().y, 150);
}

TEST(GLFWWindowTest, SetPositionRelativeAccumulates)
{
  glfwInitHint(GLFW_PLATFORM, GLFW_PLATFORM_NULL);
  ASSERT_EQ(glfwInit(), GLFW_TRUE);
  glfwWindowHint(GLFW_CLIENT_API, GLFW_NO_API);

  GLFW_Window window({ .title = "Test", .rect = { { 640, 480 }, 100, 50 }, .properties = WindowProperty::Windowed });
  ASSERT_TRUE(window.IsOpen());
  auto* handle = static_cast<GLFWwindow*>(window.GetNativeHandle());

  window.SetPositionRelative(10, -10);
  window.SetPositionRelative(10, -10);

  int x, y;
  glfwGetWindowPos(handle, &x, &y);
  EXPECT_EQ(x, 120);
  EXPECT_EQ(y, 30);
  EXPECT_EQ(window.GetRect().x, 120);
  EXPECT_EQ(window.GetRect().y, 30);
}

TEST(GLFWWindowTest, SetPositionRelativeSupportsNegativePositions)
{
  glfwInitHint(GLFW_PLATFORM, GLFW_PLATFORM_NULL);
  ASSERT_EQ(glfwInit(), GLFW_TRUE);
  glfwWindowHint(GLFW_CLIENT_API, GLFW_NO_API);

  GLFW_Window window({ .title = "Test", .rect = { { 640, 480 }, 100, 50 }, .properties = WindowProperty::Windowed });
  ASSERT_TRUE(window.IsOpen());
  auto* handle = static_cast<GLFWwindow*>(window.GetNativeHandle());

  window.SetPositionRelative(-500, -500);

  int x, y;
  glfwGetWindowPos(handle, &x, &y);
  EXPECT_EQ(x, -400);
  EXPECT_EQ(y, -450);
  EXPECT_EQ(window.GetRect().x, -400);
  EXPECT_EQ(window.GetRect().y, -450);
}

TEST(GLFWWindowTest, ResizeUpdatesNativeSizeAndRect)
{
  glfwInitHint(GLFW_PLATFORM, GLFW_PLATFORM_NULL);
  ASSERT_EQ(glfwInit(), GLFW_TRUE);
  glfwWindowHint(GLFW_CLIENT_API, GLFW_NO_API);

  GLFW_Window window({ .title = "Test", .rect = { { 640, 480 }, 100, 50 }, .properties = WindowProperty::Windowed });
  ASSERT_TRUE(window.IsOpen());
  auto* handle = static_cast<GLFWwindow*>(window.GetNativeHandle());

  window.Resize(800, 600);

  int width, height;
  glfwGetWindowSize(handle, &width, &height);
  EXPECT_EQ(width, 800);
  EXPECT_EQ(height, 600);
  EXPECT_EQ(window.GetRect().width, 800);
  EXPECT_EQ(window.GetRect().height, 600);
}

TEST(GLFWWindowTest, SetRectUpdatesNativeWindowAndRect)
{
  glfwInitHint(GLFW_PLATFORM, GLFW_PLATFORM_NULL);
  ASSERT_EQ(glfwInit(), GLFW_TRUE);
  glfwWindowHint(GLFW_CLIENT_API, GLFW_NO_API);

  GLFW_Window window({ .title = "Test", .rect = { { 640, 480 }, 100, 50 }, .properties = WindowProperty::Windowed });
  ASSERT_TRUE(window.IsOpen());
  auto* handle = static_cast<GLFWwindow*>(window.GetNativeHandle());

  window.SetRect({ { 800, 600 }, 200, 150 });

  int x, y, width, height;
  glfwGetWindowPos(handle, &x, &y);
  glfwGetWindowSize(handle, &width, &height);
  EXPECT_EQ(x, 200);
  EXPECT_EQ(y, 150);
  EXPECT_EQ(width, 800);
  EXPECT_EQ(height, 600);

  const WindowRect rect = window.GetRect();
  EXPECT_EQ(rect.x, 200);
  EXPECT_EQ(rect.y, 150);
  EXPECT_EQ(rect.width, 800);
  EXPECT_EQ(rect.height, 600);
}

// ---------------------------------------------------------------------------
// ----- Properties ----------------------------------------------------------
// ---------------------------------------------------------------------------

TEST(GLFWWindowTest, ToggleDecoratedAndResizable)
{
  glfwInitHint(GLFW_PLATFORM, GLFW_PLATFORM_NULL);
  ASSERT_EQ(glfwInit(), GLFW_TRUE);
  glfwWindowHint(GLFW_CLIENT_API, GLFW_NO_API);

  GLFW_Window window({ .title = "Test", .rect = { { 640, 480 }, 100, 50 }, .properties = WindowProperty::Windowed });
  ASSERT_TRUE(window.IsOpen());
  auto* handle = static_cast<GLFWwindow*>(window.GetNativeHandle());

  window.Toggle(WindowProperty::Decorated | WindowProperty::Resizable);
  EXPECT_TRUE(window.IsEnabled(WindowProperty::Decorated));
  EXPECT_TRUE(window.IsEnabled(WindowProperty::Resizable));
  EXPECT_TRUE(glfwGetWindowAttrib(handle, GLFW_DECORATED));
  EXPECT_TRUE(glfwGetWindowAttrib(handle, GLFW_RESIZABLE));

  window.Toggle(WindowProperty::Decorated);
  EXPECT_FALSE(window.IsEnabled(WindowProperty::Decorated));
  EXPECT_TRUE(window.IsEnabled(WindowProperty::Resizable));
  EXPECT_FALSE(glfwGetWindowAttrib(handle, GLFW_DECORATED));
  EXPECT_TRUE(glfwGetWindowAttrib(handle, GLFW_RESIZABLE));
}

TEST(GLFWWindowTest, EnableAndDisableAreIdempotent)
{
  glfwInitHint(GLFW_PLATFORM, GLFW_PLATFORM_NULL);
  ASSERT_EQ(glfwInit(), GLFW_TRUE);
  glfwWindowHint(GLFW_CLIENT_API, GLFW_NO_API);

  GLFW_Window window({ .title = "Test", .rect = { { 640, 480 }, 100, 50 }, .properties = WindowProperty::Windowed });
  ASSERT_TRUE(window.IsOpen());
  auto* handle = static_cast<GLFWwindow*>(window.GetNativeHandle());

  window.Enable(WindowProperty::Decorated);
  window.Enable(WindowProperty::Decorated);
  EXPECT_TRUE(window.IsEnabled(WindowProperty::Decorated));
  EXPECT_TRUE(glfwGetWindowAttrib(handle, GLFW_DECORATED));

  window.Disable(WindowProperty::Decorated);
  window.Disable(WindowProperty::Decorated);
  EXPECT_FALSE(window.IsEnabled(WindowProperty::Decorated));
  EXPECT_FALSE(glfwGetWindowAttrib(handle, GLFW_DECORATED));
}

TEST(GLFWWindowTest, MinimizeAndRestore)
{
  glfwInitHint(GLFW_PLATFORM, GLFW_PLATFORM_NULL);
  ASSERT_EQ(glfwInit(), GLFW_TRUE);
  glfwWindowHint(GLFW_CLIENT_API, GLFW_NO_API);

  GLFW_Window window({ .title = "Test", .rect = { { 640, 480 }, 100, 50 }, .properties = WindowProperty::Windowed });
  ASSERT_TRUE(window.IsOpen());
  auto* handle = static_cast<GLFWwindow*>(window.GetNativeHandle());

  window.Enable(WindowProperty::Minimized);
  EXPECT_TRUE(glfwGetWindowAttrib(handle, GLFW_ICONIFIED));

  window.Disable(WindowProperty::Minimized);
  EXPECT_FALSE(glfwGetWindowAttrib(handle, GLFW_ICONIFIED));
}

TEST(GLFWWindowTest, MaximizeAndRestore)
{
  glfwInitHint(GLFW_PLATFORM, GLFW_PLATFORM_NULL);
  ASSERT_EQ(glfwInit(), GLFW_TRUE);
  glfwWindowHint(GLFW_CLIENT_API, GLFW_NO_API);

  GLFW_Window window({ .title = "Test", .rect = { { 640, 480 }, 100, 50 }, .properties = WindowProperty::Windowed });
  ASSERT_TRUE(window.IsOpen());
  auto* handle = static_cast<GLFWwindow*>(window.GetNativeHandle());

  window.Enable(WindowProperty::Maximized);
  EXPECT_TRUE(glfwGetWindowAttrib(handle, GLFW_MAXIMIZED));

  window.Disable(WindowProperty::Maximized);
  EXPECT_FALSE(glfwGetWindowAttrib(handle, GLFW_MAXIMIZED));
}

TEST(GLFWWindowTest, UnrelatedPropertyKeepsMaximizedState)
{
  glfwInitHint(GLFW_PLATFORM, GLFW_PLATFORM_NULL);
  ASSERT_EQ(glfwInit(), GLFW_TRUE);
  glfwWindowHint(GLFW_CLIENT_API, GLFW_NO_API);

  GLFW_Window window({ .title = "Test", .rect = { { 640, 480 }, 100, 50 }, .properties = WindowProperty::Windowed });
  ASSERT_TRUE(window.IsOpen());
  auto* handle = static_cast<GLFWwindow*>(window.GetNativeHandle());

  // Maximized natively, as if by the user
  glfwMaximizeWindow(handle);
  window.Enable(WindowProperty::Decorated);

  EXPECT_TRUE(glfwGetWindowAttrib(handle, GLFW_MAXIMIZED));
}

TEST(GLFWWindowTest, OpenAppliesMaximized)
{
  glfwInitHint(GLFW_PLATFORM, GLFW_PLATFORM_NULL);
  ASSERT_EQ(glfwInit(), GLFW_TRUE);
  glfwWindowHint(GLFW_CLIENT_API, GLFW_NO_API);

  GLFW_Window window({ .title = "Test", .rect = { { 640, 480 }, 100, 50 }, .properties = WindowProperty::Windowed | WindowProperty::Maximized });
  ASSERT_TRUE(window.IsOpen());
  auto* handle = static_cast<GLFWwindow*>(window.GetNativeHandle());

  EXPECT_TRUE(window.IsEnabled(WindowProperty::Maximized));
  EXPECT_TRUE(glfwGetWindowAttrib(handle, GLFW_MAXIMIZED));
}

TEST(GLFWWindowTest, EnableFocusedFocusesWindow)
{
  glfwInitHint(GLFW_PLATFORM, GLFW_PLATFORM_NULL);
  ASSERT_EQ(glfwInit(), GLFW_TRUE);
  glfwWindowHint(GLFW_CLIENT_API, GLFW_NO_API);

  GLFW_Window first({ .title = "First", .rect = { { 640, 480 }, 0, 0 }, .properties = WindowProperty::Windowed });
  GLFW_Window second({ .title = "Second", .rect = { { 640, 480 }, 0, 0 }, .properties = WindowProperty::Windowed });
  ASSERT_TRUE(first.IsOpen());
  ASSERT_TRUE(second.IsOpen());

  auto* handle = static_cast<GLFWwindow*>(first.GetNativeHandle());
  ASSERT_FALSE(glfwGetWindowAttrib(handle, GLFW_FOCUSED));

  first.Enable(WindowProperty::Focused);

  EXPECT_TRUE(glfwGetWindowAttrib(handle, GLFW_FOCUSED));
}

// ---------------------------------------------------------------------------
// ----- Window Modes --------------------------------------------------------
// ---------------------------------------------------------------------------

TEST(GLFWWindowTest, OpensFSBorderless)
{
  glfwInitHint(GLFW_PLATFORM, GLFW_PLATFORM_NULL);
  ASSERT_EQ(glfwInit(), GLFW_TRUE);
  glfwWindowHint(GLFW_CLIENT_API, GLFW_NO_API);

  GLFW_Window window({ .title = "Test", .rect = { { 640, 480 }, 100, 50 }, .properties = WindowProperty::FSBorderless });
  ASSERT_TRUE(window.IsOpen());
  auto* handle = static_cast<GLFWwindow*>(window.GetNativeHandle());

  EXPECT_EQ(glfwGetWindowMonitor(handle), glfwGetPrimaryMonitor());
  EXPECT_EQ(window.GetRect().width, 1920);
  EXPECT_EQ(window.GetRect().height, 1080);
  EXPECT_TRUE(window.IsEnabled(WindowProperty::FSBorderless));
}

TEST(GLFWWindowTest, OpensFSExclusive)
{
  glfwInitHint(GLFW_PLATFORM, GLFW_PLATFORM_NULL);
  ASSERT_EQ(glfwInit(), GLFW_TRUE);
  glfwWindowHint(GLFW_CLIENT_API, GLFW_NO_API);

  GLFW_Window window({ .title = "Test", .rect = { { 640, 480 }, 100, 50 }, .properties = WindowProperty::FSExclusive });
  ASSERT_TRUE(window.IsOpen());
  auto* handle = static_cast<GLFWwindow*>(window.GetNativeHandle());

  EXPECT_EQ(glfwGetWindowMonitor(handle), glfwGetPrimaryMonitor());
  EXPECT_EQ(window.GetRect().width, 1920);
  EXPECT_EQ(window.GetRect().height, 1080);
  EXPECT_TRUE(window.IsEnabled(WindowProperty::FSExclusive));
}

TEST(GLFWWindowTest, EnableFSBorderlessEntersFullscreen)
{
  glfwInitHint(GLFW_PLATFORM, GLFW_PLATFORM_NULL);
  ASSERT_EQ(glfwInit(), GLFW_TRUE);
  glfwWindowHint(GLFW_CLIENT_API, GLFW_NO_API);

  GLFW_Window window({ .title = "Test", .rect = { { 640, 480 }, 100, 50 }, .properties = WindowProperty::Windowed });
  ASSERT_TRUE(window.IsOpen());
  auto* handle = static_cast<GLFWwindow*>(window.GetNativeHandle());

  window.Enable(WindowProperty::FSBorderless);

  EXPECT_EQ(glfwGetWindowMonitor(handle), glfwGetPrimaryMonitor());
  EXPECT_TRUE(window.IsEnabled(WindowProperty::FSBorderless));
  EXPECT_FALSE(window.IsEnabled(WindowProperty::Windowed));
}

TEST(GLFWWindowTest, EnableFSExclusiveEntersFullscreen)
{
  glfwInitHint(GLFW_PLATFORM, GLFW_PLATFORM_NULL);
  ASSERT_EQ(glfwInit(), GLFW_TRUE);
  glfwWindowHint(GLFW_CLIENT_API, GLFW_NO_API);

  GLFW_Window window({ .title = "Test", .rect = { { 640, 480 }, 100, 50 }, .properties = WindowProperty::Windowed });
  ASSERT_TRUE(window.IsOpen());
  auto* handle = static_cast<GLFWwindow*>(window.GetNativeHandle());

  window.Enable(WindowProperty::FSExclusive);

  EXPECT_EQ(glfwGetWindowMonitor(handle), glfwGetPrimaryMonitor());
  EXPECT_TRUE(window.IsEnabled(WindowProperty::FSExclusive));
  EXPECT_FALSE(window.IsEnabled(WindowProperty::Windowed));
}

TEST(GLFWWindowTest, EnableWindowedRestoresRect)
{
  glfwInitHint(GLFW_PLATFORM, GLFW_PLATFORM_NULL);
  ASSERT_EQ(glfwInit(), GLFW_TRUE);
  glfwWindowHint(GLFW_CLIENT_API, GLFW_NO_API);

  GLFW_Window window({ .title = "Test", .rect = { { 640, 480 }, 100, 50 }, .properties = WindowProperty::Windowed });
  ASSERT_TRUE(window.IsOpen());
  auto* handle = static_cast<GLFWwindow*>(window.GetNativeHandle());

  window.SetRect({ { 800, 600 }, 200, 150 });
  window.Enable(WindowProperty::FSBorderless);
  ASSERT_NE(glfwGetWindowMonitor(handle), nullptr);

  // Moving between fullscreen modes shouldn't overwrite the windowed rect
  window.Enable(WindowProperty::FSExclusive);
  ASSERT_NE(glfwGetWindowMonitor(handle), nullptr);

  window.Enable(WindowProperty::Windowed);

  int x, y, width, height;
  glfwGetWindowPos(handle, &x, &y);
  glfwGetWindowSize(handle, &width, &height);
  EXPECT_EQ(glfwGetWindowMonitor(handle), nullptr);
  EXPECT_EQ(x, 200);
  EXPECT_EQ(y, 150);
  EXPECT_EQ(width, 800);
  EXPECT_EQ(height, 600);
  EXPECT_FALSE(window.IsEnabled(WindowProperty::FSBorderless));
  EXPECT_FALSE(window.IsEnabled(WindowProperty::FSExclusive));
}

TEST(GLFWWindowTest, DisablingFullscreenReturnsToWindowed)
{
  glfwInitHint(GLFW_PLATFORM, GLFW_PLATFORM_NULL);
  ASSERT_EQ(glfwInit(), GLFW_TRUE);
  glfwWindowHint(GLFW_CLIENT_API, GLFW_NO_API);

  GLFW_Window window({ .title = "Test", .rect = { { 640, 480 }, 100, 50 }, .properties = WindowProperty::Windowed });
  ASSERT_TRUE(window.IsOpen());
  auto* handle = static_cast<GLFWwindow*>(window.GetNativeHandle());

  window.Enable(WindowProperty::FSBorderless);
  ASSERT_NE(glfwGetWindowMonitor(handle), nullptr);

  window.Disable(WindowProperty::FSBorderless);

  EXPECT_EQ(glfwGetWindowMonitor(handle), nullptr);
  EXPECT_TRUE(window.IsEnabled(WindowProperty::Windowed));
}

TEST(GLFWWindowTest, DisplayModeChangesIgnoredWhenWindowed)
{
  glfwInitHint(GLFW_PLATFORM, GLFW_PLATFORM_NULL);
  ASSERT_EQ(glfwInit(), GLFW_TRUE);
  glfwWindowHint(GLFW_CLIENT_API, GLFW_NO_API);

  GLFW_Window window({ .title = "Test", .rect = { { 640, 480 }, 100, 50 }, .properties = WindowProperty::Windowed });
  ASSERT_TRUE(window.IsOpen());
  auto* handle = static_cast<GLFWwindow*>(window.GetNativeHandle());

  window.SetResolution({ 1280, 720 });
  window.SetRefreshRate(144);

  EXPECT_EQ(glfwGetWindowMonitor(handle), nullptr);
  EXPECT_EQ(window.GetRect().width, 640);
  EXPECT_EQ(window.GetRect().height, 480);
}

TEST(GLFWWindowTest, DisplayModeGettersReportActualMode)
{
  glfwInitHint(GLFW_PLATFORM, GLFW_PLATFORM_NULL);
  ASSERT_EQ(glfwInit(), GLFW_TRUE);
  glfwWindowHint(GLFW_CLIENT_API, GLFW_NO_API);

  GLFW_Window window({ .title = "Test", .rect = { { 640, 480 }, 100, 50 }, .properties = WindowProperty::FSExclusive });
  ASSERT_TRUE(window.IsOpen());
  auto* handle = static_cast<GLFWwindow*>(window.GetNativeHandle());

  window.SetResolution({ 1280, 720 });
  window.SetRefreshRate(144);

  EXPECT_EQ(glfwGetWindowMonitor(handle), glfwGetPrimaryMonitor());

  // The null platform only supports a single mode, so the request can't be honored
  const GLFWvidmode* vidmode = glfwGetVideoMode(glfwGetPrimaryMonitor());
  EXPECT_EQ(window.GetWindowResolution().width, vidmode->width);
  EXPECT_EQ(window.GetWindowResolution().height, vidmode->height);
  EXPECT_EQ(window.GetRefreshRate(), vidmode->refreshRate);

  // Windowed mode reports the display's mode, not the window's size
  window.Enable(WindowProperty::Windowed);
  EXPECT_EQ(window.GetWindowResolution().width, vidmode->width);
  EXPECT_EQ(window.GetWindowResolution().height, vidmode->height);
  EXPECT_EQ(window.GetRefreshRate(), vidmode->refreshRate);

  window.Close();
  EXPECT_EQ(window.GetWindowResolution().width, 0);
  EXPECT_EQ(window.GetWindowResolution().height, 0);
  EXPECT_EQ(window.GetRefreshRate(), 0);
}

// ---------------------------------------------------------------------------
// ----- Native State Callbacks ----------------------------------------------
// ---------------------------------------------------------------------------

// These change the native window directly through GLFW, as if by the user or window system

TEST(GLFWWindowTest, GetRectTracksNativeMoveAndResize)
{
  glfwInitHint(GLFW_PLATFORM, GLFW_PLATFORM_NULL);
  ASSERT_EQ(glfwInit(), GLFW_TRUE);
  glfwWindowHint(GLFW_CLIENT_API, GLFW_NO_API);

  GLFW_Window window({ .title = "Test", .rect = { { 640, 480 }, 100, 50 }, .properties = WindowProperty::Windowed });
  ASSERT_TRUE(window.IsOpen());
  auto* handle = static_cast<GLFWwindow*>(window.GetNativeHandle());

  glfwSetWindowPos(handle, 300, 200);
  glfwSetWindowSize(handle, 1024, 768);

  EXPECT_EQ(window.GetRect().x, 300);
  EXPECT_EQ(window.GetRect().y, 200);
  EXPECT_EQ(window.GetRect().width, 1024);
  EXPECT_EQ(window.GetRect().height, 768);
}

TEST(GLFWWindowTest, GetRectTracksNegativeNativePosition)
{
  glfwInitHint(GLFW_PLATFORM, GLFW_PLATFORM_NULL);
  ASSERT_EQ(glfwInit(), GLFW_TRUE);
  glfwWindowHint(GLFW_CLIENT_API, GLFW_NO_API);

  GLFW_Window window({ .title = "Test", .rect = { { 640, 480 }, 100, 50 }, .properties = WindowProperty::Windowed });
  ASSERT_TRUE(window.IsOpen());
  auto* handle = static_cast<GLFWwindow*>(window.GetNativeHandle());

  glfwSetWindowPos(handle, -300, -200);

  EXPECT_EQ(window.GetRect().x, -300);
  EXPECT_EQ(window.GetRect().y, -200);

  // The position should survive a trip through fullscreen
  window.Enable(WindowProperty::FSBorderless);
  window.Enable(WindowProperty::Windowed);
  EXPECT_EQ(window.GetRect().x, -300);
  EXPECT_EQ(window.GetRect().y, -200);
}

TEST(GLFWWindowTest, GetRectIgnoresChangesWhileMinimized)
{
  glfwInitHint(GLFW_PLATFORM, GLFW_PLATFORM_NULL);
  ASSERT_EQ(glfwInit(), GLFW_TRUE);
  glfwWindowHint(GLFW_CLIENT_API, GLFW_NO_API);

  GLFW_Window window({ .title = "Test", .rect = { { 640, 480 }, 100, 50 }, .properties = WindowProperty::Windowed });
  ASSERT_TRUE(window.IsOpen());
  auto* handle = static_cast<GLFWwindow*>(window.GetNativeHandle());

  // Windows reports placeholder values for minimized windows
  glfwIconifyWindow(handle);
  glfwSetWindowPos(handle, -32000, -32000);
  glfwSetWindowSize(handle, 0, 0);

  EXPECT_EQ(window.GetRect().x, 100);
  EXPECT_EQ(window.GetRect().y, 50);
  EXPECT_EQ(window.GetRect().width, 640);
  EXPECT_EQ(window.GetRect().height, 480);
}

TEST(GLFWWindowTest, GetRectTracksFullscreen)
{
  glfwInitHint(GLFW_PLATFORM, GLFW_PLATFORM_NULL);
  ASSERT_EQ(glfwInit(), GLFW_TRUE);
  glfwWindowHint(GLFW_CLIENT_API, GLFW_NO_API);

  GLFW_Window window({ .title = "Test", .rect = { { 640, 480 }, 100, 50 }, .properties = WindowProperty::Windowed });
  ASSERT_TRUE(window.IsOpen());
  auto* handle = static_cast<GLFWwindow*>(window.GetNativeHandle());

  window.Enable(WindowProperty::FSBorderless);
  window.SetPosition(10, 10);

  EXPECT_EQ(window.GetRect().x, 0);
  EXPECT_EQ(window.GetRect().y, 0);
  EXPECT_EQ(window.GetRect().width, 1920);
  EXPECT_EQ(window.GetRect().height, 1080);

  window.Enable(WindowProperty::Windowed);

  EXPECT_EQ(window.GetRect().x, 100);
  EXPECT_EQ(window.GetRect().y, 50);
  EXPECT_EQ(window.GetRect().width, 640);
  EXPECT_EQ(window.GetRect().height, 480);
}

TEST(GLFWWindowTest, LeavingFullscreenRestoresUserRect)
{
  glfwInitHint(GLFW_PLATFORM, GLFW_PLATFORM_NULL);
  ASSERT_EQ(glfwInit(), GLFW_TRUE);
  glfwWindowHint(GLFW_CLIENT_API, GLFW_NO_API);

  GLFW_Window window({ .title = "Test", .rect = { { 640, 480 }, 100, 50 }, .properties = WindowProperty::Windowed });
  ASSERT_TRUE(window.IsOpen());
  auto* handle = static_cast<GLFWwindow*>(window.GetNativeHandle());

  glfwSetWindowPos(handle, 300, 200);
  glfwSetWindowSize(handle, 1024, 768);

  window.Enable(WindowProperty::FSExclusive);
  window.Enable(WindowProperty::Windowed);

  EXPECT_EQ(window.GetRect().x, 300);
  EXPECT_EQ(window.GetRect().y, 200);
  EXPECT_EQ(window.GetRect().width, 1024);
  EXPECT_EQ(window.GetRect().height, 768);
}

TEST(GLFWWindowTest, LeavingFullscreenIgnoresMaximizedRect)
{
  glfwInitHint(GLFW_PLATFORM, GLFW_PLATFORM_NULL);
  ASSERT_EQ(glfwInit(), GLFW_TRUE);
  glfwWindowHint(GLFW_CLIENT_API, GLFW_NO_API);

  GLFW_Window window({ .title = "Test", .rect = { { 640, 480 }, 100, 50 }, .properties = WindowProperty::Windowed });
  ASSERT_TRUE(window.IsOpen());
  auto* handle = static_cast<GLFWwindow*>(window.GetNativeHandle());

  glfwMaximizeWindow(handle);
  glfwSetWindowPos(handle, 0, 0);
  glfwSetWindowSize(handle, 1920, 1040);
  ASSERT_EQ(window.GetRect().width, 1920);

  window.Enable(WindowProperty::FSBorderless);
  window.Enable(WindowProperty::Windowed);

  EXPECT_EQ(window.GetRect().x, 100);
  EXPECT_EQ(window.GetRect().y, 50);
  EXPECT_EQ(window.GetRect().width, 640);
  EXPECT_EQ(window.GetRect().height, 480);
}

TEST(GLFWWindowTest, PropertiesTrackNativeMinimizeAndMaximize)
{
  glfwInitHint(GLFW_PLATFORM, GLFW_PLATFORM_NULL);
  ASSERT_EQ(glfwInit(), GLFW_TRUE);
  glfwWindowHint(GLFW_CLIENT_API, GLFW_NO_API);

  GLFW_Window window({ .title = "Test", .rect = { { 640, 480 }, 100, 50 }, .properties = WindowProperty::Windowed });
  ASSERT_TRUE(window.IsOpen());
  auto* handle = static_cast<GLFWwindow*>(window.GetNativeHandle());

  glfwMaximizeWindow(handle);
  EXPECT_TRUE(window.IsEnabled(WindowProperty::Maximized));

  // Toggling should act on the state the user left the window in
  window.Toggle(WindowProperty::Maximized);
  EXPECT_FALSE(window.IsEnabled(WindowProperty::Maximized));
  EXPECT_FALSE(glfwGetWindowAttrib(handle, GLFW_MAXIMIZED));

  glfwIconifyWindow(handle);
  EXPECT_TRUE(window.IsEnabled(WindowProperty::Minimized));

  glfwRestoreWindow(handle);
  EXPECT_FALSE(window.IsEnabled(WindowProperty::Minimized));
}

TEST(GLFWWindowTest, UnminimizingKeepsMaximizedState)
{
  glfwInitHint(GLFW_PLATFORM, GLFW_PLATFORM_NULL);
  ASSERT_EQ(glfwInit(), GLFW_TRUE);
  glfwWindowHint(GLFW_CLIENT_API, GLFW_NO_API);

  GLFW_Window window({ .title = "Test", .rect = { { 640, 480 }, 100, 50 }, .properties = WindowProperty::Windowed });
  ASSERT_TRUE(window.IsOpen());
  auto* handle = static_cast<GLFWwindow*>(window.GetNativeHandle());

  window.Enable(WindowProperty::Maximized);
  window.Enable(WindowProperty::Minimized);
  window.Disable(WindowProperty::Minimized);

  EXPECT_FALSE(glfwGetWindowAttrib(handle, GLFW_ICONIFIED));
  EXPECT_TRUE(glfwGetWindowAttrib(handle, GLFW_MAXIMIZED));
  EXPECT_FALSE(window.IsEnabled(WindowProperty::Minimized));
  EXPECT_TRUE(window.IsEnabled(WindowProperty::Maximized));
}

TEST(GLFWWindowTest, FocusedTracksNativeFocus)
{
  glfwInitHint(GLFW_PLATFORM, GLFW_PLATFORM_NULL);
  ASSERT_EQ(glfwInit(), GLFW_TRUE);
  glfwWindowHint(GLFW_CLIENT_API, GLFW_NO_API);

  GLFW_Window first({ .title = "First", .rect = { { 640, 480 }, 0, 0 }, .properties = WindowProperty::Windowed });
  ASSERT_TRUE(first.IsOpen());
  EXPECT_TRUE(first.IsEnabled(WindowProperty::Focused));

  GLFW_Window second({ .title = "Second", .rect = { { 640, 480 }, 0, 0 }, .properties = WindowProperty::Windowed });
  ASSERT_TRUE(second.IsOpen());
  EXPECT_FALSE(first.IsEnabled(WindowProperty::Focused));
  EXPECT_TRUE(second.IsEnabled(WindowProperty::Focused));

  // A window can't give up focus by itself
  second.Disable(WindowProperty::Focused);
  EXPECT_TRUE(second.IsEnabled(WindowProperty::Focused));
}
