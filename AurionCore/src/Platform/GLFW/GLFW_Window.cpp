module;

#include <GLFW/glfw3.h>
#include <algorithm>
#include <string>
#include <string_view>

module Aurion.GLFW;

import Aurion.Types;
import Aurion.Log;

namespace Aurion
{
  GLFW_Window::GLFW_Window()
    : m_native_handle(nullptr), m_rect({}), m_rect_cached({}),
      m_resolution({ .width = 0, .height = 0 }), m_refresh_rate(0), m_properties(0)
  {

  }

  GLFW_Window::GLFW_Window(const WindowDescription& desc)
    : m_native_handle(nullptr), m_rect(desc.rect), m_rect_cached(desc.rect),
      m_resolution({ .width = 0, .height = 0 }), m_refresh_rate(desc.refresh_rate),
      m_properties(desc.properties)
  {
    GLFW_Window::Open(desc);
  }

  GLFW_Window::~GLFW_Window()
  {
    GLFW_Window::Close();
  }

  void* GLFW_Window::GetNativeHandle()
  {
    return m_native_handle;
  }

  void GLFW_Window::PollEvents(bool swap_buffers)
  {
    if (!IsOpen())
      return;

    if (glfwWindowShouldClose(m_native_handle))
    {
      // Reset window user pointer
      glfwSetWindowUserPointer(m_native_handle, nullptr);

      // Destroy native window
      glfwDestroyWindow(m_native_handle);

      // Reset internal state
      m_native_handle = nullptr;
      return;
    }

    if (swap_buffers)
      glfwSwapBuffers(m_native_handle);

    glfwPollEvents();
  }

  bool GLFW_Window::IsOpen()
  {
    return m_native_handle != nullptr;
  }

  void GLFW_Window::Open(const WindowDescription& desc)
  {
    if (IsOpen())
      return;

    // Update members and cache rect
    m_rect = desc.rect;
    m_rect_cached = desc.rect;
    m_resolution = { .width = 0, .height = 0 }; // Native, until SetResolution is used
    m_refresh_rate = desc.refresh_rate;
    m_properties = desc.properties;

    // Windows always open on the primary monitor when fullscreen
    GLFWmonitor* monitor = glfwGetPrimaryMonitor();

    // Check for fullscreen
    bool is_borderless_fs = desc.properties.Contains(WindowProperty::FSBorderless);
    bool is_exclusive_fs = desc.properties.Contains(WindowProperty::FSExclusive);
    bool is_fs = (is_borderless_fs || is_exclusive_fs) && monitor;

    // Exactly one window mode is active at a time
    m_properties &= ~(WindowProperty::Windowed | WindowProperty::FSBorderless | WindowProperty::FSExclusive);
    m_properties |= !is_fs ? WindowProperty::Windowed :
      is_borderless_fs ? WindowProperty::FSBorderless : WindowProperty::FSExclusive;

    // Default Configure GLFW window
    glfwWindowHint(GLFW_RESIZABLE, desc.properties.Contains(WindowProperty::Resizable));
    glfwWindowHint(GLFW_DECORATED, desc.properties.Contains(WindowProperty::Decorated));

    // Fullscreen window hints
    if (is_fs)
    {
      // Get monitor video mode
      const GLFWvidmode* vidmode = glfwGetVideoMode(monitor);

      // Fullscreen always opens at the monitor's resolution. The described rect is kept for windowed mode.
      m_rect.width = static_cast<u16>(vidmode->width);
      m_rect.height = static_cast<u16>(vidmode->height);
      m_rect.x = 0;
      m_rect.y = 0;

      const int default_refresh_rate = is_borderless_fs ? vidmode->refreshRate : GLFW_DONT_CARE;
      glfwWindowHint(GLFW_REFRESH_RATE, m_refresh_rate == 0 ? default_refresh_rate : m_refresh_rate);

      // Set fullscreen-borderless GLFW hints
      if (is_borderless_fs)
      {
        glfwWindowHint(GLFW_RED_BITS, vidmode->redBits);
        glfwWindowHint(GLFW_GREEN_BITS, vidmode->greenBits);
        glfwWindowHint(GLFW_BLUE_BITS, vidmode->blueBits);
      }
    }
    else // Set window position hints
    {
      glfwWindowHint(GLFW_POSITION_X, m_rect.x);
      glfwWindowHint(GLFW_POSITION_Y, m_rect.y);
    }

    m_native_handle = glfwCreateWindow(
      m_rect.width,
      m_rect.height,
      std::string(desc.title).c_str(), // string_view may not be null-terminated
      is_fs ? monitor : nullptr,
      nullptr // Don't share resources
    );

    if (!m_native_handle)
      return;

    // If window creation was successful, set the user pointer
    //  and bring this window to the front
    glfwSetWindowUserPointer(m_native_handle, this);

    // Keep internal state up to date with changes made by the user or window system
    glfwSetWindowPosCallback(m_native_handle, [](GLFWwindow* handle, int, int) {
      static_cast<GLFW_Window*>(glfwGetWindowUserPointer(handle))->SyncState();
    });
    glfwSetWindowSizeCallback(m_native_handle, [](GLFWwindow* handle, int, int) {
      static_cast<GLFW_Window*>(glfwGetWindowUserPointer(handle))->SyncState();
    });
    glfwSetWindowIconifyCallback(m_native_handle, [](GLFWwindow* handle, int) {
      static_cast<GLFW_Window*>(glfwGetWindowUserPointer(handle))->SyncState();
    });
    glfwSetWindowMaximizeCallback(m_native_handle, [](GLFWwindow* handle, int) {
      static_cast<GLFW_Window*>(glfwGetWindowUserPointer(handle))->SyncState();
    });
    glfwSetWindowFocusCallback(m_native_handle, [](GLFWwindow* handle, int) {
      static_cast<GLFW_Window*>(glfwGetWindowUserPointer(handle))->SyncState();
    });

    // The window system may not have given us exactly what was requested
    SyncState();
    glfwFocusWindow(m_native_handle);

    // Apply the initial minimized/maximized state
    if (!is_fs)
      GLFW_Window::Enable(desc.properties & (WindowProperty::Minimized | WindowProperty::Maximized));
  }

