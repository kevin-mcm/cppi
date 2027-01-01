/// @file PreprocessorTest.cpp
/// @brief Tests of the preprocessor: macros, conditional code, the macros of
/// the standard headers, and where its mistakes and those of the code that the
/// macros write are reported.
///
/// @author kevin-mcm
/// @date 2027-01-01

#include "parse/Preprocessor.hpp"

#include "support/ProgramRunner.hpp"

#include <gtest/gtest.h>

#include <algorithm>
#include <cctype>
#include <string>
#include <string_view>
#include <vector>

using namespace cppi;
using cppi_test::Calls;
using cppi_test::compile_error;
using cppi_test::output;
using cppi_test::printed;
using cppi_test::run;
using cppi_test::runtime_error;
using cppi_test::standard;

namespace {

const Options cpp11 = standard(Standard::Cpp11);
const Options cpp17 = standard(Standard::Cpp17);
const Options cpp20 = standard(Standard::Cpp20);
const Options cpp23 = standard(Standard::Cpp23);

/// What the parser reads of a program, without white space.
std::string expanded(std::string_view source, Options options = cpp20) {
    const auto result = parse::Preprocessor(options).process(source);
    for (const auto& d : result.diagnostics) {
        ADD_FAILURE() << to_debug_string(d);
    }
    std::string out;
    std::ranges::copy_if(result.text, std::back_inserter(out),
                         [](char c) { return std::isspace(static_cast<unsigned char>(c)) == 0; });
    return out;
}

/// The codes of everything reported when a program is compiled.
std::vector<DiagCode> codes(std::string_view source, Options options = cpp20) {
    std::vector<DiagCode> out;
    for (const auto& d : run(source, options).compiled.diagnostics) {
        out.push_back(d.code);
    }
    return out;
}

/// The first diagnostic of a program.
Diagnostic first(std::string_view source, Options options = cpp20) {
    const auto r = run(source, options);
    if (r.compiled.diagnostics.empty()) {
        ADD_FAILURE() << "nothing reported: " << source;
        return {};
    }
    return r.compiled.diagnostics.front();
}

/// Where `text` is in `source`, the last time it appears.
SourceRange place(std::string_view source, std::string_view text) {
    const std::size_t at = source.rfind(text);
    SourceLocation begin{1, 1};
    for (const char c : source.substr(0, at)) {
        begin = c == '\n' ? SourceLocation{begin.line + 1, 1} : SourceLocation{begin.line, begin.column + 1};
    }
    SourceLocation end = begin;
    for (const char c : text) {
        end = c == '\n' ? SourceLocation{end.line + 1, 1} : SourceLocation{end.line, end.column + 1};
    }
    return {begin, end};
}

/// A range as "line:column-line:column", for readable failures.
std::string shown(SourceRange r) {
    return std::to_string(r.begin.line) + ":" + std::to_string(r.begin.column) + "-" + std::to_string(r.end.line) +
           ":" + std::to_string(r.end.column);
}

}  // namespace

// =============================================================================
// Macros
// =============================================================================

TEST(Preprocessor, AMacroIsReplacedByWhatItStandsFor) {
    EXPECT_EQ(output("#define STEPS 3\ntake_int(STEPS);"), Calls{"take_int(3)"});
    EXPECT_EQ(output("#define STEPS 3\n#define TWICE STEPS + STEPS\ntake_int(2 * TWICE);"), Calls{"take_int(9)"});
    // It is replaced where it is used: what it stands for can come later.
    EXPECT_EQ(output("#define A B\n#define B 5\ntake_int(A);\n#undef B\n#define B 6\ntake_int(A);"),
              (Calls{"take_int(5)", "take_int(6)"}));
    // It can be any piece of a program.
    EXPECT_EQ(output("#define FOREVER for (;;)\n#define DONE break;\nint n = 0;\nFOREVER { n++; if (n == 4) DONE }\n"
                     "take_int(n);"),
              Calls{"take_int(4)"});
    EXPECT_EQ(output("#define NOTHING\nNOTHING take_int(1) NOTHING; NOTHING"), Calls{"take_int(1)"});
}

TEST(Preprocessor, OnlyWholeNamesAreReplaced) {
    EXPECT_EQ(printed("#define HAY 5\nint HAYS = 1; int THE_HAY = 2;\n"
                      "std::cout << \"HAY\" << 'H' << HAYS << THE_HAY << HAY; // HAY\n/* HAY */"),
              "HAYH125");
}

