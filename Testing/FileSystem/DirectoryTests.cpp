#include <gtest/gtest.h>

#include <Aurion/Platform.h>

#if defined(AURION_PLATFORM_LINUX)

#include <fcntl.h>

import Aurion.Types;
import Aurion.Memory;
import Aurion.FileSystem;

using namespace Aurion;
using namespace Aurion::FileSystem;

// NOTE: Some of these tests place their files directly in /tmp. Never call
//  Directory::Remove() or Directory::Clear() on /tmp: only on directories the
//  test created itself (Directory::Open with O_CREAT).

// ----- Construction --------------------------------------------------------

TEST(DirectoryTest, DefaultConstructedIsEmpty)
{
  Directory dir;

  EXPECT_FALSE(dir.Exists());
  EXPECT_FALSE(dir.IsOpen());
  EXPECT_EQ(dir.List().Size(), 0u);
  EXPECT_EQ(dir.EntryCount(), 0u);
}

TEST(DirectoryTest, ExistingDirectoryExists)
{
  Directory dir(Entry{ .full_path = "/tmp" });

  EXPECT_TRUE(dir.Exists());
}

// ----- List / EntryCount ---------------------------------------------------

TEST(DirectoryTest, ListMissingDirectoryIsEmpty)
{
  Directory dir(Entry{ .full_path = "/tmp/aurion_fs_missing_dir" });

  EXPECT_EQ(dir.List().Size(), 0u);
  EXPECT_EQ(dir.EntryCount(), 0u);
}

TEST(DirectoryTest, ListContainsCreatedFile)
{
  File file(Entry{ .full_path = "/tmp/aurion_fs_dir_list.txt" });
  ASSERT_TRUE(file.Open({ .flags = O_CREAT | O_TRUNC | O_RDWR, .access = 0644 }));
  file.Close();

  Directory dir(Entry{ .full_path = "/tmp" });

  bool found = false;
  for (auto& entry : dir.List())
  {
    EXPECT_EQ(entry.handle, k_invalid_handle);
    if (entry.full_path == "/tmp/aurion_fs_dir_list.txt")
      found = true;
  }
  EXPECT_TRUE(found);

  EXPECT_TRUE(file.Remove());
}

TEST(DirectoryTest, ListExcludesDotEntries)
{
  Directory dir(Entry{ .full_path = "/tmp" });

  for (auto& entry : dir.List())
  {
    EXPECT_NE(entry.full_path, "/tmp/.");
    EXPECT_NE(entry.full_path, "/tmp/..");
  }
}

TEST(DirectoryTest, ListIncludesTwoCharacterNameEndingInDot)
{
  // O_EXCL so a pre-existing file with this name is never touched
  File file(Entry{ .full_path = "/tmp/q." });
  ASSERT_TRUE(file.Open({ .flags = O_CREAT | O_EXCL | O_RDWR, .access = 0644 }));
  file.Close();

  Directory dir(Entry{ .full_path = "/tmp" });

  bool found = false;
  for (auto& entry : dir.List())
    if (entry.full_path == "/tmp/q.")
      found = true;
  EXPECT_TRUE(found);

  EXPECT_TRUE(file.Remove());
}

TEST(DirectoryTest, EntryCountMatchesList)
{
  File file(Entry{ .full_path = "/tmp/aurion_fs_dir_count.txt" });
  ASSERT_TRUE(file.Open({ .flags = O_CREAT | O_TRUNC | O_RDWR, .access = 0644 }));
  file.Close();

  Directory dir(Entry{ .full_path = "/tmp" });

  size_t count = dir.EntryCount();
  EXPECT_GT(count, 0u);
  EXPECT_EQ(count, dir.List().Size());

  EXPECT_TRUE(file.Remove());
}

TEST(DirectoryTest, ListIsRepeatableOnOpenDirectory)
{
  File file(Entry{ .full_path = "/tmp/aurion_fs_dir_repeat.txt" });
  ASSERT_TRUE(file.Open({ .flags = O_CREAT | O_TRUNC | O_RDWR, .access = 0644 }));
  file.Close();

  Directory dir(Entry{ .full_path = "/tmp" });
  ASSERT_TRUE(dir.Open({ .flags = O_RDONLY | O_DIRECTORY }));

  size_t first = dir.List().Size();
  size_t second = dir.List().Size();
  EXPECT_GT(first, 0u);
  EXPECT_EQ(first, second);
  EXPECT_EQ(dir.EntryCount(), first);

  // Listing must not take ownership of the handle
  EXPECT_TRUE(dir.IsOpen());
  dir.Close();

  EXPECT_TRUE(file.Remove());
}

