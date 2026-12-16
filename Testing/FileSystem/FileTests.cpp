#include <gtest/gtest.h>

#include <Aurion/Platform.h>

#if defined(AURION_PLATFORM_LINUX)

#include <fcntl.h>
#include <cstdio>
#include <string_view>

import Aurion.Types;
import Aurion.FileSystem;

using namespace Aurion;
using namespace Aurion::FileSystem;

// NOTE: These tests only use the Aurion.FileSystem API. Files are created through
//  File::Open with O_CREAT and cleaned up through File::Remove.

// ----- Construction --------------------------------------------------------

TEST(FileTest, DefaultConstructedIsEmpty)
{
  File file;

  EXPECT_FALSE(file.Exists());
  EXPECT_FALSE(file.IsOpen());
  EXPECT_TRUE(file.Path().empty());
  EXPECT_TRUE(file.Filename().empty());
}

TEST(FileTest, PathReturnsFullPath)
{
  File file(Entry{ .full_path = "/tmp/aurion_fs_path.txt" });

  EXPECT_EQ(file.Path(), "/tmp/aurion_fs_path.txt");
}

TEST(FileTest, FilenameExcludesDirectory)
{
  File file(Entry{ .full_path = "/tmp/aurion_fs_name.txt" });

  EXPECT_EQ(file.Filename(), "aurion_fs_name.txt");
}

TEST(FileTest, FilenameWithoutDirectoryIsWholePath)
{
  File file(Entry{ .full_path = "aurion_fs_name.txt" });

  EXPECT_EQ(file.Filename(), "aurion_fs_name.txt");
}

// ----- Exists / Open / Close -----------------------------------------------

TEST(FileTest, MissingFileDoesNotExist)
{
  File file(Entry{ .full_path = "/tmp/aurion_fs_missing.txt" });

  EXPECT_FALSE(file.Exists());
}

TEST(FileTest, OpenMissingFileWithoutCreateFails)
{
  File file(Entry{ .full_path = "/tmp/aurion_fs_missing.txt" });

  EXPECT_FALSE(file.Open({ .flags = O_RDONLY }));
  EXPECT_FALSE(file.IsOpen());
}

TEST(FileTest, OpenWithCreateCreatesFile)
{
  File file(Entry{ .full_path = "/tmp/aurion_fs_create.txt" });

  ASSERT_TRUE(file.Open({ .flags = O_CREAT | O_TRUNC | O_RDWR, .access = 0644 }));
  EXPECT_TRUE(file.IsOpen());
  EXPECT_TRUE(file.Exists());

  file.Close();
  EXPECT_TRUE(file.Remove());
}

TEST(FileTest, OpenTwiceFails)
{
  File file(Entry{ .full_path = "/tmp/aurion_fs_open_twice.txt" });

  ASSERT_TRUE(file.Open({ .flags = O_CREAT | O_TRUNC | O_RDWR, .access = 0644 }));
  EXPECT_FALSE(file.Open({ .flags = O_RDWR }));
  EXPECT_TRUE(file.IsOpen());

  file.Close();
  EXPECT_TRUE(file.Remove());
}

TEST(FileTest, CloseResetsOpenState)
{
  File file(Entry{ .full_path = "/tmp/aurion_fs_close.txt" });

  ASSERT_TRUE(file.Open({ .flags = O_CREAT | O_TRUNC | O_RDWR, .access = 0644 }));
  file.Close();

  EXPECT_FALSE(file.IsOpen());
  EXPECT_TRUE(file.Exists());

  // Reopening after close must work
  EXPECT_TRUE(file.Open({ .flags = O_RDONLY }));

  file.Close();
  EXPECT_TRUE(file.Remove());
}

TEST(FileTest, CloseUnopenedFileIsNoOp)
{
  File file(Entry{ .full_path = "/tmp/aurion_fs_missing.txt" });

  file.Close();

  EXPECT_FALSE(file.IsOpen());
}

// ----- Read / Write --------------------------------------------------------

TEST(FileTest, ReadAndWriteRequireOpenFile)
{
  File file(Entry{ .full_path = "/tmp/aurion_fs_missing.txt" });
  u8 buffer[4] = { 1, 2, 3, 4 };

  EXPECT_FALSE(file.Write(buffer, sizeof(buffer)));
  EXPECT_FALSE(file.Read(buffer, sizeof(buffer)));
}

TEST(FileTest, WriteThenReadRoundTrip)
{
  File file(Entry{ .full_path = "/tmp/aurion_fs_roundtrip.txt" });
  const u8 written[] = { 'A', 'u', 'r', 'i', 'o', 'n', 0, 255 };
  u8 read[sizeof(written)] = {};

  ASSERT_TRUE(file.Open({ .flags = O_CREAT | O_TRUNC | O_RDWR, .access = 0644 }));
  EXPECT_TRUE(file.Write(written, sizeof(written)));
  EXPECT_EQ(file.Seek(0, SEEK_SET), 0u);
  EXPECT_TRUE(file.Read(read, sizeof(read)));

  for (size_t i = 0; i < sizeof(written); ++i)
    EXPECT_EQ(read[i], written[i]) << "at index " << i;

  file.Close();
  EXPECT_TRUE(file.Remove());
}