TEST(Preprocessor, AMacroCanTakeArguments) {
    EXPECT_EQ(output("#define SQUARE(x) ((x) * (x))\ntake_int(SQUARE(1 + 2));"), Calls{"take_int(9)"});
    // Without its parentheses, an argument mixes with what surrounds it.
    EXPECT_EQ(output("#define SQUARE(x) x * x\ntake_int(SQUARE(1 + 2));"), Calls{"take_int(5)"});
    EXPECT_EQ(output("#define MAX(a, b) ((a) < (b) ? (b) : (a))\ntake_int(MAX(MAX(4, 9), 7));"), Calls{"take_int(9)"});
    // Commas inside parentheses do not separate arguments; white space and lines do not matter.
    EXPECT_EQ(output("#define FIRST(a, b) a\nint sum(int a, int b) { return a + b; }\n"
                     "take_int(FIRST (sum(1, 2),\n    sum(3,\n 4))); take_int(FIRST(5, ));"),
              (Calls{"take_int(3)", "take_int(5)"}));
    EXPECT_EQ(output("#define FIVE() 5\ntake_int(FIVE());"), Calls{"take_int(5)"});
    // Without arguments it is an ordinary name.
    EXPECT_EQ(output("#define hay(x) 0\nint hay = 3;\ntake_int(hay); take_int(hay (1));"),
              (Calls{"take_int(3)", "take_int(0)"}));
}

TEST(Preprocessor, AMacroThatNamesItselfStops) {
    EXPECT_EQ(output("int hay = 2;\n#define hay (hay + 1)\ntake_int(hay);"), Calls{"take_int(3)"});
    EXPECT_EQ(expanded("#define a b + 1\n#define b a + 2\na; b;"), "a+2+1;b+1+2;");
}

TEST(Preprocessor, AnArgumentCanBecomeText) {
    EXPECT_EQ(printed("#define SHOW(x) std::cout << #x \" = \" << (x) << std::endl\nint hay = 4;\nSHOW(hay  *  2);"),
              "hay * 2 = 8\n");
    EXPECT_EQ(printed("#define TEXT(x) #x\nstd::cout << TEXT(say(\"a\\n\", '\"'));"), "say(\"a\\n\", '\"')");
    // The operand of # is not replaced: another macro in between does it.
    EXPECT_EQ(printed("#define TEXT(x) #x\n#define VALUE(x) TEXT(x)\n#define LEVEL 7\n"
                      "std::cout << TEXT(LEVEL) << VALUE(LEVEL);"),
              "LEVEL7");
    // The white space around what becomes nothing stays, as in compilers.
    EXPECT_EQ(printed("#define TEXT(x) #x\n#define VALUE(x) TEXT(x)\n#define NONE\n#define PUT(x) [x x]\n"
                      "std::cout << VALUE(a NONE b[NONE c NONE]) << VALUE(PUT());"),
              "a b[ c ][ ]");
}

TEST(Preprocessor, PiecesCanBeJoined) {
    EXPECT_EQ(
        output("#define FIELD(name, n) name ## n\nint row1 = 5;\ntake_int(FIELD(row, 1)); take_int(FIELD(1, 2));"),
        (Calls{"take_int(5)", "take_int(12)"}));
    EXPECT_EQ(output("#define GETTER(type, name) type get_ ## name() { return name; }\nint hay = 3;\nGETTER(int, hay)\n"
                     "take_int(get_hay());"),
              Calls{"take_int(3)"});
}

TEST(Preprocessor, AMacroCanTakeAnyNumberOfArguments) {
    EXPECT_EQ(output("#define CALL(f, ...) f(__VA_ARGS__)\nint sum(int a, int b) { return a + b; }\n"
                     "take_int(CALL(sum, 1, 2));",
                     cpp11),
              Calls{"take_int(3)"});
    EXPECT_EQ(expanded("#define F(...) f(0 __VA_OPT__(,) __VA_ARGS__)\n#define EMPTY\nF(a, b, c) F() F(EMPTY)"),
              "f(0,a,b,c)f(0)f(0)");
    EXPECT_EQ(expanded("#define G(X, ...) f(0, X __VA_OPT__(,) __VA_ARGS__)\nG(a, b, c) G(a, ) G(a)"),
              "f(0,a,b,c)f(0,a)f(0,a)");
    EXPECT_EQ(expanded("#define S(name, ...) T name __VA_OPT__(= { __VA_ARGS__ })\nS(foo); S(bar, 1, 2);"),
              "Tfoo;Tbar={1,2};");
    EXPECT_EQ(expanded("#define H(X, Y, ...) __VA_OPT__(X ## Y,) __VA_ARGS__\nH(a, b, c, d)"), "ab,c,d");
    EXPECT_EQ(expanded("#define H(X, ...) #__VA_OPT__(X##X X##X)\nH(, 0)"), "\"\"");
    EXPECT_EQ(expanded("#define H(X, ...) __VA_OPT__(a X ## X) ## b\nH(, 1)"), "ab");
    EXPECT_EQ(expanded("#define A(...) __VA_OPT__()/**/__VA_OPT__()\n#define B(X) a ## X ## b\n#define C(X) B(X)\n"
                       "C(A())"),
              "ab");
    // What compilers do with ", ## __VA_ARGS__": without arguments, the comma goes away.
    EXPECT_EQ(expanded("#define L(f, ...) print(f, ## __VA_ARGS__)\nL(\"a\") L(\"b\", 1, 2)"),
              "print(\"a\")print(\"b\",1,2)");
}