TEST(DirectoryTest, ListOnRegularFileIsEmpty)
{
  File file(Entry{ .full_path = "/tmp/aurion_fs_dir_not_a_dir.txt" });
  ASSERT_TRUE(file.Open({ .flags = O_CREAT | O_TRUNC | O_RDWR, .access = 0644 }));
  file.Close();

  Directory dir(Entry{ .full_path = "/tmp/aurion_fs_dir_not_a_dir.txt" });

  EXPECT_EQ(dir.List().Size(), 0u);
  EXPECT_EQ(dir.EntryCount(), 0u);

  EXPECT_TRUE(file.Remove());
}

TEST(DirectoryTest, ListHandlesTrailingSeparator)
{
  File file(Entry{ .full_path = "/tmp/aurion_fs_dir_trailing.txt" });
  ASSERT_TRUE(file.Open({ .flags = O_CREAT | O_TRUNC | O_RDWR, .access = 0644 }));
  file.Close();

  Directory dir(Entry{ .full_path = "/tmp/" });

  bool found = false;
  for (auto& entry : dir.List())
    if (entry.full_path == "/tmp/aurion_fs_dir_trailing.txt")
      found = true;
  EXPECT_TRUE(found);

  EXPECT_TRUE(file.Remove());
}

// ----- Copy ----------------------------------------------------------------

TEST(DirectoryTest, CopyOfOpenDirectoryListsIndependently)
{
  Directory dir(Entry{ .full_path = "/tmp" });
  ASSERT_TRUE(dir.Open({ .flags = O_RDONLY | O_DIRECTORY }));

  Directory copy(dir);
  EXPECT_TRUE(copy.IsOpen());
  EXPECT_EQ(copy.Path(), dir.Path());

  size_t count = dir.EntryCount();
  dir.Close();

  EXPECT_TRUE(copy.IsOpen());
  EXPECT_EQ(copy.EntryCount(), count);

  copy.Close();
}

// ----- Remove --------------------------------------------------------------

TEST(DirectoryTest, RemoveChildByFilename)
{
  File file(Entry{ .full_path = "/tmp/aurion_fs_dir_remove_child.txt" });
  ASSERT_TRUE(file.Open({ .flags = O_CREAT | O_TRUNC | O_RDWR, .access = 0644 }));
  file.Close();

  Directory dir(Entry{ .full_path = "/tmp" });

  EXPECT_TRUE(dir.Remove("aurion_fs_dir_remove_child.txt"));
  EXPECT_FALSE(file.Exists());

  // Clean up in case Remove(filename) resolved the wrong path
  if (file.Exists())
    file.Remove();
}

TEST(DirectoryTest, RemoveMissingChildFails)
{
  Directory dir(Entry{ .full_path = "/tmp" });

  EXPECT_FALSE(dir.Remove("aurion_fs_missing_child.txt"));
}

TEST(DirectoryTest, RemoveMissingDirectoryFails)
{
  Directory dir(Entry{ .full_path = "/tmp/aurion_fs_missing_dir" });

  EXPECT_FALSE(dir.Remove());
}

TEST(DirectoryTest, ClearMissingDirectoryFails)
{
  Directory dir(Entry{ .full_path = "/tmp/aurion_fs_missing_dir" });

  EXPECT_FALSE(dir.Clear());
}

// ----- Create --------------------------------------------------------------

TEST(DirectoryTest, OpenWithCreateCreatesDirectory)
{
  Directory dir(Entry{ .full_path = "/tmp/aurion_fs_dir_create" });

  ASSERT_TRUE(dir.Open({ .flags = O_CREAT, .access = 0755 }));
  EXPECT_TRUE(dir.IsOpen());
  EXPECT_TRUE(dir.Exists());
  EXPECT_EQ(dir.EntryCount(), 0u);
  EXPECT_EQ(dir.List().Size(), 0u);

  EXPECT_TRUE(dir.Remove());
  EXPECT_FALSE(dir.Exists());
}

