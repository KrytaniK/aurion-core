module;

#include <Aurion/Platform.h>

#include <string>

#if defined(AURION_PLATFORM_LINUX)
#include <unistd.h>
#include <sys/stat.h>
#include <sys/fcntl.h>
#include <cstring>
#include <cerrno>
#elif defined(AURION_PLATFORM_WINDOWS)
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#endif

module Aurion.FileSystem;

import Aurion.Log;

namespace Aurion::FileSystem
{
  File::File()
    : m_entry({}), m_metadata({})
  {
  }

  File::File(const Entry& entry)
    : m_entry(entry)
  {

  }

  File::File(const File& other)
    : m_entry({ .full_path = other.m_entry.full_path }), m_metadata(other.m_metadata)
  {
    if (other.m_entry.handle == k_invalid_handle)
      return;

#if defined(AURION_PLATFORM_LINUX)
    m_entry.handle = dup(other.m_entry.handle);
    if (m_entry.handle == k_invalid_handle)
      Aurion::Log<LogLevel::Error>("[Filesystem] Failed to duplicate handle ({}): {}", m_entry.full_path, strerror(errno));
#elif defined(AURION_PLATFORM_WINDOWS)
    HANDLE process = GetCurrentProcess();
    if (DuplicateHandle(process, other.m_entry.handle, process, &m_entry.handle, 0, FALSE, DUPLICATE_SAME_ACCESS) == FALSE)
    {
      m_entry.handle = k_invalid_handle;
      Aurion::Log<LogLevel::Error>("[Filesystem] Failed to duplicate handle ({}): {}", m_entry.full_path, GetLastError());
    }
#endif
  }

  File& File::operator=(const File& other)
  {
    if (this == &other)
      return *this;

    // Release the handle this file currently owns before taking a duplicate of the other's
    Close();

    m_entry.full_path = other.m_entry.full_path;
    m_metadata = other.m_metadata;

    if (other.m_entry.handle == k_invalid_handle)
      return *this;

#if defined(AURION_PLATFORM_LINUX)
    m_entry.handle = dup(other.m_entry.handle);
    if (m_entry.handle == k_invalid_handle)
      Aurion::Log<LogLevel::Error>("[Filesystem] Failed to duplicate handle ({}): {}", m_entry.full_path, strerror(errno));
#elif defined(AURION_PLATFORM_WINDOWS)
    HANDLE process = GetCurrentProcess();
    if (DuplicateHandle(process, other.m_entry.handle, process, &m_entry.handle, 0, FALSE, DUPLICATE_SAME_ACCESS) == FALSE)
    {
      m_entry.handle = k_invalid_handle;
      Aurion::Log<LogLevel::Error>("[Filesystem] Failed to duplicate handle ({}): {}", m_entry.full_path, GetLastError());
    }
#endif

    return *this;
  }

  File::~File()
  {
    if (!IsOpen())
      return;

    Close();
  }

  bool File::Exists()
  {
    if (m_entry.full_path.empty())
      return false;

#if defined(AURION_PLATFORM_LINUX)
    return access(m_entry.full_path.c_str(), F_OK) == 0;
#elif defined(AURION_PLATFORM_WINDOWS)
    return GetFileAttributesA(m_entry.full_path.c_str()) != INVALID_FILE_ATTRIBUTES;
#else
    return false;
#endif
  }

  bool File::IsOpen()
  {
    return m_entry.handle != k_invalid_handle;
  }

  const Metadata& File::Info()
  {
    // Always re-fetch, so the result reflects any writes made since the last call
    m_metadata = {};

    auto path = m_entry.full_path.c_str();

#if defined(AURION_PLATFORM_LINUX)
    struct stat info{};
    if (stat(path, &info) == 0)
    {
      m_metadata.size = info.st_size;
      m_metadata.accessed_at = info.st_atime;
      m_metadata.modified_at = info.st_mtime;
    }
#elif defined(AURION_PLATFORM_WINDOWS)
    WIN32_FILE_ATTRIBUTE_DATA info{};
    if (GetFileAttributesExA(path, GetFileExInfoStandard, &info))
    {
      // FILETIME counts 100ns intervals since 1601; convert to seconds since the Unix epoch to match Linux
      constexpr u64 k_epoch_offset = 116444736000000000ull;
      constexpr u64 k_intervals_per_second = 10000000ull;
      u64 accessed = (static_cast<u64>(info.ftLastAccessTime.dwHighDateTime) << 32) | info.ftLastAccessTime.dwLowDateTime;
      u64 modified = (static_cast<u64>(info.ftLastWriteTime.dwHighDateTime) << 32) | info.ftLastWriteTime.dwLowDateTime;

      m_metadata.size = (static_cast<u64>(info.nFileSizeHigh) << 32) | info.nFileSizeLow;
      m_metadata.accessed_at = (accessed - k_epoch_offset) / k_intervals_per_second;
      m_metadata.modified_at = (modified - k_epoch_offset) / k_intervals_per_second;
    }
#endif
    else
      Aurion::Log<LogLevel::Error>("[Filesystem] Failed to get attributes for: {}", path);

    return m_metadata;
  }

  std::string_view File::Path()
  {
    return m_entry.full_path;
  }

  std::string_view File::Filename()
  {
    // Walk backward from the last character until
    //  a slash is found
    size_t length = m_entry.full_path.length();
    size_t fn_start = length;
    const char* begin = m_entry.full_path.c_str();
    for (; fn_start > 0; --fn_start)
      if (begin[fn_start] == '/' || begin[fn_start] == '\\')
        break;

    // The filename starts after the separator, not on it
    if (begin[fn_start] == '/' || begin[fn_start] == '\\')
      ++fn_start;

    return std::string_view(begin + fn_start, length - fn_start);
  }

