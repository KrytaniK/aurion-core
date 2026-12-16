module;

#include <Aurion/Platform.h>

#include <string>
#include <cstring>
#include <cerrno>

#if defined(AURION_PLATFORM_LINUX)
#include <sys/stat.h>
#include <unistd.h>
#include <dirent.h>
#include <fcntl.h>
#elif defined(AURION_PLATFORM_WINDOWS)
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#endif

module Aurion.FileSystem;

import Aurion.Log;

namespace Aurion::FileSystem
{
  Directory::Directory(const Entry& entry)
    : File(entry)
  {}

  bool Directory::Open(const Access& params)
  {
    if (IsOpen() || m_entry.full_path.empty())
      return false;

    auto path = m_entry.full_path.c_str();
    Access dir_params = params;

    // open()/CreateFile() cannot create directories, so create it here first,
    //  then open the existing directory
#if defined(AURION_PLATFORM_LINUX)
    if (params.flags & O_CREAT)
    {
      if (mkdir(path, static_cast<mode_t>(params.access)) != 0)
      {
        // Without O_EXCL, an existing directory is fine to open
        if (errno != EEXIST || (params.flags & O_EXCL))
        {
          Aurion::Log<LogLevel::Error>("[Filesystem] Failed to create directory ({}): {}", m_entry.full_path, strerror(errno));
          return false;
        }
      }
    }

    // O_CREAT/O_EXCL/O_TRUNC only apply to regular files; directories must be opened read-only
    dir_params.flags &= ~(O_CREAT | O_EXCL | O_TRUNC | O_WRONLY | O_RDWR);
    dir_params.flags |= O_RDONLY | O_DIRECTORY;
#elif defined(AURION_PLATFORM_WINDOWS)
    DWORD disposition = params.dwCreateDisposition;
    if (disposition == CREATE_NEW || disposition == CREATE_ALWAYS || disposition == OPEN_ALWAYS)
    {
      if (CreateDirectoryA(path, params.lpSecurityAttr) == FALSE)
      {
        // Only CREATE_NEW requires that the directory did not already exist
        if (GetLastError() != ERROR_ALREADY_EXISTS || disposition == CREATE_NEW)
        {
          Aurion::Log<LogLevel::Error>("[Filesystem] Failed to create directory ({}): {}", m_entry.full_path, GetLastError());
          return false;
        }
      }
    }

    // Directory handles must be opened as existing, with backup semantics
    dir_params.dwCreateDisposition = OPEN_EXISTING;
    dir_params.dwFlagsAndAttr |= FILE_FLAG_BACKUP_SEMANTICS;
#endif

    return File::Open(dir_params);
  }

  Vector<Entry> Directory::List()
  {
    if (!Exists())
      return Vector<Entry>(0);

    Vector<Entry> entries;

    // Children are joined to this path with a single separator
    std::string prefix = m_entry.full_path;
    if (prefix.back() != '/' && prefix.back() != '\\')
      prefix += '/';

#if defined(AURION_PLATFORM_LINUX)
    // fdopendir takes ownership of the descriptor it is given, so hand it a duplicate
    //  and leave this directory's own handle untouched
    DIR* dir = nullptr;
    if (IsOpen())
    {
      int fd = dup(m_entry.handle);
      dir = fdopendir(fd);
      if (!dir && fd >= 0)
        close(fd);
    }
    else
      dir = opendir(m_entry.full_path.c_str());

    if (!dir)
    {
      Aurion::Log<LogLevel::Error>("[Filesystem] Failed to open directory ({}): {}", m_entry.full_path, strerror(errno));
      return entries;
    }

    // A duplicated descriptor shares its position with the original, so start from the top
    rewinddir(dir);
    while (struct dirent* entry = readdir(dir))
    {
      char* name = entry->d_name;

      // Skip '.' and '..'
      if ((name[0] == '.' && name[1] == '\0') || (name[0] == '.' && name[1] == '.' && name[2] == '\0'))
        continue;

      // Generate an entry for each child file/directory
      entries.EmplaceBack(Entry{ .full_path = prefix + name });
    }

#elif defined(AURION_PLATFORM_WINDOWS)
    HANDLE entry = INVALID_HANDLE_VALUE;
    WIN32_FIND_DATAA efData{};

    char search_path[MAX_PATH];
    strcpy_s(search_path, MAX_PATH, m_entry.full_path.c_str());
    strcat_s(search_path, MAX_PATH, "\\*");

    entry = FindFirstFileA(search_path, &efData);
    if (entry == INVALID_HANDLE_VALUE)
    {
      Aurion::Log<LogLevel::Error>("[Filesystem] FindFirstFile failed for {}: {}", search_path, GetLastError());
      return entries;
    }

    do
    {
      auto name = efData.cFileName;

      // Skip '.' and '..'
      if ((name[0] == '.' && name[1] == '\0') || (name[0] == '.' && name[1] == '.' && name[2] == '\0'))
        continue;

      // Generate an entry for each child file/directory
      entries.EmplaceBack(Entry{ .full_path = prefix + name });
    } while (FindNextFileA(entry, &efData) != 0);
#endif

#if defined(AURION_PLATFORM_LINUX)
    closedir(dir);
#elif defined(AURION_PLATFORM_WINDOWS)
    FindClose(entry);
#endif

    return entries;
  }