TEST(DirectoryTest, OpenWithCreateIgnoresFileOnlyFlags)
{
  Directory dir(Entry{ .full_path = "/tmp/aurion_fs_dir_create_rdwr" });

  // O_RDWR / O_TRUNC are invalid for directories and must not prevent opening
  ASSERT_TRUE(dir.Open({ .flags = O_CREAT | O_TRUNC | O_RDWR, .access = 0755 }));
  EXPECT_TRUE(dir.IsOpen());

  EXPECT_TRUE(dir.Remove());
}

TEST(DirectoryTest, OpenWithCreateOpensExistingDirectory)
{
  Directory dir(Entry{ .full_path = "/tmp/aurion_fs_dir_create_existing" });

  ASSERT_TRUE(dir.Open({ .flags = O_CREAT, .access = 0755 }));
  dir.Close();

  EXPECT_TRUE(dir.Open({ .flags = O_CREAT, .access = 0755 }));
  dir.Close();

  EXPECT_TRUE(dir.Remove());
}

TEST(DirectoryTest, OpenWithExclusiveCreateFailsOnExistingDirectory)
{
  Directory dir(Entry{ .full_path = "/tmp/aurion_fs_dir_create_excl" });

  ASSERT_TRUE(dir.Open({ .flags = O_CREAT, .access = 0755 }));
  dir.Close();

  EXPECT_FALSE(dir.Open({ .flags = O_CREAT | O_EXCL, .access = 0755 }));
  EXPECT_FALSE(dir.IsOpen());

  EXPECT_TRUE(dir.Remove());
}

TEST(DirectoryTest, OpenMissingDirectoryWithoutCreateFails)
{
  Directory dir(Entry{ .full_path = "/tmp/aurion_fs_missing_dir" });

  EXPECT_FALSE(dir.Open({ .flags = O_RDONLY }));
  EXPECT_FALSE(dir.Exists());
}

TEST(DirectoryTest, OpenRegularFileAsDirectoryFails)
{
  File file(Entry{ .full_path = "/tmp/aurion_fs_dir_open_file.txt" });
  ASSERT_TRUE(file.Open({ .flags = O_CREAT | O_TRUNC | O_RDWR, .access = 0644 }));
  file.Close();

  Directory dir(Entry{ .full_path = "/tmp/aurion_fs_dir_open_file.txt" });
  EXPECT_FALSE(dir.Open({ .flags = O_RDONLY }));
  EXPECT_FALSE(dir.Open({ .flags = O_CREAT, .access = 0755 }));

  EXPECT_TRUE(file.Remove());
}

TEST(DirectoryTest, CreateNestedDirectory)
{
  Directory root(Entry{ .full_path = "/tmp/aurion_fs_dir_nested" });
  Directory child(Entry{ .full_path = "/tmp/aurion_fs_dir_nested/child" });

  ASSERT_TRUE(root.Open({ .flags = O_CREAT, .access = 0755 }));
  ASSERT_TRUE(child.Open({ .flags = O_CREAT, .access = 0755 }));
  child.Close();

  EXPECT_TRUE(child.Exists());
  EXPECT_EQ(root.EntryCount(), 1u);

  EXPECT_TRUE(root.Remove());
}

// ----- Dedicated directory contents ----------------------------------------

TEST(DirectoryTest, ListReturnsExactContents)
{
  Directory dir(Entry{ .full_path = "/tmp/aurion_fs_dir_exact" });
  ASSERT_TRUE(dir.Open({ .flags = O_CREAT, .access = 0755 }));

  File a(Entry{ .full_path = "/tmp/aurion_fs_dir_exact/a.txt" });
  File b(Entry{ .full_path = "/tmp/aurion_fs_dir_exact/b.txt" });
  ASSERT_TRUE(a.Open({ .flags = O_CREAT | O_TRUNC | O_RDWR, .access = 0644 }));
  ASSERT_TRUE(b.Open({ .flags = O_CREAT | O_TRUNC | O_RDWR, .access = 0644 }));
  a.Close();
  b.Close();

  bool found_a = false;
  bool found_b = false;
  Vector<Entry> entries = dir.List();
  for (auto& entry : entries)
  {
    if (entry.full_path == "/tmp/aurion_fs_dir_exact/a.txt")
      found_a = true;
    if (entry.full_path == "/tmp/aurion_fs_dir_exact/b.txt")
      found_b = true;
  }

  EXPECT_EQ(entries.Size(), 2u);
  EXPECT_EQ(dir.EntryCount(), 2u);
  EXPECT_TRUE(found_a);
  EXPECT_TRUE(found_b);

  EXPECT_TRUE(dir.Remove());
}

