/// @file StringsTest.cpp
/// @brief Tests of std::string, std::string_view and the numbers in a text.
///
/// @author kevin-mcm
/// @date 2027-01-01

#include "support/ProgramTable.hpp"

using namespace cppi;
using cppi_test::row_name;
using cppi_test::Sample;
using cppi_test::Samples;

namespace {

// clang-format off: each program is formatted on its own
const Sample kSamples[] = {
    {"FindLooksForALetterOrAText", Standard::Cpp98, std::nullopt, R"cpp(
#include <iostream>
#include <string>
int main() {
    std::string s = "the farm and the barn";
    std::cout << s.find('a') << ' ' << s.find("the") << ' ' << s.find("the", 1) << ' ' << s.find(std::string("arn"))
              << ' ';
    std::cout << s.rfind("the") << ' ' << s.rfind('a') << ' ' << s.rfind("the", 5) << ' ' << s.find("") << ' ';
    std::cout << (s.find("cow") == std::string::npos) << (s.find('z') == std::string::npos)
              << (s.find("barns") == std::string::npos);
}
)cpp", "5 0 13 18 13 18 0 0 111"},
    {"TheLettersThatAreOrAreNotInASet", Standard::Cpp98, std::nullopt, R"cpp(
#include <iostream>
#include <string>
int main() {
    std::string s = "  hay, corn ";
    std::cout << s.find_first_of("aeiou") << ' ' << s.find_first_not_of(' ') << ' ' << s.find_last_of(",;") << ' '
              << s.find_last_not_of(" ") << ' ' << s.find_first_of(' ', 2) << ' '
              << (s.find_last_of('o', 5) == std::string::npos);
    std::cout << ' ' << (std::string("aaa").find_first_not_of('a') == std::string::npos);
    std::string::size_type first = s.find_first_not_of(' ');
    std::cout << '[' << s.substr(first, s.find_last_not_of(' ') - first + 1) << ']';
}
)cpp", "3 2 5 10 6 1 1[hay, corn]"},
    {"InsertAndReplaceChangeTheMiddleOfAText", Standard::Cpp98, std::nullopt, R"cpp(
#include <iostream>
#include <string>
int main() {
    std::string s = "hay";
    s.insert(0, "dry ");
    s.insert(s.size(), 2, '!');
    s.insert(s.begin(), '>');
    s.insert(1, std::string("* "));
    std::cout << s << ' ';
    s.replace(0, 3, "");
    s.replace(s.find("hay"), 3, "golden corn");
    s.replace(0, 3, 2, '-');
    std::cout << s << ' ' << s.size();
}
)cpp", ">* dry hay!! -- golden corn!! 16"},
    {"EraseTakesLettersOut", Standard::Cpp98, std::nullopt, R"cpp(
#include <iostream>
#include <string>
int main() {
    std::string s = "0123456789";
    s.erase(8);
    s.erase(0, 2);
    s.erase(s.begin() + 1);
    std::cout << s << ' ';
    s.erase(s.begin() + 1, s.begin() + 3);
    std::cout << s << ' ';
    s.erase(1, 100);
    std::cout << s << ' ';
    s.erase();
    std::cout << s.empty();
}
)cpp", "24567 267 2 1"},
    {"AppendAndAssign", Standard::Cpp98, std::nullopt, R"cpp(
#include <iostream>
#include <string>
int main() {
    std::string s;
    s.append("hay").append(3, '.').append(std::string("corn")).append("barnyard", 4);
    std::cout << s << ' ';
    std::string other = "abcdef";
    s.append(other, 2, 3);
    s.append(other.begin(), other.begin() + 2);
    std::cout << s << ' ';
    s.assign("new");
    std::cout << s << ' ' << s.assign(2, 'x') << ' ' << s.assign(other, 1, 2) << ' ';
    s = 'q';
    std::cout << s;
}
)cpp", "hay...cornbarn hay...cornbarncdeab new xx bc q"},
    {"TheWaysToMakeAString", Standard::Cpp11, Feature::InitializerLists, R"cpp(
#include <iostream>
#include <string>
#include <vector>
int main() {
    std::string word = "barnyard";
    std::string a(word, 4), b(word, 0, 4), c("barnyard", 3), d(word.begin() + 1, word.end()), e{'h', 'a', 'y'},
        f(3, 'z');
    std::vector<char> letters = {'o', 'k'};
    std::string g(letters.begin(), letters.end());
    std::cout << a << ' ' << b << ' ' << c << ' ' << d << ' ' << e << ' ' << f << ' ' << g;
}
)cpp", "yard barn bar arnyard hay zzz ok"},
    {"CompareSaysWhichGoesFirst", Standard::Cpp98, std::nullopt, R"cpp(
#include <iostream>
#include <string>
int sign(int x) {
    return x < 0 ? -1 : x > 0;
}
int main() {
    std::string a = "barn", b = "bark";
    std::cout << sign(a.compare(b)) << sign(b.compare(a)) << sign(a.compare("barn")) << sign(a.compare(0, 2, "ba"))
              << sign(a.compare(0, 2, b, 0, 2)) << ' ' << (a < b) << (a > b) << (a != b) << (a == "barn")
              << ("bark" == b) << ("a" < a) << (a >= "barn") << ("c" <= a);
}
)cpp", "1-1000 01111110"},
    {"FrontBackResizeAndSwap", Standard::Cpp11, std::nullopt, R"cpp(
#include <iostream>
#include <string>
int main() {
    std::string s = "corn";
    s.front() = 'b';
    s.back() = 'e';
    const std::string& same = s;
    std::cout << s << same.front() << same.back() << same.at(1) << ' ';
    s.resize(2);
    std::cout << s << s.size() << ' ';
    s.resize(4, '*');
    std::string other = "hay";
    s.swap(other);
    std::cout << s << other << ' ' << (s.capacity() >= s.size()) << s.max_size() / s.max_size();
    std::swap(s, other);
    std::cout << ' ' << s;
}
)cpp", "borebeo bo2 haybo** 11 bo**"},
    {"AMovedStringLeavesTheOtherOneEmpty", Standard::Cpp11, std::nullopt, R"cpp(
#include <iostream>
#include <string>
#include <utility>
#include <vector>
int main() {
    std::string a = "a text that is long enough to live outside";
    const char* where = a.data();
    std::string b = std::move(a);
    std::cout << a.size() << b.size() << (b.data() == where) << ' ';
    std::string c;
    c = std::move(b);
    std::cout << b.empty() << c.size() << (c.c_str() == where) << ' ';
    std::vector<std::string> v;
    v.push_back(std::move(c));
    std::cout << c.empty() << v[0].size() << ' ';
    c = "used again";
    std::cout << c;
}
)cpp", "0421 1421 142 used again"},
    {"TheSumOfStrings", Standard::Cpp98, std::nullopt, R"cpp(
#include <iostream>
#include <string>
int main() {
    std::string a = "hay";
    std::cout << "dry " + a << ' ' << a + " bale" << ' ' << 'x' + a + 'y' << ' ' << a + a << ' '
              << std::string("a") + "b" + 'c';
    a += a;
    a += "!";
    std::cout << ' ' << a;
}
)cpp", "dry hay hay bale xhayy hayhay abc hayhay!"},
    {"Backwards", Standard::Cpp98, std::nullopt, R"cpp(
#include <iostream>
#include <string>
#include <vector>
int main() {
    std::string s = "corn";
    for (std::string::reverse_iterator it = s.rbegin(); it != s.rend(); ++it) std::cout << *it;
    std::string back(s.rbegin(), s.rend());
    const std::vector<int> v(3, 7);
    int sum = 0;
    for (std::vector<int>::const_reverse_iterator it = v.rbegin(); it != v.rend(); it++) sum += *it;
    std::cout << ' ' << back << ' ' << sum << ' ' << *(s.rend() - 1) << (s.rend() - s.rbegin()) << s.rbegin()[1];
}
)cpp", "nroc nroc 21 c4r"},
    {"StartsWithEndsWithAndContains", Standard::Cpp23, std::nullopt, R"cpp(
#include <iostream>
#include <string>
int main() {
    std::string s = "barnyard";
    std::cout << s.starts_with("barn") << s.starts_with('b') << s.starts_with("yard") << s.ends_with("yard")
              << s.ends_with('x') << s.contains("ny") << s.contains('z') << s.contains("barnyards");
}
)cpp", "11010100"},
    {"NumbersFromTexts", Standard::Cpp11, Feature::Nullptr, R"cpp(
#include <iostream>
#include <string>
int main() {
    std::size_t used = 0;
    std::cout << std::stoi("42") + 1 << ' ' << std::stoi("  -17 cows") << ' ' << std::stoi("ff", nullptr, 16) << ' '
              << std::stoi("0x1F", &used, 16) << ' ' << used << ' ' << std::stol("9000000000") << ' '
              << std::stoll("-5") << ' ' << std::stoul("7") << ' ' << std::stoi("101", 0, 2) << ' '
              << std::stoi("017", 0, 0) << ' ';
    std::cout << std::stod("2.5") * 2 << ' ' << std::stod("-1e3xyz", &used) << ' ' << used << ' ' << std::stof(".5")
              << ' ' << std::stod(" +12.");
}
)cpp", "43 -17 255 31 4 9000000000 -5 7 5 15 5 -1000 4 0.5 12"},
    {"ATextThatIsNotANumber", Standard::Cpp11, std::nullopt, R"cpp(
#include <iostream>
#include <stdexcept>
#include <string>
int main() {
    try {
        std::stoi("cow");
    } catch (const std::invalid_argument& e) {
        std::cout << e.what() << ' ';
    }
    try {
        std::stoi("99999999999");
    } catch (const std::out_of_range& e) {
        std::cout << e.what() << ' ';
    }
    try {
        std::stoi("");
    } catch (const std::logic_error& e) {
        std::cout << e.what() << ' ';
    }
    try {
        std::stod("-");
    } catch (const std::invalid_argument& e) {
        std::cout << e.what() << ' ';
    }
    try {
        std::stoi("99999999999999999999999");
    } catch (const std::out_of_range& e) {
        std::cout << e.what() << ' ';
    }
    try {
        std::stoul("x");
    } catch (const std::exception& e) {
        std::cout << e.what();
    }
}
)cpp", "stoi stoi stoi stod stoi stoul"},
    {"TextsFromNumbers", Standard::Cpp11, std::nullopt, R"cpp(
#include <iostream>
#include <string>
int main() {
    std::cout << std::to_string(42) + '|' + std::to_string(-7L) + '|' + std::to_string(3U) + '|' + std::to_string(2.5) +
                     '|' + std::to_string(18446744073709551615UL) + '|' + std::to_string(true) + '|' +
                     std::to_string('a') + '|' + std::to_string(-9223372036854775807L - 1) + '|' +
                     std::to_string(1.0f / 3) + '|' + std::to_string(1e15);
}
)cpp", "42|-7|3|2.500000|18446744073709551615|1|97|-9223372036854775808|0.333333|1000000000000000.000000"},
    {"FindPastTheEndAndTheErrorsOfThePositions", Standard::Cpp98, std::nullopt, R"cpp(
#include <iostream>
#include <stdexcept>
#include <string>
int main() {
    std::string s = "hay";
    std::cout << (s.find("y", 9) == std::string::npos) << s.substr(3).size();
    try {
        s.substr(4);
    } catch (const std::out_of_range&) {
        std::cout << 'a';
    }
    try {
        s.erase(5);
    } catch (const std::out_of_range&) {
        std::cout << 'b';
    }
    try {
        s.insert(4, "x");
    } catch (const std::out_of_range&) {
        std::cout << 'c';
    }
    try {
        s.at(3);
    } catch (const std::out_of_range&) {
        std::cout << 'd';
    }
    try {
        s.replace(7, 1, "x");
    } catch (const std::out_of_range&) {
        std::cout << 'e';
    }
}
)cpp", "10abcde"},
    {"AStringMayHoldAnythingAndBeChangedByItself", Standard::Cpp98, std::nullopt, R"cpp(
#include <iostream>
#include <string>
int main() {
    std::string s = "abc";
    s += s;
    s.insert(1, s);
    s.replace(0, 1, s);
    std::cout << s << ' ' << s.size() << ' ';
    s = s.substr(0, 2);
    s.append(s).push_back('.');
    s = s;
    std::cout << s << ' ' << std::string("x").append(s, 0, 2);
}
)cpp", "aabcabcbcabcabcabcbcabc 23 aaaa. xaa"},
    {"EraseIfAndTheWordsOfAText", Standard::Cpp20, std::nullopt, R"cpp(
#include <iostream>
#include <string>
#include <vector>
int main() {
    std::string line = "hay corn  barn";
    std::vector<std::string> words;
    std::string::size_type begin = 0;
    while (begin <= line.size()) {
        auto end = line.find(' ', begin);
        if (end == std::string::npos) end = line.size();
        if (end > begin) words.push_back(line.substr(begin, end - begin));
        begin = end + 1;
    }
    for (const auto& w : words) std::cout << w << w.length();
    std::cout << std::erase(line, ' ') << line << std::erase_if(line, [](char c) { return c < 'b'; }) << line;
}
)cpp", "hay3corn4barn43haycornbarn2hycornbrn"},
    {"BracesGiveAStringItsTextOrItsLetters", Standard::Cpp17, std::nullopt, R"cpp(
#include <iostream>
#include <string>
#include <vector>
struct Cow {
    std::string name;
    int age = 3;
};
std::string greet(std::string who) {
    return {"hi " + who};
}
int main() {
    std::string a{"hi"};
    std::string b = {"hey"};
    std::string c{'a', 'b'};
    std::string d{};
    std::string e{a};
    std::string f{"hello", 4};
    std::vector<std::string> v{a, b};
    std::vector<std::string> w{3, "x"};
    std::vector<std::string> u{"one", "two"};
    std::vector<int> n{1, 2};
    std::vector<int> m{n.begin(), n.end()};
    std::vector<int> copy{n};
    auto* s = new std::string{"cow"};
    Cow daisy{"Daisy"};
    Cow* other = new Cow{{"Bella"}, 4};
    std::cout << a << b << c << d.size() << e << f << v.size() << w.size() << w[2] << u[1] << m.size() << copy.size();
    std::cout << *s << daisy.name << other->name << other->age << std::string{"z"} << greet({"Ana"})
              << std::vector<std::string>{2, "ab"}[1];
    delete s;
    delete other;
}
)cpp", "hiheyab0hihell23xtwo22cowDaisyBella4zhi Anaab"},
    {"StringView", Standard::Cpp17, std::nullopt, R"cpp(
#include <iostream>
#include <stdexcept>
#include <string>
#include <string_view>
int letters(std::string_view text) {
    return text.size();
}
std::string_view first_word(std::string_view text) {
    return text.substr(0, text.find(' '));
}
int main() {
    std::string_view v = "a field of hay";
    std::cout << v << v.size() << v.length() << v.empty() << v[2] << v.front() << v.back() << v.at(3) << ' ';
    std::string s = "the cow";
    std::cout << letters(s) << letters("hen") << letters(std::string("goat")) << first_word(s) << first_word("one")
              << ' ';
    v.remove_prefix(2);
    v.remove_suffix(4);
    std::cout << v << '|' << v.substr(3) << '|' << v.substr(0, 5) << '|' << v.find("of") << v.find('d') << v.rfind('f')
              << (v.find("cow") == std::string_view::npos) << v.find_first_of("ol") << v.find_last_of("ol")
              << v.find_first_not_of("fi") << v.find_last_not_of("fo") << ' ';
    std::cout << (v == "field of") << (v != "x") << (v < "g") << (s == std::string_view("the cow"))
              << ("the cow" == std::string_view(s)) << v.compare("field") << ' ';
    std::string copy(v);
    copy += std::string_view("!");
    copy.append(v.substr(0, 1));
    std::cout << copy << std::string{v}.size() << ' ';
    for (char c : v.substr(0, 3)) std::cout << c << '.';
    for (auto i = v.rbegin(); i != v.rend(); ++i) std::cout << *i;
    try {
        v.at(99);
    } catch (const std::out_of_range& e) {
        std::cout << " out";
    }
    try {
        v.substr(99);
    } catch (const std::out_of_range& e) {
        std::cout << " out";
    }
    std::string_view none;
    std::cout << none.size() << none.empty() << (none == "");
    std::string_view other = "b";
    other.swap(v);
    std::cout << v << other;
    s = other;
    std::cout << s;
}
)cpp", "a field of hay14140fayi 734theone field of|ld of|field|64713625 111113 field of!f8 f.i.e.fo dleif out out011bfield offield of"},
    {"ConstexprStringViewAndItsLiterals", Standard::Cpp17, std::nullopt, R"cpp(
#include <array>
#include <iostream>
#include <string_view>
using namespace std::literals;
constexpr std::string_view kFarm = "Sunny";
constexpr std::string_view kNames[] = {"Lola", "Mia"};
constexpr auto kLong = "a longer text"sv;
constexpr std::array<std::string_view, 2> kCrops{"hay", "corn"};
constexpr int count(std::string_view text, char c) {
    int n = 0;
    for (char x : text) {
        if (x == c) ++n;
    }
    return n;
}
int main() {
    const int size = kLong.size();
    std::cout << kFarm << size << kNames[1] << kCrops[1].size() << ' ' << count("banana", 'n') << "x"sv
              << kFarm.substr(1, 2);
    for (auto n : kNames) std::cout << n;
    switch (kFarm.size()) {
        case 5: std::cout << " five";
    }
}
)cpp", "Sunny13Mia4 2xunLolaMia five"},
    {"StringViewInC20AndC23", Standard::Cpp23, std::nullopt, R"cpp(
#include <algorithm>
#include <iostream>
#include <map>
#include <string>
#include <string_view>
#include <unordered_set>
#include <vector>
using namespace std::literals;
std::vector<std::string_view> split(std::string_view text, char by) {
    std::vector<std::string_view> out;
    while (true) {
        auto at = text.find(by);
        out.push_back(text.substr(0, at));
        if (at == text.npos) return out;
        text.remove_prefix(at + 1);
    }
}
int main() {
    std::string_view v = "milk the cow";
    std::cout << v.starts_with("milk") << v.starts_with('x') << v.ends_with("cow") << v.ends_with('w')
              << v.contains("the") << v.contains('z') << ' ';
    for (auto word : split("a,bc,,d", ',')) std::cout << '[' << word << ']';
    std::unordered_set<std::string_view> seen{"a", "b", "a"};
    std::cout << seen.size() << seen.contains("b");
    std::map<std::string, int, std::less<>> m{{"hay", 3}};
    std::cout << m.find(std::string_view("hay"))->second << m.contains("corn"sv.substr(0, 2)) << ((v <=> "milk") > 0)
              << std::count(v.begin(), v.end(), ' ');
}
)cpp", "101110 [a][bc][][d]213012"},
    {"NumbersInAText", Standard::Cpp11, Feature::Nullptr, R"cpp(
#include <iostream>
#include <stdexcept>
#include <string>
int main() {
    std::cout << std::stoi("42") + 1 << ' ' << std::stoi("  -7 cows") << ' ' << std::stoi("+15") << ' '
              << std::stoi("ff", nullptr, 16) << ' ' << std::stoi("0x1F", nullptr, 16) << ' '
              << std::stoi("0x1f", nullptr, 0) << ' ' << std::stoi("017", nullptr, 0) << ' '
              << std::stoi("1011", nullptr, 2) << ' ' << std::stol("-9000000000") << ' '
              << std::stoll("9223372036854775807") << ' ' << std::stoul("4294967295") << ' '
              << std::stoull("18446744073709551615") << ' ';
    std::size_t used = 0;
    std::cout << std::stoi("12abc", &used) << used << ' ' << std::stod("3.25kg", &used) << used << ' '
              << std::stod("-1e3") << ' ' << std::stod(".5") << ' ' << std::stof("2.5") << ' ' << std::stod("7") << ' '
              << std::stod("1e") << ' ' << std::stod("  6.02e23x") << ' ';
    for (const char* text : {"hen", "", "99999999999", "-"}) {
        try {
            std::cout << std::stoi(text);
        } catch (const std::invalid_argument& e) {
            std::cout << "invalid " << e.what() << ' ';
        } catch (const std::out_of_range& e) {
            std::cout << "range " << e.what() << ' ';
        }
    }
    try {
        std::stod("x");
    } catch (const std::exception& e) {
        std::cout << e.what() << ' ';
    }
    try {
        std::stod("1e999");
    } catch (const std::out_of_range& e) {
        std::cout << e.what() << " big ";
    }
    std::cout << std::stoi("-2147483648");
    try {
        std::stoi("2147483648");
    } catch (const std::out_of_range&) {
        std::cout << " no";
    }
}
)cpp", "43 -7 15 255 31 31 15 11 -9000000000 9223372036854775807 4294967295 18446744073709551615 122 3.254 -1000 0.5 2.5 7 1 6.02e+23 invalid stoi invalid stoi range stoi invalid stoi stod stod big -2147483648 no"},
};
// clang-format on

}  // namespace

INSTANTIATE_TEST_SUITE_P(Strings, Samples, testing::ValuesIn(kSamples), row_name);