  bool File::Open(const Access& params)
  {
    if (IsOpen())
      return false;

    auto path = m_entry.full_path.c_str();

#if defined(AURION_PLATFORM_LINUX)
    m_entry.handle = open(path, static_cast<int>(params.flags), static_cast<int>(params.access));
#elif defined(AURION_PLATFORM_WINDOWS)
    m_entry.handle = CreateFileA(
            path,
            params.dwAccess,
            params.dwShareMode,
            params.lpSecurityAttr,
            params.dwCreateDisposition,
            params.dwFlagsAndAttr,
            params.hTemplateFile
        );
#endif

    if (m_entry.handle == k_invalid_handle)
    {
      Aurion::Log<LogLevel::Error>("[Filesystem] Cannot open file: {}", path);
      return false;
    }

    return true;
  }

  void File::Close()
  {
    if (m_entry.handle == k_invalid_handle)
      return;

#if defined(AURION_PLATFORM_LINUX)
    if (close(m_entry.handle) != 0)
      Aurion::Log<LogLevel::Error>("[Filesystem] Failed to close file ({}): {}", m_entry.full_path, strerror(errno));
#elif defined(AURION_PLATFORM_WINDOWS)
    if (!CloseHandle(m_entry.handle))
      Aurion::Log<LogLevel::Error>("[Filesystem] Failed to close file ({}): {}", m_entry.full_path, GetLastError());
#endif

    m_entry.handle = k_invalid_handle;
  }

  bool File::Remove()
  {
    auto path = m_entry.full_path.c_str();

#if defined(AURION_PLATFORM_LINUX)
    if (unlink(path) != 0)
    {
      Aurion::Log<LogLevel::Error>("[Filesystem] Failed to remove file ({}): {}", path, strerror(errno));
#elif defined(AURION_PLATFORM_WINDOWS)
    if (DeleteFileA(path) == FALSE)
    {
      Aurion::Log<LogLevel::Error>("[Filesystem] Failed to remove file ({}): Error Code {}", path, GetLastError());
#endif
      return false;
    }

    return true;
  }

  bool File::Read(u8* buffer, size_t size)
  {
    if (!IsOpen() || !Exists())
      return false;

#if defined(AURION_PLATFORM_LINUX)
    if (read(m_entry.handle, buffer, size) < 0)
    {
      Aurion::Log<LogLevel::Error>("[Filesystem] Failed to read from file ({}): {}", m_entry.full_path, strerror(errno));
      return false;
    }
#elif defined(AURION_PLATFORM_WINDOWS)
    DWORD bytesRead{};
    if (ReadFile(m_entry.handle, buffer, static_cast<DWORD>(size), &bytesRead, nullptr) == FALSE)
    {
      Aurion::Log<LogLevel::Error>("[Filesystem] Failed to read from file ({}): {}", m_entry.full_path, GetLastError());
      return false;
    }
#endif

    return true;
  }

  bool File::Write(const u8* buffer, size_t size)
  {
    if (!IsOpen() || !Exists())
      return false;

#if defined(AURION_PLATFORM_LINUX)
    // write() may accept fewer bytes than requested, so keep going until everything is written
    size_t total = 0;
    while (total < size)
    {
      ssize_t written = write(m_entry.handle, buffer + total, size - total);
      if (written < 0)
      {
        if (errno == EINTR)
          continue;

        Aurion::Log<LogLevel::Error>("[Filesystem] Failed to write to file ({}): {}", m_entry.full_path, strerror(errno));
        return false;
      }
      total += static_cast<size_t>(written);
    }
#elif defined(AURION_PLATFORM_WINDOWS)
    DWORD bytesWritten{};
    if (WriteFile(m_entry.handle, buffer, static_cast<DWORD>(size), &bytesWritten, nullptr) == FALSE || bytesWritten != size)
    {
      Aurion::Log<LogLevel::Error>("[Filesystem] Failed to write to file ({}): {}", m_entry.full_path, GetLastError());
      return false;
    }
#endif

    return true;
  }

  u64 File::Seek(i64 offset, int whence)
  {
    if (!IsOpen() || !Exists())
      return static_cast<u64>(-1);

#if defined(AURION_PLATFORM_LINUX)
    return lseek(m_entry.handle, offset, whence);
#elif defined(AURION_PLATFORM_WINDOWS)
    LARGE_INTEGER li{};
    LARGE_INTEGER pos{};
    li.QuadPart = offset;
    if (SetFilePointerEx(m_entry.handle, li, &pos, whence) == FALSE)
      return static_cast<u64>(-1);
    return static_cast<u64>(pos.QuadPart);
#endif
  }

  u64 File::Tell()
  {
    if (!IsOpen() || !Exists())
      return static_cast<u64>(-1);

#if defined(AURION_PLATFORM_LINUX)
    return lseek(m_entry.handle, 0l, SEEK_CUR);
#elif defined(AURION_PLATFORM_WINDOWS)
    LARGE_INTEGER zero{};
    LARGE_INTEGER pos{};
    if (SetFilePointerEx(m_entry.handle, zero, &pos, FILE_CURRENT) == FALSE)
      return static_cast<u64>(-1);
    return static_cast<u64>(pos.QuadPart);
#endif
  }
}
