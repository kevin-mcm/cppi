#pragma once

/// @file ProgramTable.hpp
/// @brief Tables of programs: each row is a small program, with what it prints or the error it has.
///
/// @author kevin-mcm
/// @date 2027-01-01

#include "support/ProgramRunner.hpp"

#include <gtest/gtest.h>

#include <cppi/Cppi.hpp>

#include <optional>
#include <ostream>
#include <string>

namespace cppi_test {

/// A program that runs, and what it prints.
struct Sample {
    /// Name of the test, in CamelCase.
    const char* name;
    /// The standard that it is written in.
    cppi::Standard standard;
    /// What it shows: without it, or in an earlier standard, the program is refused.
    std::optional<cppi::Feature> feature;
    /// The program.
    const char* source;
    /// Everything that it prints.
    const char* prints;
};

/// A program that must not compile, and its first error.
struct Mistake {
    /// Name of the test, in CamelCase.
    const char* name;
    /// The standard that it is written in.
    cppi::Standard standard;
    /// The program.
    const char* source;
    /// The code of its first error.
    cppi::DiagCode error;
};

/// A program that compiles, and the error that stops it while it runs.
struct Fault {
    /// Name of the test, in CamelCase.
    const char* name;
    /// The standard that it is written in.
    cppi::Standard standard;
    /// The program.
    const char* source;
    /// The code of the error.
    cppi::DiagCode error;
};

/// Runs every row of a table of programs:
/// `INSTANTIATE_TEST_SUITE_P(Syntax, Samples, testing::ValuesIn(kSamples), row_name);`
class Samples : public testing::TestWithParam<Sample> {};

/// The same for a table of mistakes.
class Mistakes : public testing::TestWithParam<Mistake> {};

/// The same for a table of faults.
class Faults : public testing::TestWithParam<Fault> {};

/// The name of a row, for INSTANTIATE_TEST_SUITE_P.
inline constexpr auto row_name = [](const auto& info) { return std::string(info.param.name); };

/// How GoogleTest shows a row.
inline void PrintTo(const Sample& sample, std::ostream* out) {
    *out << sample.name;
}

/// How GoogleTest shows a row.
inline void PrintTo(const Mistake& mistake, std::ostream* out) {
    *out << mistake.name;
}

/// How GoogleTest shows a row.
inline void PrintTo(const Fault& fault, std::ostream* out) {
    *out << fault.name;
}

}  // namespace cppi_test
