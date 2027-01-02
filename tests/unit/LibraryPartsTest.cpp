/// @file LibraryPartsTest.cpp
/// @brief Tests of the parts of the library that only go with the programs that name them.
///
/// @author kevin-mcm
/// @date 2027-01-01

#include "library/LibraryParts.hpp"
#include "library/Prelude.hpp"
#include "parse/Parser.hpp"
#include "sema/Analyzer.hpp"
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
std::vector<Topic> parts_of(std::string_view program, Standard standard = Standard::Cpp23) {
    std::vector<Topic> topics;
    for (const std::size_t index : LibraryParts::needed_by(program, standard)) {
        topics.push_back(LibraryParts::all()[index].topic);
    }
    return topics;
}

using Topics = std::vector<Topic>;

/// How many functions of the library have a body once `program` is analysed.
std::size_t functions_bound_for(std::string_view program) {
    parse::Parser parser;
    const parse::ParseResult prelude = parser.parse(library::Prelude::source());
    const parse::ParseResult parsed = parser.parse(program);
    const HostRegistry host;
    const Options options;
    const sema::AnalysisResult analysis = sema::Analyzer(host, options).analyze(parsed.unit, {&prelude.unit});
    return static_cast<std::size_t>(std::ranges::count_if(
        analysis.program.functions, [](const sema::BoundFunction& f) { return f.library && f.defined; }));
}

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

TEST(LibraryParts, AManipulatorIsACommonWordAndCountsWhereItCanBeOne) {
    const Topics streams{Topic::Texts, Topic::Streams};
    EXPECT_EQ(parts_of("struct Node { Node* left; Node* right; }; int fixed = 1; int hex = left + right;"), Topics{});
    EXPECT_EQ(parts_of("std::cout << std::left << 1;"), streams);
    EXPECT_EQ(parts_of("using std::cout; cout <<hex << 1;"), streams);
    EXPECT_EQ(parts_of("in >> ws;"), streams);
    EXPECT_EQ(parts_of("using namespace std; int main() { cout << 1; auto m = fixed; }"), streams);
}

TEST(LibraryParts, AWordOfANewerStandardIsTheProgramsOwn) {
    const std::string_view program = "using namespace std; void print(int x) { cout << x; } int main() { print(1); }";
    EXPECT_EQ(parts_of(program, Standard::Cpp17), Topics{});
    EXPECT_EQ(parts_of(program, Standard::Cpp23), (Topics{Topic::Iterators, Topic::Formats}));
    EXPECT_EQ(parts_of("void print(int x) { std::cout << x; }"), Topics{});
    EXPECT_EQ(parts_of("int main() { std::print(\"x\"); }", Standard::Cpp98),
              (Topics{Topic::Iterators, Topic::Formats}));
}

TEST(LibraryParts, AMemberCalledWithSomethingCanBringAPart) {
    const Topics streams{Topic::Texts, Topic::Streams};
    EXPECT_EQ(parts_of("std::cout.width(5);"), streams);
    EXPECT_EQ(parts_of("std::cout . precision ( 2 );"), streams);
    EXPECT_EQ(parts_of("int area(const Box& b) { return b.width * b.width() + b.width ( ); }"), Topics{});
    EXPECT_EQ(parts_of("int width(int x);"), Topics{});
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
        for (std::string_view name : part.names) {
            if (name.starts_with('.') || name == "sv") {
                continue;  // a member, or the end of a literal
            }
            name.remove_prefix(name.starts_with("<<") ? 2 : 0);
            const bool space =
                name.ends_with("_literals") || name == "chrono" || name == "numbers" || name == "this_thread";
            const std::string use = (space ? "using namespace std::" : "using std::") + std::string(name);
            EXPECT_EQ(
                printed("namespace apart { " + use + "; } int main() { std::cout << 1; }", standard(Standard::Cpp23)),
                "1")
                << name;
        }
    }
}

TEST(LibraryParts, AFunctionOfTheLibraryWaitsUntilTheProgramUsesIt) {
    const std::size_t none = functions_bound_for("int main() {}");
    const std::size_t one = functions_bound_for("int main() { std::string note; }");
    const std::size_t more = functions_bound_for("int main() { std::string note(3, 'a'); note += note.substr(1); }");
    EXPECT_LT(none, one);
    EXPECT_LT(one, more);
    EXPECT_LT(none, 40U);  // every program pays for these
}

}  // namespace
