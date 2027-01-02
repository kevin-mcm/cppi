/// @file DebuggerTest.cpp
/// @brief Phase 4 teaching tools: breakpoints, stepping, variable inspection
/// and the program cache.
///
/// @author kevin-mcm <kevincardenasmiranda9@gmail.com>
/// @date 2026-10-08

#include "support/ProgramRunner.hpp"
#include "support/RecordingHost.hpp"

#include <gtest/gtest.h>

#include <string>
#include <thread>
#include <utility>
#include <vector>

using namespace cppi;

namespace {

const Variable* find(const std::vector<Variable>& vars, std::string_view name) {
    for (const auto& v : vars) {
        if (v.name == name) {
            return &v;
        }
    }
    return nullptr;
}

}  // namespace

TEST(Debugger, BreakpointsPauseExecutionAndRunContinues) {
    cppi_test::RecordingHost recorder;
    Interpreter interpreter(recorder.make_registry());
    auto compiled = interpreter.compile("take_int(1);\ntake_int(2);\ntake_int(3);\n");
    ASSERT_TRUE(compiled.ok());
    auto execution = interpreter.start(*compiled.program);
    execution.set_breakpoint(2);

    auto first = execution.run();
    EXPECT_EQ(first.status, RunStatus::Paused);
    EXPECT_FALSE(execution.finished());
    EXPECT_EQ(execution.current_location().begin.line, 2);
    EXPECT_EQ(recorder.calls, std::vector<std::string>{"take_int(1)"});

    auto rest = execution.run();
    EXPECT_EQ(rest.status, RunStatus::Completed);
    EXPECT_EQ(recorder.calls.size(), 3);
}

TEST(Debugger, ABreakpointInsideALoopPausesOnEveryIteration) {
    cppi_test::RecordingHost recorder;
    Interpreter interpreter(recorder.make_registry());
    auto compiled = interpreter.compile("for (int i = 0; i < 3; i++) {\n  take_int(i);\n}\n");
    ASSERT_TRUE(compiled.ok());
    auto execution = interpreter.start(*compiled.program);
    execution.set_breakpoint(2);
    int pauses = 0;
    while (execution.run().status == RunStatus::Paused) {
        ++pauses;
    }
    EXPECT_EQ(pauses, 3);
}

TEST(Debugger, TheCallStackShowsFunctionsAndTheirVariables) {
    cppi_test::RecordingHost recorder;
    Interpreter interpreter(recorder.make_registry());
    const char* source =
        "struct Point { int x; int y; };\n"
        "int total = 0;\n"
        "void visit(int depth, Point p) {\n"
        "  int seen;\n"
        "  int grid[3] = {7, 8, 9};\n"
        "  take_int(depth);\n"
        "}\n"
        "Point start = {1, 2};\n"
        "visit(5, start);\n";
    auto compiled = interpreter.compile(source);
    ASSERT_TRUE(compiled.ok());
    auto execution = interpreter.start(*compiled.program);
    execution.set_breakpoint(6);
    ASSERT_EQ(execution.run().status, RunStatus::Paused);

    const auto stack = execution.call_stack();
    ASSERT_EQ(stack.size(), 2);
    EXPECT_EQ(stack[0].function, "visit");
    EXPECT_EQ(stack[0].location.begin.line, 6);
    EXPECT_EQ(stack[1].function, "<script>");
    EXPECT_EQ(stack[1].location.begin.line, 9);

    const auto& locals = stack[0].locals;
    const Variable* depth = find(locals, "depth");
    ASSERT_NE(depth, nullptr);
    EXPECT_EQ(depth->value, "5");
    EXPECT_EQ(depth->type, "int");
    const Variable* seen = find(locals, "seen");
    ASSERT_NE(seen, nullptr);
    EXPECT_FALSE(seen->initialized);  // reading it would be undefined behavior
    const Variable* grid = find(locals, "grid");
    ASSERT_NE(grid, nullptr);
    EXPECT_EQ(grid->value, "{7, 8, 9}");
    ASSERT_EQ(grid->children.size(), 3);
    const Variable* p = find(locals, "p");
    ASSERT_NE(p, nullptr);
    EXPECT_EQ(p->value, "{x=1, y=2}");

    const auto globals = execution.globals();
    ASSERT_NE(find(globals, "total"), nullptr);
    EXPECT_EQ(find(globals, "total")->value, "0");
}