TEST(Preprocessor, TheExamplesOfTheStandardGiveWhatItSays) {
    EXPECT_EQ(expanded(R"(#define x       3
#define f(a)    f(x * (a))
#undef  x
#define x       2
#define g       f
#define z       z[0]
#define h       g(~
#define m(a)    a(w)
#define w       0,1
#define t(a)    a
#define p()     int
#define q(x)    x
#define r(x,y)  x ## y
#define str(x)  # x
f(y+1) + f(f(z)) % t(t(g)(0) + t)(1);
g(x+(3,4)-w) | h 5) & m
      (f)^m(m);
p() i[q()] = { q(1), r(2,3), r(4,), r(,5), r(,) };
char c[2][6] = { str(hello), str() };)"),
              "f(2*(y+1))+f(2*(f(2*(z[0]))))%f(2*(0))+t(1);"
              "f(2*(2+(3,4)-0,1))|f(2*(~5))&f(2*(0,1))^m(0,1);"
              "inti[]={1,23,4,5,};"
              "charc[2][6]={\"hello\",\"\"};");
    EXPECT_EQ(expanded(R"(#define str(s)      # s
#define xstr(s)     str(s)
#define debug(s, t) printf("x" # s "= %d, x" # t "= %s", \
               x ## s, x ## t)
#define INCFILE(n)  vers ## n
#define glue(a, b)  a ## b
#define xglue(a, b) glue(a, b)
#define HIGHLOW     "hello"
#define LOW         LOW ", world"
debug(1, 2);
fputs(str(strncmp("abc\0d", "abc", '\4')        // this goes away
    == 0) str(: @\n), s);
xstr(INCFILE(2).h)
glue(HIGH, LOW);
xglue(HIGH, LOW))"),
              R"(printf("x""1""=%d,x""2""=%s",x1,x2);)"
              R"(fputs("strncmp(\"abc\\0d\",\"abc\",'\\4')==0"":@\n",s);)"
              R"("vers2.h""hello";"hello"",world")");
    EXPECT_EQ(expanded(R"(#define t(x,y,z) x ## y ## z
int j[] = { t(1,2,3), t(,4,5), t(6,,7), t(8,9,),
  t(10,,), t(,11,), t(,,12), t(,,) };)"),
              "intj[]={123,45,67,89,10,11,12,};");
    EXPECT_EQ(expanded(R"(#define hash_hash # ## #
#define mkstr(a) # a
#define in_between(a) mkstr(a)
#define join(c, d) in_between(c hash_hash d)
char p[] = join(x, y);)"),
              "charp[]=\"x##y\";");
}

TEST(Preprocessor, PiecesThatMeetDoNotBecomeOne) {
    EXPECT_EQ(output("#define MINUS -\n#define LESS(x) -x\nint a = 5;\ntake_int(-MINUS a); take_int(LESS(-1)); "
                     "take_int(MINUS-a);"),
              (Calls{"take_int(5)", "take_int(1)", "take_int(5)"}));
    EXPECT_EQ(output("#define L 3\n#define PLUS +\nint a = 1;\ntake_int(a PLUS+ L);"), Calls{"take_int(4)"});
}

TEST(Preprocessor, AWholeOperatorStaysWhole) {
    EXPECT_EQ(
        output("#define ADDER struct Adder { int operator()(int a, int b) { return a + b; } int operator[](int i) "
               "{ return i; } };\nADDER\nAdder add; take_int(add(1, 2)); take_int(add[3]);"),
        (Calls{"take_int(3)", "take_int(3)"}));
}

