module;

#include <Aurion/Export.h>

#include <type_traits>
#include <string_view>

export module Aurion.Window:Window;

import Aurion.Types;
import Aurion.Input;
import Aurion.Utility;

export namespace Aurion
{
  // A bit-mask of basic window properties
  enum class AURION_API WindowProperty : u8
  {
    Windowed = 1 << 0,
    FSBorderless = 1 << 1, // Fullscreen Borderless
    FSExclusive = 1 << 2, // Fullscreen Exclusive
    Resizable = 1 << 3,
    Decorated = 1 << 4,
    Minimized = 1 << 5,
    Maximized = 1 << 6,
    Focused = 1 << 7,
  };

  // Enables bit-wise flag conversion and comparison for WindowProperty
  template <>
  struct EnableBitwiseFlags<WindowProperty> : std::true_type {};
  template struct Flags<WindowProperty>;

  struct AURION_API WindowResolution
  {
    u16 width = 1920;
    u16 height = 1080;
  };

  struct AURION_API WindowRect : WindowResolution
  {
    // Signed, as monitors can sit left of/above the primary one
    i32 x = 0;
    i32 y = 0;
  };

  struct AURION_API WindowDescription
  {
    std::string_view title;
    WindowRect rect; // Used for windowed mode. Fullscreen opens at the display's resolution.
    u16 refresh_rate = 0;
    Flags<WindowProperty> properties;
  };

  struct AURION_API IWindow
  {
    virtual ~IWindow() = default;

    virtual void* GetNativeHandle() = 0;

    virtual void PollEvents(bool swap_buffers) = 0;

    virtual bool IsOpen() = 0;

    virtual void Open(const WindowDescription& desc) = 0;
    virtual void Close() = 0;

    // Toggle one or more property states
    virtual void Toggle(const Flags<WindowProperty>& properties) = 0;
    virtual void Enable(const Flags<WindowProperty>& properties) = 0;
    virtual void Disable(const Flags<WindowProperty>& properties) = 0;

    // Check to see whether a specific property is enabled
    virtual bool IsEnabled(const WindowProperty& property) = 0;

    // Update the window's title
    virtual void SetTitle(std::string_view title) = 0;

    // Modify the window position
    virtual void SetPosition(i32 x, i32 y) = 0;
    virtual void SetPositionRelative(i32 x, i32 y) = 0;


    // Set the window size
    virtual void Resize(u16 width, u16 height) = 0;

    // Update the width, height, and position all at once
    virtual void SetRect(const WindowRect& rect) = 0;

    // Change the display mode. Only applies while fullscreen.
    virtual void SetResolution(const WindowResolution& resolution) = 0;
    virtual void SetRefreshRate(const u16& refresh_rate) = 0;

    virtual WindowRect GetRect() = 0;

    // The display's actual mode, which may differ from what was requested.
    //  Both are zero if the window is closed.
    virtual WindowResolution GetWindowResolution() = 0;
    virtual u16 GetRefreshRate() = 0;
  };
}