TEST(Debugger, GlobalsAreOnlyThoseOfTheProgram) {
    for (const std::string code : {
             "int mine = 3;",
             "std::vector<int> mine = {2, 1}; std::sort(mine.begin(), mine.end(), std::greater<int>());",
             "std::set<int> mine = {2, 1};",
             "std::unordered_map<int, int> mine = {{1, 2}};",
             "std::function<int()> mine = [] { return 1; };",
             "std::string_view mine = \"hay\";",
             "std::stringstream mine; mine << std::setw(4) << std::hex << 10;",
             "std::string mine = std::format(\"{:>4}\", 3);",
             "double mine = std::numbers::pi * std::sqrt(4.0);",
             "int mine = std::numeric_limits<int>::max();",
             "int mine = 0; std::tie(mine, std::ignore) = std::pair<int, int>(1, 2);",
             "bool mine = std::is_same_v<int, double> || std::is_pointer<int>::value;",
             "std::any mine = 3;",
             "std::mutex mine; { std::lock_guard<std::mutex> held(mine); }",
         }) {
        SCOPED_TRACE(code);
        cppi_test::RecordingHost recorder;
        Interpreter interpreter(recorder.make_registry(), cppi_test::standard(Standard::Cpp20));
        auto compiled = interpreter.compile(code + "\ntake_int(1);\n");
        ASSERT_TRUE(compiled.ok());
        auto execution = interpreter.start(*compiled.program);
        ASSERT_EQ(execution.run().status, RunStatus::Completed);
        const auto globals = execution.globals();
        ASSERT_EQ(globals.size(), 1);
        EXPECT_EQ(globals[0].name, "mine");
    }
}

TEST(Debugger, PointersAreShownByWhatTheyPointTo) {
    cppi_test::RecordingHost recorder;
    Interpreter interpreter(recorder.make_registry());
    auto compiled = interpreter.compile("int a[3] = {1, 2, 3};\nint* p = &a[1];\nint* q = 0;\ntake_int(*p);\n");
    ASSERT_TRUE(compiled.ok());
    auto execution = interpreter.start(*compiled.program);
    execution.set_breakpoint(4);
    ASSERT_EQ(execution.run().status, RunStatus::Paused);
    const auto globals = execution.globals();
    const Variable* p = find(globals, "p");
    const Variable* q = find(globals, "q");
    ASSERT_NE(p, nullptr);
    ASSERT_NE(q, nullptr);
    EXPECT_EQ(p->value, "&a[1]");
    EXPECT_EQ(q->value, "nullptr");
}

TEST(Debugger, ScalarsAreShownAsThePlayerWroteThem) {
    cppi_test::RecordingHost recorder;
    Interpreter interpreter(recorder.make_registry(), cppi_test::standard(Standard::Cpp11));
    const char* source =
        "enum Color { Red, Green };\n"
        "struct Point { int x; int y; };\n"
        "bool flag = true;\n"
        "char letter = 'A';\n"
        "char bell = 7;\n"
        "double ratio = 2.5;\n"
        "unsigned long long big = 18446744073709551615ULL;\n"
        "Color color = Green;\n"
        "Color odd = (Color)7;\n"
        "Point p = {1, 2};\n"
        "int* to_field = &p.y;\n"
        "int* none = nullptr;\n"
        "int* heap = new int(3);\n"
        "take_int(1);\n";
    auto compiled = interpreter.compile(source);
    ASSERT_TRUE(compiled.ok());
    auto execution = interpreter.start(*compiled.program);
    execution.set_breakpoint(14);
    ASSERT_EQ(execution.run().status, RunStatus::Paused);

    const auto globals = execution.globals();
    const std::vector<std::pair<std::string, std::string>> expected = {
        {"flag", "true"},
        {"letter", "'A' (65)"},
        {"bell", "7"},
        {"ratio", "2.5"},
        {"big", "18446744073709551615"},
        {"color", "Green"},
        {"odd", "7"},
        {"p", "{x=1, y=2}"},
        {"to_field", "&p.y"},
        {"none", "nullptr"},
        {"heap", "heap object"},
    };
    for (const auto& [name, value] : expected) {
        const Variable* v = find(globals, name);
        ASSERT_NE(v, nullptr) << name;
        EXPECT_EQ(v->value, value) << name;
    }
}