  void GLFW_Window::Close()
  {
    if (m_native_handle)
    {
      // Reset window user pointer
      glfwSetWindowUserPointer(m_native_handle, nullptr);

      // Destroy native window
      glfwDestroyWindow(m_native_handle);
      m_native_handle = nullptr;
    }
  }

  void GLFW_Window::Toggle(const Flags<WindowProperty>& properties)
  {
    if (!IsOpen())
      return;

    m_properties ^= properties;
    GLFW_Window::OnPropertiesChanged(properties);
  }

  void GLFW_Window::Disable(const Flags<WindowProperty>& properties)
  {
    if (!IsOpen())
      return;

    m_properties &= ~properties;
    GLFW_Window::OnPropertiesChanged(properties);
  }

  void GLFW_Window::Enable(const Flags<WindowProperty>& properties)
  {
    if (!IsOpen())
      return;

    m_properties |= properties;
    GLFW_Window::OnPropertiesChanged(properties);
  }

  bool GLFW_Window::IsEnabled(const WindowProperty& property)
  {
    return m_properties.Contains(property);
  }

  void GLFW_Window::SetTitle(std::string_view title)
  {
    if (!IsOpen())
      return;

    glfwSetWindowTitle(m_native_handle, std::string(title).c_str());
  }

  void GLFW_Window::SetRect(const WindowRect& rect)
  {
    if (!IsOpen())
      return;

    GLFW_Window::Resize(rect.width, rect.height);
    GLFW_Window::SetPosition(rect.x, rect.y);
  }

  void GLFW_Window::Resize(u16 width, u16 height)
  {
    if (!IsOpen())
      return;

    m_rect.width = width;
    m_rect.height = height;
    glfwSetWindowSize(m_native_handle, width, height);
  }

  void GLFW_Window::SetPosition(i32 x, i32 y)
  {
    // Fullscreen windows are positioned by their monitor
    if (!IsOpen() || glfwGetWindowMonitor(m_native_handle))
      return;

    m_rect.x = x;
    m_rect.y = y;
    glfwSetWindowPos(m_native_handle, x, y);
  }

  void GLFW_Window::SetPositionRelative(i32 x, i32 y)
  {
    if (!IsOpen())
      return;

    GLFW_Window::SetPosition(m_rect.x + x, m_rect.y + y);
  }

  void GLFW_Window::SetResolution(const WindowResolution& resolution)
  {
    if (!IsOpen() || m_properties & WindowProperty::Windowed)
      return;

    m_resolution = resolution;

    // Get monitor video mode
    GLFWmonitor* monitor = GetActiveMonitor(m_native_handle);
    const GLFWvidmode* vidmode = glfwGetVideoMode(monitor);

    glfwSetWindowMonitor(
      m_native_handle,
      monitor,
      0, 0,
      resolution.width, resolution.height,
      m_refresh_rate == 0 ? vidmode->refreshRate : m_refresh_rate
    );
  }

