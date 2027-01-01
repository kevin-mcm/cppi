/// @file LibraryPartsTest.cpp
/// @brief Tests of the parts of the library that only go with the programs that name them.
///
/// @author kevin-mcm
/// @date 2027-01-01

#include "library/LibraryParts.hpp"
#include "support/ProgramRunner.hpp"

#include <gtest/gtest.h>

#include <algorithm>
#include <set>
#include <string>

using namespace cppi;
using cppi::library::LibraryParts;
using cppi_test::printed;
using cppi_test::standard;
using Topic = cppi::library::LibraryPart::Topic;

namespace {

/// The topics of the parts that a program gets.
std::vector<Topic> parts_of(std::string_view program) {
    std::vector<Topic> topics;
    for (const std::size_t index : LibraryParts::needed_by(program)) {
        topics.push_back(LibraryParts::all()[index].topic);
    }
    return topics;
}

using Topics = std::vector<Topic>;

TEST(LibraryParts, AProgramThatNamesNothingOfThemGetsNone) {
    EXPECT_EQ(parts_of("void f() {} int main() { std::vector<int> v{1, 2}; std::cout << v.size(); }"), Topics{});
}

TEST(LibraryParts, AWordOfAPartBringsIt) {
    EXPECT_EQ(parts_of("std::optional<int> o;"), Topics{Topic::Values});
    EXPECT_EQ(parts_of("int main() { int a[] = {2, 1}; std::sort(a, a + 2); }"), Topics{Topic::Algorithms});
    EXPECT_EQ(parts_of("template <class T> using Bare = std::remove_const_t<T>;"), Topics{Topic::Types});
    EXPECT_EQ(parts_of("static_assert(std::is_same_v<int, int>);"), Topics{Topic::Types});
}

TEST(LibraryParts, APartBringsThoseThatItUsesBeforeIt) {
    EXPECT_EQ(parts_of("std::mutex m;"), (Topics{Topic::Callables, Topic::Pointers, Topic::Concurrency}));
}

TEST(LibraryParts, SeveralCanGoWithOneProgram) {
    EXPECT_EQ(parts_of("std::optional<int> o; static_assert(std::is_class<std::optional<int>>::value);"),
              (Topics{Topic::Values, Topic::Types}));
}

TEST(LibraryParts, AMemberOfAnObjectIsNotAName) {
    EXPECT_EQ(parts_of("int f(Bag& bag, Bag* other) { return bag.count(1) + other->find(2) + bag . sort(3); }"),
              Topics{});
    EXPECT_EQ(parts_of("int f(auto... xs) { return g(xs...sort); }"), Topics{Topic::Algorithms});
}

TEST(LibraryParts, AWordInsideAnotherIsNotAName) {
    EXPECT_EQ(parts_of("int my_mutex_count = 0; int is_same_thing = 1;"), Topics{});
}

TEST(LibraryParts, TheNamesOfAPartAreInOrderAndInNoOther) {
    std::set<std::string_view> seen;
    for (const auto& part : LibraryParts::all()) {
        EXPECT_TRUE(std::ranges::is_sorted(part.names));
        for (const std::string_view name : part.names) {
            EXPECT_TRUE(seen.insert(name).second) << name;
        }
    }
}

TEST(LibraryParts, EachNameCanBeUsedAlone) {
    for (const auto& part : LibraryParts::all()) {
        for (const std::string_view name : part.names) {
            const bool space = name.ends_with("_literals") || name == "chrono" || name == "this_thread";
            const std::string use = (space ? "using namespace std::" : "using std::") + std::string(name);
            EXPECT_EQ(
                printed("namespace apart { " + use + "; } int main() { std::cout << 1; }", standard(Standard::Cpp23)),
                "1")
                << name;
        }
    }
}

}  // namespace