  size_t Directory::EntryCount()
  {
    if (!Exists())
      return 0;

    size_t count = 0;
#if defined(AURION_PLATFORM_LINUX)
    // fdopendir takes ownership of the descriptor it is given, so hand it a duplicate
    //  and leave this directory's own handle untouched
    DIR* dir = nullptr;
    if (IsOpen())
    {
      int fd = dup(m_entry.handle);
      dir = fdopendir(fd);
      if (!dir && fd >= 0)
        close(fd);
    }
    else
      dir = opendir(m_entry.full_path.c_str());

    if (!dir)
    {
      Aurion::Log<LogLevel::Error>("[Filesystem] Failed to open directory ({}): {}", m_entry.full_path, strerror(errno));
      return 0;
    }

    // A duplicated descriptor shares its position with the original, so start from the top
    rewinddir(dir);
    while (struct dirent* entry = readdir(dir))
    {
      char* name = entry->d_name;

      // Skip '.' and '..'
      if ((name[0] == '.' && name[1] == '\0') || (name[0] == '.' && name[1] == '.' && name[2] == '\0'))
        continue;

      count++;
    }

    closedir(dir);

#elif defined(AURION_PLATFORM_WINDOWS)
    HANDLE entry = INVALID_HANDLE_VALUE;
    WIN32_FIND_DATAA efData{};

    char search_path[MAX_PATH];
    strcpy_s(search_path, MAX_PATH, m_entry.full_path.c_str());
    strcat_s(search_path, MAX_PATH, "\\*");

    entry = FindFirstFileA(search_path, &efData);
    if (entry == INVALID_HANDLE_VALUE)
    {
      Aurion::Log<LogLevel::Error>("[Filesystem] FindFirstFile failed for {}: {}", search_path, GetLastError());
      return 0;
    }

    do
    {
      auto name = efData.cFileName;

      // Skip '.' and '..'
      if ((name[0] == '.' && name[1] == '\0') || (name[0] == '.' && name[1] == '.' && name[2] == '\0'))
        continue;

      count++;
    } while (FindNextFileA(entry, &efData) != 0);

    FindClose(entry);
#endif

    return count;
  }

  bool Directory::Remove()
  {
    if (!Exists())
      return false;

    if (IsOpen())
      Close();

    auto path = m_entry.full_path.c_str();

    // Before deleting this directory, delete its contents first
    for (auto& entry : List())
    {
      // First, figure out if this is a directory or not
      auto child_path = entry.full_path.c_str();
      bool is_directory = false;
      // Symbolic links are never followed: the link itself is removed, not its target
#if defined(AURION_PLATFORM_LINUX)
      struct stat info{};
      if (lstat(child_path, &info) == 0)
        is_directory = S_ISDIR(info.st_mode);
#elif defined(AURION_PLATFORM_WINDOWS)
      WIN32_FILE_ATTRIBUTE_DATA info{};
      if (GetFileAttributesExA(child_path, GetFileExInfoStandard, &info))
        is_directory = (info.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) &&
                       !(info.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT);
#endif
      else
      {
        Aurion::Log<LogLevel::Error>("[Filesystem] Failed to get attributes for: {}", entry.full_path);
        continue;
      }

      // If it is a directory, walk the tree and delete all files.
      //  Otherwise, delete the file
      if (is_directory)
      {
        Directory dir(entry);
        dir.Remove();
      } else
      {
        File file(entry);
        file.Remove();
      }
    }

    // Then attempt to delete this directory
#if defined(AURION_PLATFORM_LINUX)
    if (rmdir(path) != 0)
    {
      Aurion::Log<LogLevel::Error>("[Filesystem] Failed to remove directory ({}): {}", m_entry.full_path, strerror(errno));
      return false;
    }
#elif defined(AURION_PLATFORM_WINDOWS)
    if (RemoveDirectoryA(path) == FALSE)
    {
      Aurion::Log<LogLevel::Error>("[Filesystem] Failed to remove directory ({}): {}", m_entry.full_path, GetLastError());
      return false;
    }
#endif
    return true;
  }

  bool Directory::Remove(std::string_view filename)
  {
    if (m_entry.full_path.empty() || filename.empty())
      return false;

    // Children are joined to this path with a single separator
    Entry entry = { .full_path = m_entry.full_path };
    if (entry.full_path.back() != '/' && entry.full_path.back() != '\\')
      entry.full_path += '/';
    entry.full_path += filename;

    // First, figure out if this is a directory or not
    auto child_path = entry.full_path.c_str();
    bool is_directory = false;

    // Symbolic links are never followed: the link itself is removed, not its target
#if defined(AURION_PLATFORM_LINUX)
    struct stat info{};
    if (lstat(child_path, &info) == 0)
      is_directory = S_ISDIR(info.st_mode);
#elif defined(AURION_PLATFORM_WINDOWS)
    WIN32_FILE_ATTRIBUTE_DATA info{};
    if (GetFileAttributesExA(child_path, GetFileExInfoStandard, &info))
      is_directory = (info.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) &&
                     !(info.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT);
#endif
    else
    {
      Aurion::Log<LogLevel::Error>("[Filesystem] Failed to get attributes for: {}", entry.full_path);
      return false;
    }

    // If it is a directory, walk the tree and delete relevant files.
    //  Otherwise, delete the file.
    if (is_directory)
    {
      Directory dir(entry);
      return dir.Remove();
    }

    File file(entry);
    return file.Remove();
  }

  bool Directory::Clear()
  {
    if (!Exists())
      return false;

    Vector<Entry> entries = List();

    // Remove(filename) expects a name relative to this directory, not a full path
    bool cleared = true;
    for (auto& entry : entries)
    {
      File child(entry);
      if (!Remove(child.Filename()))
        cleared = false;
    }

    return cleared;
  }
}
