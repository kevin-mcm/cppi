/// @file StreamsTest.cpp
/// @brief Tests of what a stream writes, std::stringstream, std::format and std::print.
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
    {"WidthsSidesAndFills", Standard::Cpp98, std::nullopt, R"cpp(
#include <iomanip>
#include <iostream>
#include <string>
int main() {
    std::cout << '[' << std::setw(6) << 42 << std::setw(3) << 'x' << std::setw(7) << "hen" << std::setw(6)
              << std::string("cow") << std::setw(2) << 12345 << "]\n";
    std::cout << std::left << '[' << std::setw(6) << 42 << std::setw(6) << "hen" << 7 << "]" << std::right
              << std::setfill('0') << std::setw(5) << 7 << std::setfill('.') << std::setw(8) << -1.5
              << std::setfill(' ') << '\n';
    std::cout << std::internal << std::setw(6) << -42 << '|' << std::setfill('*') << std::setw(7) << -2.5
              << std::setw(4) << true << std::endl;
    std::cout.width(5);
    std::cout.fill('-');
    std::cout << 3 << 4 << std::cout.fill() << std::cout.width();
}
)cpp", "[    42  x    hen   cow12345]\n[42    hen   7]00007....-1.5\n-   42|-***2.5***1\n----34-0"},
    {"NumbersWithDecimals", Standard::Cpp98, std::nullopt, R"cpp(
#include <iomanip>
#include <iostream>
int main() {
    double pi = 3.14159265358979;
    std::cout << pi << ' ' << std::setprecision(3) << pi << ' ' << std::fixed << pi << ' ' << std::setprecision(0) << pi
              << ' ' << std::setprecision(2) << 1234567.891 << ' ' << 0.005 << ' ' << std::scientific << pi << ' '
              << 12345.678 << ' ' << std::uppercase << 1e-10 << std::nouppercase << ' ';
    std::cout.unsetf(std::ios::floatfield);
    std::cout << std::setprecision(6) << pi * 1e9 << ' ' << std::showpoint << 1.5 << ' ' << 100.0 << ' ' << 0.5 << ' '
              << 0.0 << ' ' << 1e10 << std::noshowpoint << ' ' << std::showpos << 1.5 << 7 << 0 << -3 << std::noshowpos
              << ' ';
    std::cout.precision(10);
    std::cout << pi << ' ' << std::cout.precision() << ' ';
    std::cout.setf(std::ios::fixed, std::ios::floatfield);
    std::cout.precision(1);
    std::cout << 2.25 << ' ' << 2.35 << ' ' << float(0.1) << ' ' << 100 << ' ' << std::showpoint << std::setprecision(0)
              << 3.0;
}
)cpp", "3.14159 3.14 3.142 3 1234567.89 0.01 3.14e+00 1.23e+04 1.00E-10 3.14159e+09 1.50000 100.000 0.500000 0.00000 1.00000e+10 +1.5+7+0-3 3.141592654 10 2.2 2.4 0.1 100 3."},
    {"BasesAndBooleans", Standard::Cpp98, std::nullopt, R"cpp(
#include <iomanip>
#include <iostream>
int main() {
    std::cout << std::hex << 255 << ' ' << -1 << ' ' << 255u << ' ' << short(-1) << ' ' << -1L << ' ' << std::uppercase
              << 48879 << std::nouppercase << ' ' << std::showbase << 255 << ' ' << 0 << ' ' << std::oct << 8 << ' '
              << 0 << std::noshowbase << ' ' << 64 << std::dec << ' ' << 64 << ' ';
    std::cout << std::boolalpha << true << ' ' << false << ' ' << std::setw(6) << true << std::noboolalpha << true
              << ' ' << std::setbase(16) << 31 << std::setbase(10) << 31 << ' ' << std::showbase << std::internal
              << std::hex << std::setfill('0') << std::setw(8) << 255;
}
)cpp", "ff ffffffff ff ffff ffffffffffffffff BEEF 0xff 0 010 0 100 64 true false   true1 1f31 0x0000ff"},
    {"TheFlagsOfAStream", Standard::Cpp98, std::nullopt, R"cpp(
#include <iostream>
struct Keep {
    std::ios_base::fmtflags flags;
    Keep() : flags(std::cout.flags()) {}
    ~Keep() { std::cout.flags(flags); }
};
int main() {
    {
        Keep k;
        std::cout.setf(std::ios::hex, std::ios::basefield);
        std::cout.setf(std::ios_base::showbase | std::ios_base::uppercase);
        std::cout << 255 << ' ';
    }
    std::cout << 255 << ' ' << (std::cout.flags() == (std::ios::dec | std::ios::skipws)) << std::cout.good()
              << std::cout.fail() << !std::cout;
    std::ostream& out = std::cout;
    out.put('x').write("yz and", 2).flush();
    out << std::flush;
}
)cpp", "0XFF 255 1100xyz"},
    {"AProgramSOwnOperatorsAndManipulators", Standard::Cpp11, Feature::InitializerLists, R"cpp(
#include <iomanip>
#include <iostream>
#include <sstream>
#include <string>
struct Cow {
    std::string name;
    int milk;
};
std::ostream& operator<<(std::ostream& os, const Cow& c) {
    return os << std::setw(6) << std::left << c.name << std::right << std::setw(3) << c.milk;
}
std::istream& operator>>(std::istream& is, Cow& c) {
    return is >> c.name >> c.milk;
}
std::ostream& line(std::ostream& os) {
    return os << "--\n";
}
struct Money {
    int cents;
};
std::ostream& operator<<(std::ostream& os, Money m) {
    std::ostringstream s;
    s << m.cents / 100 << '.' << std::setfill('0') << std::setw(2) << m.cents % 100;
    return os << s.str();
}
int main() {
    Cow a{"Lola", 12};
    std::cout << a << line;
    std::istringstream in("Mia 7 Ana x");
    Cow b;
    while (in >> b) std::cout << b << line;
    std::cout << in.fail() << in.eof() << std::setw(8) << Money{1205} << '|';
    std::ostringstream all;
    all << a;
    std::cout << all.str().size();
}
)cpp", "Lola   12--\nMia     7--\n10   12.05|9"},
    {"Stringstream", Standard::Cpp98, std::nullopt, R"cpp(
#include <iostream>
#include <sstream>
#include <string>
int main() {
    std::stringstream s;
    s << "a " << 5 << ' ' << 2.5;
    std::string word;
    int n = 0;
    double d = 0;
    s >> word >> n >> d;
    std::cout << word << n << d << s.eof() << s.fail() << ' ';
    s >> n;
    std::cout << s.fail() << ' ';
    s.clear();
    s << " 77";
    s >> n;
    std::cout << n << s.str() << ' ';
    s.str("");
    s.clear();
    s << 1;
    std::cout << '[' << s.str() << ']';
    std::stringstream t("12 34");
    t << "9";
    std::cout << t.str() << ' ';
    std::ostringstream o("abc");
    o << 1;
    std::cout << o.str();
    o.str("x");
    o << "yz";
    std::cout << o.str() << ' ';
    std::ostringstream e("abc", std::ios::ate);
    e << 1;
    std::cout << e.str();
    std::stringstream h;
    h << std::hex << "ff 10";
    h >> n;
    std::cout << ' ' << n;
    h >> n;
    std::cout << ' ' << n;
    std::istringstream i("0x1f 17");
    i >> std::hex >> n;
    std::cout << ' ' << n;
    i >> std::oct >> n;
    std::cout << ' ' << n << ' ' << (i ? "ok" : "no");
}
)cpp", "a52.510 1 77a 5 2.5 77 [1]92 34 1bcyz abc1 255 16 31 15 ok"},
    {"NumbersThatAreNotThere", Standard::Cpp11, std::nullopt, R"cpp(
#include <iostream>
#include <sstream>
int main() {
    int n = 9;
    std::istringstream a("cow");
    a >> n;
    std::cout << n << a.fail() << a.bad() << a.good() << a.eof() << ' ';
    n = 9;
    std::istringstream b("3000000000");
    b >> n;
    std::cout << n << b.fail() << ' ';
    n = 9;
    std::istringstream c("12cows");
    std::string rest;
    c >> n >> rest;
    std::cout << n << rest << c.eof() << ' ';
    unsigned u = 1;
    std::istringstream d("-1");
    d >> u;
    std::cout << u << d.fail() << ' ';
    short s = 0;
    std::istringstream e("40000 5");
    e >> s;
    std::cout << s << e.fail() << ' ';
    std::istringstream f("  ");
    n = 9;
    f >> n;
    std::cout << n << f.eof() << f.fail() << ' ';
    bool t = false;
    std::istringstream g("1 true 5");
    g >> t;
    std::cout << t;
    t = false;
    g >> std::boolalpha >> t;
    std::cout << t;
    g >> std::noboolalpha >> t;
    std::cout << t << g.fail() << ' ';
    double x = 0;
    std::istringstream h("1.5e3,-.25 7. +2");
    char comma;
    h >> x >> comma;
    std::cout << x << comma;
    h >> x;
    std::cout << x;
    h >> x;
    std::cout << x;
    h >> x;
    std::cout << x;
    long l = 0;
    std::istringstream k("-9223372036854775808");
    k >> l;
    std::cout << ' ' << l << k.fail();
}
)cpp", "01000 21474836471 12cows1 42949672950 327671 911 1111 1500,-0.2572 -92233720368547758080"},
    {"LettersOfAStream", Standard::Cpp11, std::nullopt, R"cpp(
#include <iostream>
#include <sstream>
#include <string>
int main() {
    std::istringstream in("ab c\nd");
    char c;
    in.get(c);
    std::cout << c << static_cast<char>(in.peek()) << static_cast<char>(in.get());
    in >> c;
    std::cout << c << in.get();
    in.unget();
    std::cout << in.tellg();
    in.ignore();
    while (in.get(c)) std::cout << '<' << c << '>';
    std::cout << in.eof() << in.fail() << in.get() << ' ';
    std::istringstream more("one,two;three four");
    more.ignore(100, ',');
    std::string w;
    more >> w;
    std::cout << w << ' ';
    more >> std::ws;
    std::cout << static_cast<char>(more.peek());
    more.seekg(0);
    more >> std::noskipws >> c >> c;
    std::cout << c;
    more.clear();
    more.seekg(13);
    more >> c;
    std::cout << '[' << c << ']' << more.gcount();
    std::istringstream none("");
    std::cout << none.peek() << none.eof() << none.fail();
}
)cpp", "abbc104<d>11-1 two;three fn[ ]0-110"},
    {"Getline", Standard::Cpp11, Feature::RangeFor, R"cpp(
#include <iostream>
#include <sstream>
#include <string>
#include <vector>
std::vector<std::string> split(const std::string& text, char by) {
    std::vector<std::string> out;
    std::istringstream in(text);
    std::string part;
    while (std::getline(in, part, by)) out.push_back(part);
    return out;
}
int main() {
    std::stringstream in("first line\n\nthird 3\nlast");
    std::string line;
    int n = 0;
    while (std::getline(in, line)) std::cout << ++n << ':' << line.size() << line << '|';
    std::cout << in.eof() << in.fail() << ' ';
    for (const auto& p : split("a,b,,c,", ',')) std::cout << '[' << p << ']';
    std::istringstream mixed("5\nhello there");
    mixed >> n;
    std::getline(mixed, line);
    std::cout << n << line.empty();
    std::getline(mixed, line);
    std::cout << line;
    std::cout << !std::getline(mixed, line);
}
)cpp", "1:10first line|2:0|3:7third 3|4:4last|11 [a][b][][c]51hello there1"},
    {"IteratorsOfAStream", Standard::Cpp11, std::nullopt, R"cpp(
#include <algorithm>
#include <iostream>
#include <iterator>
#include <numeric>
#include <sstream>
#include <string>
#include <vector>
int main() {
    std::istringstream in("3 1 2");
    std::vector<int> v((std::istream_iterator<int>(in)), std::istream_iterator<int>());
    std::sort(v.begin(), v.end());
    std::copy(v.begin(), v.end(), std::ostream_iterator<int>(std::cout, " "));
    std::istringstream text("the red barn");
    std::vector<std::string> words{std::istream_iterator<std::string>(text), std::istream_iterator<std::string>()};
    std::cout << words.size() << words[2];
    std::istringstream sum("1 2 3 4");
    std::cout << std::accumulate(std::istream_iterator<int>(sum), {}, 0);
}
)cpp", "1 2 3 3barn10"},
    {"CerrAndClog", Standard::Cpp98, std::nullopt, R"cpp(
#include <iostream>
int main() {
    std::cerr << "wrong " << 1 << std::endl;
    std::clog << "note\n";
    std::ios::sync_with_stdio(false);
    std::cout << "out";
}
)cpp", "wrong 1\nnote\nout"},
    {"Format", Standard::Cpp20, std::nullopt, R"cpp(
#include <format>
#include <iostream>
#include <string>
#include <string_view>
int main() {
    std::string name = "Lola";
    std::cout << std::format("{} gives {} litres", name, 12) << '|' << std::format("{1}-{0}-{1}", 'a', "b") << '|'
              << std::format("{{}} {{{}}}", 5) << '|' << std::format("no values") << '|'
              << std::format("{}{}{}{}", true, 2.5, std::string_view("view"), -7L) << '|' << std::format("") << '\n';
    std::cout << std::format("[{:5}] [{:<5}] [{:>5}] [{:^5}] [{:*^7}] [{:05}] [{:+}] [{: }] [{:+05}]", 42, 42, 42, 42,
                             42, -42, 42, 42, 42)
              << '\n'
              << std::format("[{:6}] [{:>6}] [{:^6}] [{:-<6}] [{:.2}] [{:6.3}] [{:s}]", "hen", "hen", "hen", "hen",
                             "hen", "chicken", name)
              << '\n';
    std::cout << std::format("{:x} {:X} {:#x} {:b} {:#b} {:o} {:#o} {:c} {:d} {:#010x} {:x}", 255, 255, 255, 5, 5, 8, 8,
                             65, 'a', 255, -255)
              << '\n'
              << std::format("{:{}} {:>{}} {:.{}f} {:{}.{}f}", 7, 4, "x", 3, 3.14159, 2, 2.5, 8, 3);
}
)cpp", "Lola gives 12 litres|b-a-b|{} {5}|no values|true2.5view-7|\n[   42] [42   ] [   42] [ 42  ] [**42***] [-0042] [+42] [ 42] [+0042]\n[hen   ] [   hen] [ hen  ] [hen---] [he] [chi   ] [Lola]\nff FF 0xff 101 0b101 10 010 A 97 0x000000ff -ff\n   7   x 3.14    2.500"},
    {"FormatOfNumbersWithDecimals", Standard::Cpp20, std::nullopt, R"cpp(
#include <format>
#include <iostream>
int main() {
    double x = 3.14159;
    std::cout << std::format("{} {:.2f} {:8.3f} {:<8.1f}| {:e} {:.3e} {:g} {:G} {:+.1f} {:08.2f} {:.0f} {:E}", x, x, x,
                             x, x, 12345.678, 1e-10, 1e-10, x, -x, 2.5, x)
              << '\n'
              << std::format("{} {} {} {} {} {}", 1.0, 0.1, 1e21, 1e-7, 100000.0, 123456789.0)
              << std::format(" {} {:f} {}", 1.5f, 1.5f, 0.1 + 0.2)
              << std::format(" {} {:05} {:F}", 1.0 / 0.0, -1.0 / 0.0, 1.0 / 0.0);
}
)cpp", "3.14159 3.14    3.142 3.1     | 3.141590e+00 1.235e+04 1e-10 1E-10 +3.1 -0003.14 2 3.141590E+00\n1 0.1 1e+21 1e-07 1e+05 123456789 1.5 1.500000 0.30000000000000004 inf  -inf INF"},
    {"FormatOfBooleansLettersAndWholeNumbers", Standard::Cpp20, std::nullopt, R"cpp(
#include <format>
#include <iostream>
#include <iterator>
#include <string>
int main() {
    std::cout << std::format("{:6}|{:>6}|{:d}|{:3}|{:>3}|{:x}", true, false, true, 'z', 'z', 'z')
              << std::format(" {} {} {} {}", 18446744073709551615ull, -9223372036854775807ll - 1, 4000000000u,
                             static_cast<short>(-5))
              << ' ';
    std::string s = "> ";
    std::format_to(std::back_inserter(s), "{}+{}", 1, 2);
    std::cout << s << std::formatted_size("{:10}", 1);
    const char* text = "pointer";
    char letters[] = "array";
    std::cout << std::format(" {} {}", text, letters);
}
)cpp", "true  | false|1|z  |  z|7a 18446744073709551615 -9223372036854775808 4000000000 -5 > 1+210 pointer array"},
    {"AFormatterForAClass", Standard::Cpp20, std::nullopt, R"cpp(
#include <format>
#include <iostream>
#include <string>
struct Point {
    int x, y;
};
template <>
struct std::formatter<Point> {
    constexpr auto parse(std::format_parse_context& ctx) { return ctx.begin(); }
    auto format(const Point& p, std::format_context& ctx) const {
        return std::format_to(ctx.out(), "({}, {})", p.x, p.y);
    }
};
enum class Crop { Corn, Hay };
template <>
struct std::formatter<Crop> : std::formatter<std::string> {
    auto format(Crop c, std::format_context& ctx) const {
        return std::formatter<std::string>::format(c == Crop::Corn ? "corn" : "hay", ctx);
    }
};
struct Temperature {
    double value;
};
template <>
struct std::formatter<Temperature> {
    char unit = 'C';
    constexpr auto parse(std::format_parse_context& ctx) {
        auto i = ctx.begin();
        if (i != ctx.end() && (*i == 'C' || *i == 'F')) unit = *i++;
        return i;
    }
    auto format(const Temperature& t, std::format_context& ctx) const {
        return std::format_to(ctx.out(), "{:.1f}{}", unit == 'C' ? t.value : t.value * 2 + 30, unit);
    }
};
int main() {
    std::cout << std::format("{} and {}", Point{1, 2}, Point{3, 4})
              << std::format(" [{:>6}] [{:<6}]", Crop::Hay, Crop::Corn)
              << std::format(" {} {:F}", Temperature{20.5}, Temperature{20.5});
}
)cpp", "(1, 2) and (3, 4) [   hay] [corn  ] 20.5C 71.0F"},
    {"PrintAndPrintln", Standard::Cpp23, std::nullopt, R"cpp(
#include <format>
#include <iostream>
#include <print>
int main() {
    std::print("{} + {} = {}\n", 1, 2, 1 + 2);
    std::println("{:>5}|{:<5}|", "a", "b");
    std::println();
    std::print(std::cout, "{}", 'x');
    std::println(std::cout, "{}!", "y");
    std::println("100%");
}
)cpp", "1 + 2 = 3\n    a|b    |\n\nxy!\n100%\n"},
    {"AWrongTextOfFormat", Standard::Cpp20, std::nullopt, R"cpp(
#include <format>
#include <iostream>
int main() {
    try {
        int zero = 0;
        std::cout << std::format("{:{}}", 1, -1 + zero);
    } catch (const std::format_error& e) {
        std::cout << "bad width";
    }
}
)cpp", "bad width"},
};
// clang-format on

}  // namespace

INSTANTIATE_TEST_SUITE_P(Streams, Samples, testing::ValuesIn(kSamples), row_name);