// =============================================================================
// Conditional code
// =============================================================================

TEST(Preprocessor, OnlyTheChosenCodeIsCompiled) {
    const std::string program =
        "#if LEVEL > 2\ntake_int(3);\n#elif LEVEL == 2\ntake_int(2);\n#elif defined(LEVEL)\ntake_int(1);\n"
        "#else\ntake_int(0);\n#endif\n";
    EXPECT_EQ(output(program), Calls{"take_int(0)"});
    EXPECT_EQ(output("#define LEVEL 1\n" + program), Calls{"take_int(1)"});
    EXPECT_EQ(output("#define LEVEL 2\n" + program), Calls{"take_int(2)"});
    EXPECT_EQ(output("#define LEVEL 9\n" + program), Calls{"take_int(3)"});
    EXPECT_EQ(
        output("#define FAST\n#ifdef FAST\ntake_int(1);\n#else\ntake_int(2);\n#endif\n#ifndef FAST\ntake_int(3);\n"
               "#endif"),
        Calls{"take_int(1)"});
}

TEST(Preprocessor, CodeThatIsLeftOutCanBeAnything) {
    EXPECT_EQ(
        output("#if 0\nit's \"broken\n#frob\n#if x y z\n#else\n#endif\n#elif 1\ntake_int(1);\n#elif 1 +\n#else\n$$\n"
               "#endif\ntake_int(2);"),
        (Calls{"take_int(1)", "take_int(2)"}));
    // An include guard.
    EXPECT_EQ(output("#ifndef FARM_H\n#define FARM_H\nint hay = 1;\n#endif\n#ifndef FARM_H\n#define FARM_H\n"
                     "int hay = 2;\n#endif\ntake_int(hay);"),
              Calls{"take_int(1)"});
}

TEST(Preprocessor, AConditionIsACalculation) {
    const auto holds = [](std::string_view condition, Options options = cpp20) {
        const auto text = "#if " + std::string(condition) + "\nyes\n#else\nno\n#endif";
        return expanded(text, options) == "yes";
    };
    EXPECT_TRUE(holds("2 + 3 * 4 == 14 && (2 + 3) * 4 == 20"));
    EXPECT_TRUE(holds("7 / 2 == 3 && 7 % 4 == 3 && -7 / 2 == -3"));
    EXPECT_TRUE(holds("1 << 4 == 16 && 256 >> 4 == 16"));
    EXPECT_TRUE(holds("(6 & 3) == 2 && (6 | 3) == 7 && (6 ^ 3) == 5 && ~0 == -1"));
    EXPECT_TRUE(holds("!0 && !(1 > 2) && 1 >= 1 && 1 <= 1 && 1 != 2"));
    EXPECT_TRUE(holds("(1 ? 2 : 3) == 2 && (0 ? 2 : 3) == 3"));
    EXPECT_TRUE(holds("0x10 == 16 && 010 == 8 && 0b11 == 3 && 1'000 == 1000 && 10UL == 10 && 'A' == 65"));
    EXPECT_TRUE(holds("-1 > 0u"));  // the minus one becomes a huge number without sign, as in C++
    EXPECT_TRUE(holds("true && !false && unknown == 0"));
    EXPECT_TRUE(holds("not 0 and (0 or 1)"));
    // What does not decide is not calculated.
    EXPECT_TRUE(holds("!(defined(N) && 10 / N > 2)"));
    EXPECT_TRUE(holds("1 || 1 / 0"));
    EXPECT_TRUE(holds("defined __cplusplus && !defined(HAY)"));
    EXPECT_TRUE(holds("__has_include(<vector>) && !__has_include(<windows.h>) && !__has_include(\"farm.h\")", cpp17));
    EXPECT_EQ(codes("#if 1 / 0\n#endif"), std::vector{DiagCode::NotConstant});
    EXPECT_EQ(codes("#if 2.5\n#endif"), std::vector{DiagCode::NotConstant});
    EXPECT_EQ(codes("#if\n#endif"), std::vector{DiagCode::InvalidDirective});
    EXPECT_EQ(codes("#if (1\n#endif"), std::vector{DiagCode::InvalidDirective});
    EXPECT_EQ(codes("#if 1 2\n#endif"), std::vector{DiagCode::InvalidDirective});
    EXPECT_EQ(codes("#if defined\n#endif"), std::vector{DiagCode::InvalidDirective});
}