TEST(Debugger, AnExecutionCanBeMovedAndItsBreakpointsCleared) {
    cppi_test::RecordingHost recorder;
    Interpreter interpreter(recorder.make_registry());
    auto compiled = interpreter.compile("take_int(1);\ntake_int(2);\ntake_int(3);\n");
    ASSERT_TRUE(compiled.ok());
    auto execution = interpreter.start(*compiled.program);
    execution.set_breakpoint(2);
    execution.set_breakpoint(3);
    execution.clear_breakpoint(2);
    ASSERT_EQ(execution.run().status, RunStatus::Paused);
    EXPECT_EQ(execution.status(), RunStatus::Paused);
    EXPECT_EQ(execution.current_location().begin.line, 3);

    Execution moved(std::move(execution));
    auto other = interpreter.start(*compiled.program);
    other = std::move(moved);
    other.set_breakpoint(1);
    other.clear_breakpoints();
    EXPECT_EQ(other.run().status, RunStatus::Completed);
    EXPECT_EQ(other.status(), RunStatus::Completed);
    EXPECT_TRUE(other.diagnostics().empty());
    EXPECT_TRUE(other.output().empty());
    EXPECT_EQ(recorder.calls.size(), 3);
}

TEST(Debugger, StepLineAdvancesOneSourceLineAtATime) {
    cppi_test::RecordingHost recorder;
    Interpreter interpreter(recorder.make_registry());
    auto compiled = interpreter.compile("int a = 1;\nint b = a + 1;\ntake_int(b);\n");
    ASSERT_TRUE(compiled.ok());
    auto execution = interpreter.start(*compiled.program);
    EXPECT_EQ(execution.current_location().begin.line, 1);
    execution.step_line();
    EXPECT_EQ(execution.current_location().begin.line, 2);
    execution.step_line();
    EXPECT_EQ(execution.current_location().begin.line, 3);
    EXPECT_TRUE(recorder.calls.empty());
    execution.step_line();
    EXPECT_EQ(recorder.calls, std::vector<std::string>{"take_int(2)"});
}

TEST(Debugger, TheProgramCacheCompilesEachSourceOnce) {
    cppi_test::RecordingHost recorder;
    Interpreter interpreter(recorder.make_registry());
    ProgramCache cache(2);

    auto a = cache.compile(interpreter, "harvest();");
    auto b = cache.compile(interpreter, "harvest();");
    ASSERT_TRUE(a.ok());
    EXPECT_EQ(cache.hits(), 1);
    EXPECT_EQ(cache.misses(), 1);
    EXPECT_TRUE(&a.program->data() == &b.program->data());  // the same compiled program

    // Different rules mean a different entry.
    Options locked;
    locked.locked.add(Feature::FunctionCalls);
    interpreter.set_options(locked);
    auto c = cache.compile(interpreter, "harvest();");
    EXPECT_FALSE(c.ok());
    EXPECT_EQ(cache.misses(), 2);

    // Least recently used entries are evicted.
    (void)cache.compile(interpreter, "move(East);");
    EXPECT_EQ(cache.size(), 2);
}

