module;

#include <Aurion/Export.h>

#include <string>

#ifdef AURION_PLATFORM_WINDOWS
#include <windows.h>
#endif

export module Aurion.FileSystem:File;

import Aurion.Types;
import Aurion.Memory;

import :Entry;

export namespace Aurion::FileSystem
{
  // Defines how a specific entry in the filesystem should be accessed
  struct AURION_API Access
  {
#ifdef AURION_PLATFORM_WINDOWS
    DWORD dwAccess;
    DWORD dwShareMode;
    LPSECURITY_ATTRIBUTES lpSecurityAttr;
    DWORD dwCreateDisposition;
    DWORD dwFlagsAndAttr;
    HANDLE hTemplateFile;
#elifdef AURION_PLATFORM_LINUX
    int flags = 0;
    int access = 0;
#endif
  };

  // Files wrap entries, and include some simple metadata
  class AURION_API File
  {
  public:
    explicit File(const Entry& entry);
    File();
    ~File();

    // A File owns its OS handle and closes it on destruction, so copies duplicate the handle.
    //  Note: duplicated handles share the same file position.
    File(const File& other);
    File& operator=(const File& other);

    // Does this entry exist in the OS filesystem
    bool Exists();

    // Check if this file has been opened already
    //  Note: this does NOT validate across instances.
    //  It's possible that the file is open elsewhere.
    bool IsOpen();

    // Get basic information about this entry
    const Metadata& Info();

    std::string_view Path();

    std::string_view Filename();

    // Open an entry with specific access parameters
    bool Open(const Access& params);

    // Close this entry, if it was open
    void Close();

    // Remove this file from the operating system
    bool Remove();

    bool Read(u8* buffer, size_t size);
    bool Write(const u8* buffer, size_t size);

    u64 Seek(i64 offset, int whence);
    u64 Tell();

  protected:
    Entry m_entry;
    Metadata m_metadata;
  };
  static_assert(sizeof(File) <= 64);

  // Directories are files, differing only in their function, not their shape
  class AURION_API Directory : public File
  {
  public:
    explicit Directory(const Entry& entry);
    Directory() = default;
    ~Directory() = default;

    // Open this directory with specific access parameters. Creation flags
    //  (O_CREAT / CREATE_NEW, OPEN_ALWAYS, CREATE_ALWAYS) create the directory first.
    //  On Linux, 'access' is used as the new directory's mode.
    bool Open(const Access& params);

    // List all of the entries that exist within this directory
    Vector<Entry> List();
    size_t EntryCount();

    // Remove this directory from the operating system
    bool Remove();

    // Remove an entry from within this directory
    bool Remove(std::string_view filename);

    // Remove all child entries from the operating system
    bool Clear();
  };
  static_assert(sizeof(Directory) <= 64);
}