TEST(Preprocessor, TheProgramKnowsItsStandard) {
    const auto of = [](Standard s) { return output("take_long(__cplusplus);", standard(s)).front(); };
    EXPECT_EQ(of(Standard::Cpp98), "take_long(199711)");
    EXPECT_EQ(of(Standard::Cpp11), "take_long(201103)");
    EXPECT_EQ(of(Standard::Cpp14), "take_long(201402)");
    EXPECT_EQ(of(Standard::Cpp17), "take_long(201703)");
    EXPECT_EQ(of(Standard::Cpp20), "take_long(202002)");
    EXPECT_EQ(of(Standard::Cpp23), "take_long(202302)");
}

TEST(Preprocessor, TheProgramKnowsItsPlace) {
    EXPECT_EQ(
        printed(
            "#define HERE std::cout << __FILE__ << ':' << __LINE__ << ' '\nHERE;\n\n\nHERE; std::cout <<\n__LINE__;"),
        "main.cpp:2 main.cpp:5 6");
}

// =============================================================================
// Headers
// =============================================================================

TEST(Preprocessor, TheStandardMacrosComeWithTheirHeader) {
    EXPECT_EQ(
        output("#include <climits>\ntake_int(INT_MAX); take_int(INT_MIN); take_int(CHAR_BIT); take_long(LONG_MAX); "
               "take_long(LONG_MIN); take_bool(UINT_MAX == 4294967295u);"),
        (Calls{"take_int(2147483647)", "take_int(-2147483648)", "take_int(8)", "take_long(9223372036854775807)",
               "take_long(-9223372036854775808)", "take_bool(true)"}));
    EXPECT_EQ(compile_error("take_int(INT_MAX);"), DiagCode::UnknownIdentifier);
    EXPECT_EQ(output("#include <cstdlib>\nint main() { take_int(EXIT_FAILURE); return EXIT_SUCCESS; }"),
              Calls{"take_int(1)"});
    // A program that does not ask for them keeps its own.
    EXPECT_EQ(output("void assert(bool b) { take_bool(b); }\nint INT_MAX = 3;\nassert(INT_MAX == 3);"),
              Calls{"take_bool(true)"});
    EXPECT_EQ(output("#include <climits>\n#define INT_MAX 7\ntake_int(INT_MAX);"), Calls{"take_int(7)"});
}

TEST(Preprocessor, AnAssertionStopsTheProgramAtItsLine) {
    const std::string program = "#include <cassert>\nint hay = 2;\nassert(hay == 2);\ntake_int(1);\nassert(hay > 2);\n";
    const auto error = runtime_error(program);
    EXPECT_EQ(error.code, DiagCode::AssertionFailed);
    EXPECT_EQ(error.arg_text("condition"), "hay > 2");
    EXPECT_EQ(error.range.begin.line, 5U);
    EXPECT_EQ(output("#define NDEBUG\n" + program), Calls{"take_int(1)"});
}

TEST(Preprocessor, AnAssertionCanRunWhileCompiling) {
    const std::string half = "#include <cassert>\nconstexpr int half(int n) { assert(n % 2 == 0); return n / 2; }\n";
    EXPECT_EQ(output(half + "int cells[half(6)];\nstatic_assert(half(8) == 4);\ntake_int(sizeof(cells) / sizeof(int));",
                     standard(Standard::Cpp20)),
              Calls{"take_int(3)"});
    EXPECT_EQ(compile_error(half + "int cells[half(7)];", standard(Standard::Cpp20)), DiagCode::NotConstant);
}

TEST(Preprocessor, OtherHeadersAreAcceptedAndChangeNothing) {
    EXPECT_EQ(output("#include <vector>\n#include <whatever.h>\n#include \"farm.h\"\n#pragma once\ntake_int(1);"),
              Calls{"take_int(1)"});
}

// =============================================================================
// Mistakes
// =============================================================================

TEST(Preprocessor, AnUnknownDirectiveSuggestsTheOneThatWasMeant) {
    const std::string program = "\n  #defin HAY 3\n";
    const auto d = first(program);
    EXPECT_EQ(d.code, DiagCode::UnknownDirective);
    EXPECT_EQ(d.arg_text("name"), "defin");
    EXPECT_EQ(d.arg_text("suggestion"), "define");
    EXPECT_EQ(shown(d.range), shown(place(program, "defin")));
    EXPECT_EQ(first("#frobnicate").arg("suggestion"), nullptr);
}