TEST(DebuggerThreads, TheProgramCacheIsSafeToShareBetweenThreads) {
    cppi_test::RecordingHost recorder;
    const Interpreter interpreter(recorder.make_registry());
    ProgramCache cache;
    std::vector<std::thread> threads;
    for (int t = 0; t < 4; ++t) {
        threads.emplace_back([&] {
            for (int i = 0; i < 50; ++i) {
                (void)cache.compile(interpreter, i % 2 == 0 ? "harvest();" : "move(East);");
            }
        });
    }
    for (auto& th : threads) {
        th.join();
    }
    EXPECT_EQ(cache.size(), 2);
    EXPECT_EQ(cache.hits() + cache.misses(), 200);
}

TEST(Debugger, StdVectorShowsItsElementsNotItsInternals) {
    cppi_test::RecordingHost recorder;
    Interpreter interpreter(recorder.make_registry());
    auto compiled = interpreter.compile(
        "std::vector<int> v;\nv.push_back(4);\nv.push_back(7);\nstd::vector<int> empty;\ntake_int(v[0]);\n");
    ASSERT_TRUE(compiled.ok());
    auto execution = interpreter.start(*compiled.program);
    execution.set_breakpoint(5);
    ASSERT_EQ(execution.run().status, RunStatus::Paused);
    const auto globals = execution.globals();
    const Variable* v = find(globals, "v");
    ASSERT_NE(v, nullptr);
    EXPECT_EQ(v->type, "vector<int>");
    EXPECT_EQ(v->value, "{4, 7}");
    ASSERT_EQ(v->children.size(), 2);
    EXPECT_EQ(v->children[0].name, "[0]");
    EXPECT_EQ(v->children[1].value, "7");
    const Variable* e = find(globals, "empty");
    ASSERT_NE(e, nullptr);
    EXPECT_EQ(e->value, "{}");
    EXPECT_TRUE(e->children.empty());
}

TEST(Debugger, StdVectorOfRecordsShowsEachRecord) {
    cppi_test::RecordingHost recorder;
    Interpreter interpreter(recorder.make_registry());
    auto compiled = interpreter.compile(
        "struct P { int x; int y; };\nstd::vector<P> ps;\nP a; a.x = 1; a.y = "
        "2;\nps.push_back(a);\ntake_int(ps.size());\n");
    ASSERT_TRUE(compiled.ok());
    auto execution = interpreter.start(*compiled.program);
    execution.set_breakpoint(5);
    ASSERT_EQ(execution.run().status, RunStatus::Paused);
    const auto globals = execution.globals();  // find() points into it
    const Variable* ps = find(globals, "ps");
    ASSERT_NE(ps, nullptr);
    ASSERT_EQ(ps->children.size(), 1);
    EXPECT_EQ(ps->children[0].value, "{x=1, y=2}");
}

TEST(Debugger, StdStringShowsItsText) {
    cppi_test::RecordingHost recorder;
    Interpreter interpreter(recorder.make_registry());
    auto compiled = interpreter.compile("std::string s = \"hay\";\ns += \"!\";\ntake_int(s.size());\n");
    ASSERT_TRUE(compiled.ok());
    auto execution = interpreter.start(*compiled.program);
    execution.set_breakpoint(3);
    ASSERT_EQ(execution.run().status, RunStatus::Paused);
    const auto globals = execution.globals();  // find() points into it
    const Variable* s = find(globals, "s");
    ASSERT_NE(s, nullptr);
    EXPECT_EQ(s->type, "string");
    EXPECT_EQ(s->value, "\"hay!\"");
    EXPECT_TRUE(s->children.empty());
}