  void GLFW_Window::SetRefreshRate(const u16& refresh_rate)
  {
    if (!IsOpen() || m_properties & WindowProperty::Windowed)
      return;

    m_refresh_rate = refresh_rate;

    // Re-apply the current fullscreen mode with the new refresh rate
    OnWindowModeChanged({});
  }

  WindowRect GLFW_Window::GetRect()
  {
    return m_rect;
  }

  u16 GLFW_Window::GetRefreshRate()
  {
    GLFWmonitor* monitor = IsOpen() ? GetActiveMonitor(m_native_handle) : nullptr;
    const GLFWvidmode* vidmode = monitor ? glfwGetVideoMode(monitor) : nullptr;
    return vidmode ? static_cast<u16>(vidmode->refreshRate) : 0;
  }

  WindowResolution GLFW_Window::GetWindowResolution()
  {
    GLFWmonitor* monitor = IsOpen() ? GetActiveMonitor(m_native_handle) : nullptr;
    const GLFWvidmode* vidmode = monitor ? glfwGetVideoMode(monitor) : nullptr;
    if (!vidmode)
      return { .width = 0, .height = 0 };

    return {
      .width = static_cast<u16>(vidmode->width),
      .height = static_cast<u16>(vidmode->height)
    };
  }

  void GLFW_Window::OnPropertiesChanged(const Flags<WindowProperty>& changes)
  {
    // First, determine whether the window mode was changed
    Flags<WindowProperty> window_mode = WindowProperty::Windowed |
      WindowProperty::FSExclusive | WindowProperty::FSBorderless;

    // If the window mode changed, apply the changes
    if (!!(changes & window_mode))
      OnWindowModeChanged(m_properties & changes & window_mode);

    // Minimized/Maximized changes should only be responded to if we're in windowed mode
    if (!!(changes & (WindowProperty::Minimized | WindowProperty::Maximized)) &&
        m_properties.Contains(WindowProperty::Windowed))
    {
      const bool minimized = m_properties.Contains(WindowProperty::Minimized);
      const bool maximized = m_properties.Contains(WindowProperty::Maximized);

      // Minimized/Maximized state changes
      if (minimized)
        glfwIconifyWindow(m_native_handle);
      else
      {
        // Maximizing alone doesn't bring back a minimized window on every platform
        if (!maximized || glfwGetWindowAttrib(m_native_handle, GLFW_ICONIFIED))
          glfwRestoreWindow(m_native_handle);

        if (maximized)
          glfwMaximizeWindow(m_native_handle);
      }
    }

    // Resizing
    if (changes.Contains(WindowProperty::Resizable))
      glfwSetWindowAttrib(m_native_handle, GLFW_RESIZABLE, m_properties.Contains(WindowProperty::Resizable));

    // Decoration
    if (changes.Contains(WindowProperty::Decorated))
      glfwSetWindowAttrib(m_native_handle, GLFW_DECORATED, m_properties.Contains(WindowProperty::Decorated));

    // Bringing this window to the front
    if (changes.Contains(WindowProperty::Focused))
    {
      if (m_properties.Contains(WindowProperty::Focused))
        glfwFocusWindow(m_native_handle);

      // Focus is only ever a request, so report what the window system decided
      SyncState();
    }
  }