TEST(Preprocessor, ADirectiveThatIsWrittenWrongIsReported) {
    for (const std::string_view line : {"#define",
                                        "#define 3",
                                        "#define \"a\"",
                                        "#define F(a",
                                        "#define F(a b) a",
                                        "#define F(3) a",
                                        "#define F(a,) a",
                                        "#define F(a, a) a",
                                        "#define F(..., a) a",
                                        "#define F(a) #b",
                                        "#define A ## b",
                                        "#define A b ##",
                                        "#define __LINE__ 3",
                                        "#define defined 3",
                                        "#define __VA_ARGS__ 3",
                                        "#define A __VA_ARGS__",
                                        "#undef",
                                        "#undef 3",
                                        "#undef __cplusplus",
                                        "#undef A B",
                                        "#ifdef\n#endif",
                                        "#ifdef 3\n#endif",
                                        "#ifndef A B\n#endif"}) {
        SCOPED_TRACE(line);
        const auto d = first(line);
        EXPECT_EQ(d.code, DiagCode::InvalidDirective);
        EXPECT_EQ(d.arg_text("directive"), line.substr(1, line.find_first_of(" \n") - 1));
        EXPECT_EQ(shown(d.range), shown(place(line, line.substr(0, line.find('\n')))));
    }
}

TEST(Preprocessor, ConditionsOpenAndClose) {
    const std::string open = "#if 1\n#ifdef A\n#endif\ntake_int(1);";
    EXPECT_EQ(first(open).code, DiagCode::UnterminatedConditional);
    EXPECT_EQ(first(open).arg_text("directive"), "if");
    EXPECT_EQ(shown(first(open).range), shown(place(open, "#if 1")));
    for (const std::string_view line :
         {"#endif", "#else", "#elif 1", "#if 1\n#else\n#else\n#endif", "#if 1\n#else\n#elif 1\n#endif"}) {
        SCOPED_TRACE(line);
        EXPECT_EQ(first(line).code, DiagCode::UnmatchedDirective);
    }
    EXPECT_EQ(first("#endif").arg_text("directive"), "endif");
}

TEST(Preprocessor, AMacroAsksForItsArguments) {
    const std::string program = "#define MAX(a, b) a\nint x = MAX(1);";
    const auto few = first(program);
    EXPECT_EQ(few.code, DiagCode::ArgumentCountMismatch);
    EXPECT_EQ(few.arg_text("function"), "MAX");
    EXPECT_EQ(few.arg_text("expected"), "2");
    EXPECT_EQ(few.arg_text("actual"), "1");
    EXPECT_EQ(shown(few.range), shown(place(program, "MAX(1)")));
    EXPECT_EQ(first("#define MAX(a, b) a\nint x = MAX(1, 2, 3);").arg_text("actual"), "3");
    EXPECT_EQ(first("#define ONE() 1\nint x = ONE(1);").arg_text("expected"), "0");
    EXPECT_EQ(first("#define F(a, b, ...) a\nint x = F(1);").arg_text("expected"), "2");

    const std::string open = "#define MAX(a, b) a\nint x = MAX(1, (2);\nint y = 3;";
    const auto d = first(open);
    EXPECT_EQ(d.code, DiagCode::UnclosedMacroCall);
    EXPECT_EQ(d.arg_text("macro"), "MAX");
    EXPECT_EQ(shown(d.range), shown(place(open, "MAX")));
}

TEST(Preprocessor, AMacroIsDefinedOnce) {
    EXPECT_TRUE(run("#define A 1 + 2\n#define A   1  +  2\ntake_int(A);").compiled.diagnostics.empty());
    const std::string program = "#define A 1\n#define A 2\ntake_int(A);";
    EXPECT_EQ(first(program).code, DiagCode::Redefinition);
    EXPECT_EQ(first(program).arg_text("name"), "A");
    EXPECT_EQ(shown(first(program).range), shown(SourceRange{{2, 9}, {2, 10}}));
    EXPECT_EQ(first("#define A(x) x\n#define A(y) y").code, DiagCode::Redefinition);
    EXPECT_EQ(output("#define A 1\n#undef A\n#define A 2\n#undef NEVER\ntake_int(A);"), Calls{"take_int(2)"});
}

TEST(Preprocessor, WhatCannotBeJoinedIsReported) {
    const std::string program = "#define JOIN(a, b) a ## b\nint x = 1 JOIN(+, x);";
    const auto d = first(program);
    EXPECT_EQ(d.code, DiagCode::InvalidPaste);
    EXPECT_EQ(d.arg_text("left"), "+");
    EXPECT_EQ(d.arg_text("right"), "x");
    EXPECT_EQ(shown(d.range), shown(place(program, "JOIN(+, x)")));
}