TEST(Debugger, EachContainerShowsItsElements) {
    cppi_test::RecordingHost recorder;
    cppi::Options options;
    options.standard = cppi::Standard::Cpp17;
    Interpreter interpreter(recorder.make_registry(), options);
    auto compiled = interpreter.compile(
        "std::set<int> s{3, 1, 2};\n"
        "std::map<std::string, int> m{{\"hay\", 3}, {\"corn\", 5}};\n"
        "std::list<char> l{'a', 'b'};\n"
        "std::deque<double> d{2.5}; d.push_front(1.5); for (int i = 0; i < 40; ++i) { d.push_back(i); }\n"
        "std::unordered_map<int, std::vector<int>> u; u[7] = {1, 2};\n"
        "std::stack<int> k; k.push(4); k.push(5);\n"
        "std::array<int, 3> a{7, 8, 9};\n"
        "std::string_view v = \"a field\"; v.remove_prefix(2);\n"
        "std::set<int> none;\n"
        "take_int(s.size());\n");
    ASSERT_TRUE(compiled.ok());
    auto execution = interpreter.start(*compiled.program);
    execution.set_breakpoint(10);
    ASSERT_EQ(execution.run().status, RunStatus::Paused);
    const auto globals = execution.globals();
    const auto value = [&](std::string_view name) {
        const Variable* const found = find(globals, name);
        return found == nullptr ? "not found" : found->value;
    };
    EXPECT_EQ(value("s"), "{1, 2, 3}");
    EXPECT_EQ(value("m"), "{\"corn\"=5, \"hay\"=3}");
    EXPECT_EQ(value("l"), "{'a' (97), 'b' (98)}");
    EXPECT_EQ(value("d"), "{size=42}");
    EXPECT_EQ(value("u"), "{...}");
    EXPECT_EQ(value("k"), "{4, 5}");
    EXPECT_EQ(value("a"), "{7, 8, 9}");
    EXPECT_EQ(value("v"), "\"field\"");
    EXPECT_EQ(value("none"), "{}");
    const Variable* m = find(globals, "m");
    ASSERT_EQ(m->children.size(), 2);
    EXPECT_EQ(m->children[1].name, "[\"hay\"]");
    EXPECT_EQ(m->children[1].type, "int");
    EXPECT_EQ(m->children[1].value, "3");
    const Variable* d = find(globals, "d");
    ASSERT_EQ(d->children.size(), 42);
    EXPECT_EQ(d->children[0].value, "1.5");
    EXPECT_EQ(d->children[41].value, "39");
    const Variable* u = find(globals, "u");
    ASSERT_EQ(u->children.size(), 1);
    EXPECT_EQ(u->children[0].name, "[7]");
    EXPECT_EQ(u->children[0].value, "{1, 2}");
    EXPECT_EQ(find(globals, "k")->type, "stack<int>");
}

TEST(Debugger, StepLineVisitsLoopHeadersAndConditionsInSourceOrder) {
    // Conditions compile to jumps and loops test at the bottom; stepping must
    // still visit the lines in the order the program runs them.
    cppi_test::RecordingHost recorder;
    Interpreter interpreter(recorder.make_registry());
    auto compiled = interpreter.compile(
        "int total = 0;\n"
        "for (int i = 0; i < 3 && total < 100; i++) {\n"
        "    if (i == 1 || total > 50) {\n"
        "        continue;\n"
        "    }\n"
        "    total += i;\n"
        "}\n"
        "while (!(total > 4)) {\n"
        "    total++;\n"
        "}\n"
        "take_int(total);\n");
    ASSERT_TRUE(compiled.ok());
    auto execution = interpreter.start(*compiled.program);
    std::vector<std::uint32_t> lines;
    while (!execution.finished() && lines.size() < 100) {
        lines.push_back(execution.current_location().begin.line);
        execution.step_line();
    }
    const std::vector<std::uint32_t> expected = {1, 2, 3, 6, 2, 3, 4, 2, 3, 6, 2, 8, 9, 8, 9, 8, 9, 8, 11};
    EXPECT_EQ(lines, expected);
    EXPECT_EQ(recorder.calls, std::vector<std::string>{"take_int(5)"});
}
