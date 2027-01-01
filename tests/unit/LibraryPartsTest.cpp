/// @file LibraryPartsTest.cpp
/// @brief Tests of the parts of the library that only go with the programs that name them.
///
/// @author kevin-mcm
/// @date 2027-01-01

#include "library/LibraryParts.hpp"

#include <gtest/gtest.h>

using cppi::library::LibraryParts;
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
    EXPECT_EQ(parts_of("int main() { std::vector<int> v{1, 2}; std::cout << v.size(); }"), Topics{});
}

TEST(LibraryParts, AWordOfAPartBringsIt) {
    EXPECT_EQ(parts_of("std::mutex m;"), Topics{Topic::Concurrency});
    EXPECT_EQ(parts_of("template <class T> using Bare = std::remove_const_t<T>;"), Topics{Topic::Types});
    EXPECT_EQ(parts_of("static_assert(std::is_same_v<int, int>);"), Topics{Topic::Types});
}

TEST(LibraryParts, SeveralCanGoWithOneProgram) {
    EXPECT_EQ(parts_of("std::thread t; static_assert(std::is_class<std::thread>::value);").size(), 2U);
}

TEST(LibraryParts, AWordInsideAnotherIsNotAName) {
    EXPECT_EQ(parts_of("int my_mutex_count = 0; int is_same_thing = 1;"), Topics{});
}

}  // namespace