  void GLFW_Window::OnWindowModeChanged(const Flags<WindowProperty>& requested)
  {
    const Flags<WindowProperty> window_mode = WindowProperty::Windowed |
      WindowProperty::FSExclusive | WindowProperty::FSBorderless;

    // Newly enabled modes win. If modes were only disabled, use whichever is left.
    const Flags<WindowProperty> candidates = !!requested ? requested : m_properties & window_mode;

    // Changes apply in order of precedence:
    //  Windowed -> Borderless FS -> Exclusive FS
    GLFWmonitor* monitor = GetActiveMonitor(m_native_handle);
    WindowProperty mode = WindowProperty::Windowed;
    if (monitor && !candidates.Contains(WindowProperty::Windowed))
    {
      if (candidates.Contains(WindowProperty::FSBorderless))
        mode = WindowProperty::FSBorderless;
      else if (candidates.Contains(WindowProperty::FSExclusive))
        mode = WindowProperty::FSExclusive;
    }

    // Exactly one window mode is active at a time
    m_properties &= ~window_mode;
    m_properties |= mode;

    const bool was_windowed = glfwGetWindowMonitor(m_native_handle) == nullptr;

    if (mode == WindowProperty::Windowed)
    {
      if (was_windowed)
        return;

      // Pull cached data
      m_rect = m_rect_cached;

      // Change to windowed mode
      glfwSetWindowMonitor(
        m_native_handle,
        nullptr,
        m_rect.x, m_rect.y,
        m_rect.width, m_rect.height,
        0 // Ignore refresh rate
      );

      return;
    }

    // Get monitor video mode
    const GLFWvidmode* vidmode = glfwGetVideoMode(monitor);

    // Only cache when leaving windowed mode, not when swapping fullscreen modes
    if (was_windowed && !glfwGetWindowAttrib(m_native_handle, GLFW_MAXIMIZED))
      m_rect_cached = m_rect;

    if (mode == WindowProperty::FSBorderless)
    {
      // Change to Borderless Fullscreen mode
      glfwSetWindowMonitor(
        m_native_handle,
        monitor,
        0, 0,
        vidmode->width, vidmode->height,
        m_refresh_rate == 0 ? vidmode->refreshRate : m_refresh_rate
      );

      // Not every platform sends events for this
      SyncState();
      return;
    }

    // Change to Exclusive Fullscreen mode otherwise, at the monitor's resolution unless one was requested
    const bool use_native = m_resolution.width == 0 || m_resolution.height == 0;
    glfwSetWindowMonitor(
      m_native_handle,
      monitor,
      0, 0,
      use_native ? vidmode->width : m_resolution.width,
      use_native ? vidmode->height : m_resolution.height,
      m_refresh_rate == 0 ? GLFW_DONT_CARE : m_refresh_rate
    );

    SyncState();
  }

  GLFWmonitor* GLFW_Window::GetActiveMonitor(GLFWwindow* window)
  {
    if (GLFWmonitor* monitor = glfwGetWindowMonitor(window))
      return monitor;

    GLFWmonitor* active = glfwGetPrimaryMonitor();

    // Wayland doesn't expose window positions
    if (glfwGetPlatform() == GLFW_PLATFORM_WAYLAND)
      return active;

    int x, y, width, height;
    glfwGetWindowPos(window, &x, &y);
    glfwGetWindowSize(window, &width, &height);

    int count = 0;
    GLFWmonitor** monitors = glfwGetMonitors(&count);

    i64 largest_overlap = 0;
    for (int i = 0; i < count; i++)
    {
      int monitor_x, monitor_y;
      glfwGetMonitorPos(monitors[i], &monitor_x, &monitor_y);

      const GLFWvidmode* vidmode = glfwGetVideoMode(monitors[i]);
      if (!vidmode)
        continue;

      const i64 overlap_x = std::min(x + width, monitor_x + vidmode->width) - std::max(x, monitor_x);
      const i64 overlap_y = std::min(y + height, monitor_y + vidmode->height) - std::max(y, monitor_y);
      if (overlap_x <= 0 || overlap_y <= 0 || overlap_x * overlap_y <= largest_overlap)
        continue;

      largest_overlap = overlap_x * overlap_y;
      active = monitors[i];
    }

    return active;
  }

  void GLFW_Window::SyncState()
  {
    const bool minimized = glfwGetWindowAttrib(m_native_handle, GLFW_ICONIFIED);
    const bool maximized = glfwGetWindowAttrib(m_native_handle, GLFW_MAXIMIZED);
    const bool focused = glfwGetWindowAttrib(m_native_handle, GLFW_FOCUSED);
    const bool windowed = glfwGetWindowMonitor(m_native_handle) == nullptr;

    m_properties &= ~(WindowProperty::Minimized | WindowProperty::Maximized | WindowProperty::Focused);
    if (minimized)
      m_properties |= WindowProperty::Minimized;
    if (maximized)
      m_properties |= WindowProperty::Maximized;
    if (focused)
      m_properties |= WindowProperty::Focused;

    // GLFW forces windowed mode when a fullscreen window's monitor is disconnected
    if (windowed)
    {
      m_properties &= ~(WindowProperty::FSBorderless | WindowProperty::FSExclusive);
      m_properties |= WindowProperty::Windowed;
    }

    // Windows reports minimized windows as 0x0 and off-screen, so keep the last real rect
    if (minimized)
      return;

    int width, height;
    glfwGetWindowSize(m_native_handle, &width, &height);
    m_rect.width = static_cast<u16>(width);
    m_rect.height = static_cast<u16>(height);

    // Wayland doesn't expose window positions, and reports an error when asked
    if (glfwGetPlatform() != GLFW_PLATFORM_WAYLAND)
      glfwGetWindowPos(m_native_handle, &m_rect.x, &m_rect.y);

    // Fullscreen and maximized rects aren't what windowed mode should be restored to
    if (windowed && !maximized)
      m_rect_cached = m_rect;
  }
}