TEST(Preprocessor, TheProgramCanStopItsOwnCompilation) {
    const std::string program = "#if __cplusplus < 202002L\n#  error this needs \"C++20\" or later\n#endif";
    const auto d = first(program, cpp17);
    EXPECT_EQ(d.code, DiagCode::DirectiveMessage);
    EXPECT_EQ(d.severity, Severity::Error);
    EXPECT_EQ(d.arg_text("message"), "this needs \"C++20\" or later");
    EXPECT_TRUE(codes(program, cpp20).empty());

    const auto warned = run("#warning half done\ntake_int(1);");
    ASSERT_EQ(warned.compiled.diagnostics.size(), 1U);
    EXPECT_EQ(warned.compiled.diagnostics[0].severity, Severity::Warning);
    EXPECT_EQ(warned.compiled.diagnostics[0].arg_text("message"), "half done");
    EXPECT_EQ(warned.calls, Calls{"take_int(1)"});
}

TEST(Preprocessor, EachStandardHasItsOwnDirectives) {
    const auto needs = [](std::string_view source, Options options) {
        const auto d = first(source, options);
        EXPECT_EQ(d.code, DiagCode::FeatureRequiresStandard) << source;
        return d.arg_text("feature") + " " + d.arg_text("required");
    };
    EXPECT_EQ(needs("#define LOG(...) 1", {}), "variadic-macros C++11");
    EXPECT_EQ(needs("#define LOG(...) f(0 __VA_OPT__(,) __VA_ARGS__)", cpp17), "va-opt C++20");
    EXPECT_EQ(needs("#if 0\n#elifdef A\n#endif", cpp20), "elifdef C++23");
    EXPECT_EQ(
        output(
            "#define B\n#if 0\n#elifdef A\ntake_int(1);\n#elifndef B\ntake_int(2);\n#elifdef B\ntake_int(3);\n#endif",
            cpp23),
        Calls{"take_int(3)"});
}

TEST(Preprocessor, TheGameCanLockIt) {
    Options locked;
    locked.locked.add(Feature::Preprocessor);
    const std::string program = "#include <vector>\n#define A 1\ntake_int(A);";
    const auto r = run(program, locked);
    ASSERT_EQ(r.compiled.diagnostics.size(), 2U);
    for (const auto& d : r.compiled.diagnostics) {
        EXPECT_EQ(d.code, DiagCode::FeatureLocked);
        EXPECT_EQ(d.arg_text("feature"), "preprocessor");
    }
    EXPECT_EQ(shown(r.compiled.diagnostics[1].range), shown(place(program, "#define A 1")));
    EXPECT_EQ(first("take_int(__LINE__);", locked).code, DiagCode::FeatureLocked);
    EXPECT_EQ(first("#include <vector>\ntake_int(1);", locked).code, DiagCode::FeatureLocked);
    EXPECT_EQ(output("take_int(1);", locked), Calls{"take_int(1)"});
}

// =============================================================================
// Places
// =============================================================================

TEST(Preprocessor, WhatAMacroWroteIsReportedWhereItIsUsed) {
    const std::string program =
        "#define TWICE(x) ((x) + missing)\n\nint a = 1; take_int(TWICE(a)); take_int(lost);\ntake_int(gone);";
    const auto d = run(program).compiled.diagnostics;
    ASSERT_EQ(d.size(), 4U);
    EXPECT_EQ(d[0].arg_text("name"), "missing");
    EXPECT_EQ(shown(d[0].range), shown(place(program, "TWICE(a)")));
    // And what the player cannot see: what the macro became.
    EXPECT_EQ(d[1].code, DiagCode::ExpandedFrom);
    EXPECT_EQ(d[1].severity, Severity::Note);
    EXPECT_EQ(d[1].arg_text("macro"), "TWICE");
    EXPECT_EQ(d[1].arg_text("text"), "((a) + missing)");
    EXPECT_EQ(shown(d[1].range), shown(d[0].range));
    // The rest of the line keeps its columns.
    EXPECT_EQ(shown(d[2].range), shown(place(program, "lost")));
    EXPECT_EQ(shown(d[3].range), shown(place(program, "gone")));
}

