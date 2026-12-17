module;

#include <Aurion/Export.h>
#include <GLFW/glfw3.h>
#include <string_view>

export module Aurion.GLFW:Window;

import Aurion.Types;
import Aurion.Window;
import Aurion.Utility;

export namespace Aurion
{
	class AURION_API GLFW_Window : public IWindow
	{
	public:
		GLFW_Window();
		explicit GLFW_Window(const WindowDescription& desc);
		~GLFW_Window() override;

		// Copying would leave two windows owning the same native handle
		GLFW_Window(const GLFW_Window&) = delete;
		GLFW_Window& operator=(const GLFW_Window&) = delete;

		void* GetNativeHandle() override;

		void PollEvents(bool swap_buffers) override;

		bool IsOpen() override;

		void Open(const WindowDescription& desc) override;
		void Close() override;

		void Toggle(const Flags<WindowProperty>& properties) override;
		void Disable(const Flags<WindowProperty>& properties) override;
		void Enable(const Flags<WindowProperty>& properties) override;

		bool IsEnabled(const WindowProperty& property) override;

		void SetTitle(std::string_view title) override;

		void SetRect(const WindowRect& rect) override;

		void Resize(u16 width, u16 height) override;

		void SetPosition(i32 x, i32 y) override;
		void SetPositionRelative(i32 x, i32 y) override;

		void SetResolution(const WindowResolution& resolution) override;
		void SetRefreshRate(const u16& refresh_rate) override;

		WindowRect GetRect() override;
		u16 GetRefreshRate() override;
		WindowResolution GetWindowResolution() override;

	private:
		void OnPropertiesChanged(const Flags<WindowProperty>& changes);
		void OnWindowModeChanged(const Flags<WindowProperty>& requested);

		// The monitor a fullscreen window is using, or the one a windowed window overlaps the most.
		//  Always looked up, as stored monitors become invalid once disconnected.
		GLFWmonitor* GetActiveMonitor(GLFWwindow* window);

		// Reads the native window's current state, which the user or window system may have changed
		void SyncState();

	protected:
		GLFWwindow* m_native_handle;
		WindowRect m_rect;
		WindowRect m_rect_cached;
		WindowResolution m_resolution; // Requested for exclusive fullscreen, 0 if native
		u16 m_refresh_rate; // Requested for fullscreen, 0 if unspecified
		Flags<WindowProperty> m_properties;
	};
}