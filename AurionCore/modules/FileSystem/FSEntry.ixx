module;

#include <Aurion/Export.h>

#include <string>

#ifdef AURION_PLATFORM_WINDOWS
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#endif

export module Aurion.FileSystem:Entry;

import Aurion.Types;

export namespace Aurion::FileSystem
{
#ifdef AURION_PLATFORM_WINDOWS
  typedef void* Handle;
  // INVALID_HANDLE_VALUE is a pointer cast, so it cannot be constexpr
  inline const Handle k_invalid_handle = INVALID_HANDLE_VALUE;
#else
  typedef int Handle;
  constexpr int k_invalid_handle = -1;
#endif

  // Basic information about an entry in the OS filesystem
  struct AURION_API Metadata {
    u64 size = 0;
    u64 modified_at = 0;
    u64 accessed_at = 0;
  };

  // Filesystem entries are simply an OS handle with a pathname
  struct AURION_API Entry
  {
    Handle handle = k_invalid_handle;
    std::string full_path = {};
  };
}