TEST(Preprocessor, AnArgumentIsReportedWhereItIsWritten) {
    const std::string program = "#define MAX(a, b) ((a) < (b) ? (b) : (a))\nint x = MAX(1,\n    lost); int y = gone;";
    const auto d = run(program).compiled.diagnostics;
    ASSERT_GE(d.size(), 2U);
    EXPECT_EQ(shown(d[0].range), shown(place(program, "lost")));
    EXPECT_EQ(shown(d.back().range), shown(place(program, "gone")));
    EXPECT_TRUE(std::ranges::none_of(d, [](const auto& each) { return each.code == DiagCode::ExpandedFrom; }));
}

TEST(Preprocessor, AForgottenSemicolonIsFoundNextToMacros) {
    const std::string program = "#define GO move(East)\nGO\nharvest();";
    const auto d = first(program);
    EXPECT_EQ(d.code, DiagCode::MissingToken);
    EXPECT_EQ(d.arg_text("token"), ";");
    EXPECT_EQ(d.arg_text("line"), "2");
    EXPECT_EQ(shown(d.range), "2:3-2:3");
}

TEST(Preprocessor, TheSemicolonOfAMacroIsExplained) {
    // A classic: the semicolon goes along to where the macro is used.
    const std::string program = "#define SIZE 5;\nint hay[SIZE];";
    const auto d = run(program).compiled.diagnostics;
    ASSERT_FALSE(d.empty());
    const auto note = std::ranges::find(d, DiagCode::ExpandedFrom, &Diagnostic::code);
    ASSERT_NE(note, d.end());
    EXPECT_EQ(note->arg_text("macro"), "SIZE");
    EXPECT_EQ(note->arg_text("text"), "5;");
    EXPECT_EQ(shown(note->range), shown(place(program, "SIZE")));
}

TEST(Preprocessor, LongDefinitionsKeepTheLinesOfTheRest) {
    for (const std::string_view end : {"\n", "\r\n"}) {
        std::string program =
            "#define ADD(a, b) \\\n    a + \\\n    b /* a comment\nof two lines */\n\ntake_int(ADD(1,\n  "
            "2));\ntake_int(lost);";
        for (std::size_t at = 0; end.size() == 2 && (at = program.find('\n', at)) != std::string::npos; at += 2) {
            program.replace(at, 1, end);
        }
        const auto d = first(program);
        EXPECT_EQ(d.code, DiagCode::UnknownIdentifier);
        EXPECT_EQ(shown(d.range), "8:10-8:14");
    }
}

TEST(Preprocessor, AMistakeWhileRunningIsAtTheLineOfTheMacro) {
    const auto d = runtime_error("#define AT(i) rows[i]\nint rows[5];\nAT(4) = 1;\nAT(5) = 1;");
    EXPECT_EQ(d.code, DiagCode::OutOfBounds);
    EXPECT_EQ(d.range.begin.line, 4U);
    const auto r = run("#define TWO take_int(1); take_int(2)\n\nTWO;\ntake_int(3);");
    ASSERT_EQ(r.result.line_operations.size(), 2U);
    EXPECT_EQ(r.result.line_operations[0].line, 3U);
    EXPECT_EQ(r.result.line_operations[1].line, 4U);
}

// =============================================================================
// Limits
// =============================================================================

TEST(Preprocessor, AProgramWithoutDirectivesIsLeftAsItIs) {
    for (const std::string_view source :
         {"", "harvest();", "it's \"broken", "int a = 1'000; /* never closed", "#include <vector>\nint a;\n",
          "a # b ## c", "R\"(#define A)\";", "// #define A\n"}) {
        const auto result = parse::Preprocessor(Options{}).process(source);
        EXPECT_EQ(result.text, source);
        EXPECT_TRUE(result.diagnostics.empty());
    }
}

TEST(Preprocessor, AMacroCannotGrowWithoutEnd) {
    std::string bomb = "#define A0 a a a a a a a a a a\n";
    for (int i = 1; i < 12; ++i) {
        const auto before = "A" + std::to_string(i - 1);
        bomb += "#define A" + std::to_string(i);
        for (int n = 0; n < 10; ++n) {
            bomb += " " + before;
        }
        bomb += "\n";
    }
    EXPECT_EQ(codes(bomb + "A11"), std::vector{DiagCode::ExpansionTooLarge});

    std::string nested = "1";
    for (int i = 0; i < 5000; ++i) {
        nested = "ID(" + nested + ")";
    }
    EXPECT_EQ(codes("#define ID(x) x\nint a = " + nested + ";"), std::vector{DiagCode::NestingTooDeep});
    EXPECT_EQ(codes("#if " + std::string(5000, '(') + "1" + std::string(5000, ')') + "\n#endif"),
              std::vector{DiagCode::NestingTooDeep});
}