TEST(FileTest, WritePersistsAcrossReopen)
{
  File file(Entry{ .full_path = "/tmp/aurion_fs_persist.txt" });
  const u8 written[] = { 10, 20, 30 };
  u8 read[sizeof(written)] = {};

  ASSERT_TRUE(file.Open({ .flags = O_CREAT | O_TRUNC | O_WRONLY, .access = 0644 }));
  EXPECT_TRUE(file.Write(written, sizeof(written)));
  file.Close();

  File reopened(Entry{ .full_path = "/tmp/aurion_fs_persist.txt" });
  ASSERT_TRUE(reopened.Open({ .flags = O_RDONLY }));
  EXPECT_TRUE(reopened.Read(read, sizeof(read)));
  reopened.Close();

  EXPECT_EQ(read[0], 10);
  EXPECT_EQ(read[1], 20);
  EXPECT_EQ(read[2], 30);

  EXPECT_TRUE(reopened.Remove());
}

TEST(FileTest, WriteToReadOnlyFileFails)
{
  File file(Entry{ .full_path = "/tmp/aurion_fs_readonly.txt" });
  const u8 data[] = { 1 };

  ASSERT_TRUE(file.Open({ .flags = O_CREAT | O_TRUNC | O_RDONLY, .access = 0644 }));
  EXPECT_FALSE(file.Write(data, sizeof(data)));

  file.Close();
  EXPECT_TRUE(file.Remove());
}

// ----- Seek / Tell ---------------------------------------------------------

TEST(FileTest, SeekAndTellRequireOpenFile)
{
  File file(Entry{ .full_path = "/tmp/aurion_fs_missing.txt" });

  EXPECT_EQ(file.Seek(0, SEEK_SET), static_cast<u64>(-1));
  EXPECT_EQ(file.Tell(), static_cast<u64>(-1));
}

TEST(FileTest, SeekAndTellTrackPosition)
{
  File file(Entry{ .full_path = "/tmp/aurion_fs_seek.txt" });
  const u8 data[] = { 0, 1, 2, 3, 4, 5, 6, 7, 8, 9 };

  ASSERT_TRUE(file.Open({ .flags = O_CREAT | O_TRUNC | O_RDWR, .access = 0644 }));
  EXPECT_EQ(file.Tell(), 0u);

  EXPECT_TRUE(file.Write(data, sizeof(data)));
  EXPECT_EQ(file.Tell(), sizeof(data));

  EXPECT_EQ(file.Seek(3, SEEK_SET), 3u);
  EXPECT_EQ(file.Tell(), 3u);

  EXPECT_EQ(file.Seek(2, SEEK_CUR), 5u);
  EXPECT_EQ(file.Seek(-1, SEEK_END), sizeof(data) - 1);

  u8 last = 0;
  EXPECT_TRUE(file.Read(&last, 1));
  EXPECT_EQ(last, 9);
  EXPECT_EQ(file.Tell(), sizeof(data));

  file.Close();
  EXPECT_TRUE(file.Remove());
}

// ----- Info ----------------------------------------------------------------

TEST(FileTest, InfoReportsSize)
{
  File file(Entry{ .full_path = "/tmp/aurion_fs_info.txt" });
  const u8 data[] = { 1, 2, 3, 4, 5 };

  ASSERT_TRUE(file.Open({ .flags = O_CREAT | O_TRUNC | O_RDWR, .access = 0644 }));
  EXPECT_TRUE(file.Write(data, sizeof(data)));
  file.Close();

  const Metadata& info = file.Info();
  EXPECT_EQ(info.size, sizeof(data));
  EXPECT_GT(info.modified_at, 0u);
  EXPECT_GT(info.accessed_at, 0u);

  EXPECT_TRUE(file.Remove());
}

TEST(FileTest, InfoReflectsLaterWrites)
{
  File file(Entry{ .full_path = "/tmp/aurion_fs_info_stale.txt" });
  const u8 data[] = { 1, 2, 3, 4, 5 };

  ASSERT_TRUE(file.Open({ .flags = O_CREAT | O_TRUNC | O_RDWR, .access = 0644 }));
  EXPECT_EQ(file.Info().size, 0u);

  EXPECT_TRUE(file.Write(data, sizeof(data)));
  file.Close();

  EXPECT_EQ(file.Info().size, sizeof(data));

  EXPECT_TRUE(file.Remove());
}

