#include <gtest/gtest.h>
#include <type_traits>

import Aurion.Types;
import Aurion.Utility;

using namespace Aurion;

namespace FlagsTesting
{
  enum class TestFlag : u8
  {
    A = 1 << 0,
    B = 1 << 1,
    C = 1 << 2,
    D = 1 << 3,
  };
}

template <> struct Aurion::EnableBitwiseFlags<FlagsTesting::TestFlag> : std::true_type {};

using FlagsTesting::TestFlag;
using TestFlags = Flags<TestFlag>;

// ----- Construction --------------------------------------------------------

TEST(FlagsTest, DefaultIsEmpty)
{
  constexpr TestFlags flags;

  EXPECT_FALSE(flags);
  EXPECT_FALSE(flags.Contains(TestFlag::A));
  EXPECT_EQ(flags, TestFlags());
}

TEST(FlagsTest, ConstructFromSingleFlag)
{
  constexpr TestFlags flags = TestFlag::B;

  EXPECT_TRUE(flags);
  EXPECT_TRUE(flags.Contains(TestFlag::B));
  EXPECT_FALSE(flags.Contains(TestFlag::A));
  EXPECT_EQ(flags, TestFlag::B);
}

TEST(FlagsTest, ConstructFromRawMask)
{
  constexpr TestFlags flags(static_cast<u8>(0b0101));

  EXPECT_EQ(flags, TestFlag::A | TestFlag::C);
}

// ----- Contains ------------------------------------------------------------

TEST(FlagsTest, ContainsEachSetFlag)
{
  constexpr TestFlags flags = TestFlag::A | TestFlag::C;

  EXPECT_TRUE(flags.Contains(TestFlag::A));
  EXPECT_FALSE(flags.Contains(TestFlag::B));
  EXPECT_TRUE(flags.Contains(TestFlag::C));
  EXPECT_FALSE(flags.Contains(TestFlag::D));
}

TEST(FlagsTest, ContainsIsConstexpr)
{
  static_assert((TestFlag::A | TestFlag::B).Contains(TestFlag::B));
  static_assert(!TestFlags(TestFlag::A).Contains(TestFlag::B));
  SUCCEED();
}

// ----- Binary operators ----------------------------------------------------

TEST(FlagsTest, EnumOrEnumProducesFlags)
{
  auto flags = TestFlag::A | TestFlag::B;

  static_assert(std::is_same_v<decltype(flags), TestFlags>);
  EXPECT_TRUE(flags.Contains(TestFlag::A));
  EXPECT_TRUE(flags.Contains(TestFlag::B));
}

TEST(FlagsTest, AndWithFlag)
{
  constexpr TestFlags flags = TestFlag::A | TestFlag::B;

  EXPECT_EQ(flags & TestFlag::A, TestFlag::A);
  EXPECT_FALSE(flags & TestFlag::C);
  EXPECT_EQ(TestFlag::B & flags, TestFlag::B);
}

TEST(FlagsTest, AndWithFlags)
{
  constexpr TestFlags lhs = TestFlag::A | TestFlag::B;
  constexpr TestFlags rhs = TestFlag::B | TestFlag::C;

  EXPECT_EQ(lhs & rhs, TestFlag::B);
}

TEST(FlagsTest, OrWithFlag)
{
  constexpr TestFlags flags = TestFlag::A;

  EXPECT_EQ(flags | TestFlag::C, TestFlag::A | TestFlag::C);
  EXPECT_EQ(TestFlag::C | flags, TestFlag::A | TestFlag::C);
  EXPECT_EQ(flags | TestFlag::A, flags); // Idempotent
}

TEST(FlagsTest, XorWithFlag)
{
  constexpr TestFlags flags = TestFlag::A | TestFlag::B;

  EXPECT_EQ(flags ^ TestFlag::B, TestFlag::A);
  EXPECT_EQ(flags ^ TestFlag::C, TestFlag::A | TestFlag::B | TestFlag::C);
  EXPECT_EQ(TestFlag::A ^ flags, TestFlag::B);
}

TEST(FlagsTest, ComplementClearsFlagWhenMasked)
{
  constexpr TestFlags flags = TestFlag::A | TestFlag::B | TestFlag::C;

  EXPECT_EQ(flags & ~TestFlag::B, TestFlag::A | TestFlag::C);
  EXPECT_EQ(flags & ~TestFlags(TestFlag::B), TestFlag::A | TestFlag::C);
}

// ----- Compound assignment -------------------------------------------------

TEST(FlagsTest, OrAssignSetsFlag)
{
  TestFlags flags = TestFlag::A;

  flags |= TestFlag::C;
  EXPECT_EQ(flags, TestFlag::A | TestFlag::C);

  flags |= TestFlag::B | TestFlag::D;
  EXPECT_EQ(flags, TestFlag::A | TestFlag::B | TestFlag::C | TestFlag::D);
}

TEST(FlagsTest, AndAssignKeepsOnlyCommon)
{
  TestFlags flags = TestFlag::A | TestFlag::B;

  flags &= TestFlag::B;
  EXPECT_EQ(flags, TestFlag::B);

  flags &= TestFlag::A;
  EXPECT_FALSE(flags);
}

TEST(FlagsTest, AndAssignComplementClearsFlag)
{
  TestFlags flags = TestFlag::A | TestFlag::B | TestFlag::C;

  flags &= ~TestFlags(TestFlag::B);

  EXPECT_EQ(flags, TestFlag::A | TestFlag::C);
}

TEST(FlagsTest, XorAssignToggles)
{
  TestFlags flags = TestFlag::A;

  flags ^= TestFlag::B;
  EXPECT_EQ(flags, TestFlag::A | TestFlag::B);

  flags ^= TestFlag::A;
  EXPECT_EQ(flags, TestFlag::B);
}

TEST(FlagsTest, AssignFromFlagReplaces)
{
  TestFlags flags = TestFlag::A | TestFlag::B;

  flags = TestFlag::D;

  EXPECT_EQ(flags, TestFlag::D);
}

TEST(FlagsTest, CompoundAssignReturnsSelf)
{
  TestFlags flags;

  TestFlags& ref = (flags |= TestFlag::A);

  EXPECT_EQ(&ref, &flags);
}

// ----- Equality & bool -----------------------------------------------------

TEST(FlagsTest, EqualityIsExact)
{
  constexpr TestFlags flags = TestFlag::A | TestFlag::B;

  EXPECT_FALSE(flags == TestFlag::A); // == is exact, use Contains for membership
  EXPECT_TRUE(flags != TestFlag::A);
  EXPECT_TRUE(flags == (TestFlag::B | TestFlag::A));
}

TEST(FlagsTest, EqualityIsSymmetric)
{
  constexpr TestFlags flags = TestFlag::C;

  EXPECT_TRUE(flags == TestFlag::C);
  EXPECT_TRUE(TestFlag::C == flags);
  EXPECT_TRUE(TestFlag::A != flags);
}

TEST(FlagsTest, BoolIsExplicit)
{
  static_assert(std::is_constructible_v<bool, TestFlags>);
  static_assert(!std::is_convertible_v<TestFlags, bool>);
  SUCCEED();
}

TEST(FlagsTest, BoolReflectsAnySetBit)
{
  EXPECT_FALSE(static_cast<bool>(TestFlags()));
  EXPECT_TRUE(static_cast<bool>(TestFlags(TestFlag::D)));
  EXPECT_TRUE(static_cast<bool>(TestFlag::A | TestFlag::D));
}