TEST(DirectoryTest, RemoveDeletesNestedTree)
{
  Directory root(Entry{ .full_path = "/tmp/aurion_fs_dir_tree" });
  Directory sub(Entry{ .full_path = "/tmp/aurion_fs_dir_tree/sub" });
  File top(Entry{ .full_path = "/tmp/aurion_fs_dir_tree/top.txt" });
  File deep(Entry{ .full_path = "/tmp/aurion_fs_dir_tree/sub/deep.txt" });

  ASSERT_TRUE(root.Open({ .flags = O_CREAT, .access = 0755 }));
  ASSERT_TRUE(sub.Open({ .flags = O_CREAT, .access = 0755 }));
  ASSERT_TRUE(top.Open({ .flags = O_CREAT | O_TRUNC | O_RDWR, .access = 0644 }));
  ASSERT_TRUE(deep.Open({ .flags = O_CREAT | O_TRUNC | O_RDWR, .access = 0644 }));
  sub.Close();
  top.Close();
  deep.Close();

  EXPECT_TRUE(root.Remove());

  EXPECT_FALSE(deep.Exists());
  EXPECT_FALSE(top.Exists());
  EXPECT_FALSE(sub.Exists());
  EXPECT_FALSE(root.Exists());
  EXPECT_FALSE(root.IsOpen());
}

TEST(DirectoryTest, RemoveChildDirectoryByName)
{
  Directory root(Entry{ .full_path = "/tmp/aurion_fs_dir_remove_sub" });
  Directory sub(Entry{ .full_path = "/tmp/aurion_fs_dir_remove_sub/sub" });
  File inner(Entry{ .full_path = "/tmp/aurion_fs_dir_remove_sub/sub/inner.txt" });

  ASSERT_TRUE(root.Open({ .flags = O_CREAT, .access = 0755 }));
  ASSERT_TRUE(sub.Open({ .flags = O_CREAT, .access = 0755 }));
  ASSERT_TRUE(inner.Open({ .flags = O_CREAT | O_TRUNC | O_RDWR, .access = 0644 }));
  sub.Close();
  inner.Close();

  EXPECT_TRUE(root.Remove("sub"));
  EXPECT_FALSE(sub.Exists());
  EXPECT_TRUE(root.Exists());
  EXPECT_EQ(root.EntryCount(), 0u);

  EXPECT_TRUE(root.Remove());
}

TEST(DirectoryTest, ClearEmptiesButKeepsDirectory)
{
  Directory root(Entry{ .full_path = "/tmp/aurion_fs_dir_clear" });
  Directory sub(Entry{ .full_path = "/tmp/aurion_fs_dir_clear/sub" });
  File top(Entry{ .full_path = "/tmp/aurion_fs_dir_clear/top.txt" });
  File deep(Entry{ .full_path = "/tmp/aurion_fs_dir_clear/sub/deep.txt" });

  ASSERT_TRUE(root.Open({ .flags = O_CREAT, .access = 0755 }));
  ASSERT_TRUE(sub.Open({ .flags = O_CREAT, .access = 0755 }));
  ASSERT_TRUE(top.Open({ .flags = O_CREAT | O_TRUNC | O_RDWR, .access = 0644 }));
  ASSERT_TRUE(deep.Open({ .flags = O_CREAT | O_TRUNC | O_RDWR, .access = 0644 }));
  sub.Close();
  top.Close();
  deep.Close();

  EXPECT_TRUE(root.Clear());

  EXPECT_TRUE(root.Exists());
  EXPECT_TRUE(root.IsOpen());
  EXPECT_EQ(root.EntryCount(), 0u);
  EXPECT_FALSE(sub.Exists());
  EXPECT_FALSE(top.Exists());

  EXPECT_TRUE(root.Remove());
}

TEST(DirectoryTest, ClearEmptyDirectorySucceeds)
{
  Directory dir(Entry{ .full_path = "/tmp/aurion_fs_dir_clear_empty" });
  ASSERT_TRUE(dir.Open({ .flags = O_CREAT, .access = 0755 }));

  EXPECT_TRUE(dir.Clear());
  EXPECT_TRUE(dir.Exists());

  EXPECT_TRUE(dir.Remove());
}

#endif