TEST(FileTest, InfoOnMissingFileIsZeroed)
{
  File file(Entry{ .full_path = "/tmp/aurion_fs_missing.txt" });

  const Metadata& info = file.Info();
  EXPECT_EQ(info.size, 0u);
  EXPECT_EQ(info.modified_at, 0u);
  EXPECT_EQ(info.accessed_at, 0u);
}

// ----- Copy ----------------------------------------------------------------

TEST(FileTest, CopyOfClosedFileIsClosed)
{
  File file(Entry{ .full_path = "/tmp/aurion_fs_copy_closed.txt" });
  File copy(file);

  EXPECT_EQ(copy.Path(), file.Path());
  EXPECT_FALSE(copy.IsOpen());
}

TEST(FileTest, CopyOfOpenFileOwnsItsOwnHandle)
{
  File file(Entry{ .full_path = "/tmp/aurion_fs_copy_open.txt" });
  const u8 data[] = { 7, 8, 9 };

  ASSERT_TRUE(file.Open({ .flags = O_CREAT | O_TRUNC | O_RDWR, .access = 0644 }));
  EXPECT_TRUE(file.Write(data, sizeof(data)));

  {
    File copy(file);
    EXPECT_TRUE(copy.IsOpen());
    EXPECT_EQ(copy.Path(), file.Path());

    // Duplicated handles share a position
    EXPECT_EQ(copy.Tell(), sizeof(data));

    // Closing the original must leave the copy usable
    file.Close();
    EXPECT_FALSE(file.IsOpen());
    EXPECT_TRUE(copy.IsOpen());

    u8 read[sizeof(data)] = {};
    EXPECT_EQ(copy.Seek(0, SEEK_SET), 0u);
    EXPECT_TRUE(copy.Read(read, sizeof(read)));
    EXPECT_EQ(read[0], 7);
    EXPECT_EQ(read[1], 8);
    EXPECT_EQ(read[2], 9);
  }

  EXPECT_TRUE(file.Remove());
}

TEST(FileTest, CopyOutlivesOriginal)
{
  File copy;
  const u8 data[] = { 42 };

  {
    File file(Entry{ .full_path = "/tmp/aurion_fs_copy_outlive.txt" });
    ASSERT_TRUE(file.Open({ .flags = O_CREAT | O_TRUNC | O_RDWR, .access = 0644 }));
    copy = file;
  }

  // The original closed its own handle on destruction; the copy's must still work
  ASSERT_TRUE(copy.IsOpen());
  EXPECT_TRUE(copy.Write(data, sizeof(data)));
  EXPECT_EQ(copy.Info().size, sizeof(data));

  copy.Close();
  EXPECT_TRUE(copy.Remove());
}

TEST(FileTest, CopyAssignmentReplacesOpenHandle)
{
  File first(Entry{ .full_path = "/tmp/aurion_fs_copy_assign_a.txt" });
  File second(Entry{ .full_path = "/tmp/aurion_fs_copy_assign_b.txt" });

  ASSERT_TRUE(first.Open({ .flags = O_CREAT | O_TRUNC | O_RDWR, .access = 0644 }));
  ASSERT_TRUE(second.Open({ .flags = O_CREAT | O_TRUNC | O_RDWR, .access = 0644 }));

  second = first;
  EXPECT_EQ(second.Path(), "/tmp/aurion_fs_copy_assign_a.txt");
  EXPECT_TRUE(second.IsOpen());
  EXPECT_TRUE(first.IsOpen());

  first.Close();
  second.Close();
  EXPECT_TRUE(first.Remove());

  File leftover(Entry{ .full_path = "/tmp/aurion_fs_copy_assign_b.txt" });
  EXPECT_TRUE(leftover.Remove());
}

TEST(FileTest, SelfAssignmentKeepsHandle)
{
  File file(Entry{ .full_path = "/tmp/aurion_fs_copy_self.txt" });
  ASSERT_TRUE(file.Open({ .flags = O_CREAT | O_TRUNC | O_RDWR, .access = 0644 }));

  File& alias = file;
  file = alias;

  EXPECT_TRUE(file.IsOpen());
  EXPECT_EQ(file.Tell(), 0u);

  file.Close();
  EXPECT_TRUE(file.Remove());
}

// ----- Remove --------------------------------------------------------------

TEST(FileTest, RemoveDeletesFile)
{
  File file(Entry{ .full_path = "/tmp/aurion_fs_remove.txt" });

  ASSERT_TRUE(file.Open({ .flags = O_CREAT | O_TRUNC | O_RDWR, .access = 0644 }));
  file.Close();
  ASSERT_TRUE(file.Exists());

  EXPECT_TRUE(file.Remove());
  EXPECT_FALSE(file.Exists());
}

TEST(FileTest, RemoveMissingFileFails)
{
  File file(Entry{ .full_path = "/tmp/aurion_fs_missing.txt" });

  EXPECT_FALSE(file.Remove());
}

#endif
