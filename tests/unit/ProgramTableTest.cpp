/// @file ProgramTableTest.cpp
/// @brief What is tested of each row of the tables of programs (support/ProgramTable.hpp).
///
/// @author kevin-mcm
/// @date 2027-01-01

#include "support/ProgramTable.hpp"

using namespace cppi;
using cppi_test::compile_error;
using cppi_test::Faults;
using cppi_test::Mistakes;
using cppi_test::printed;
using cppi_test::runtime_error;
using cppi_test::Samples;
using cppi_test::standard;

TEST_P(Samples, Print) {
    EXPECT_EQ(printed(GetParam().source, standard(GetParam().standard)), GetParam().prints);
}

TEST_P(Samples, NeedTheirFeature) {
    if (!GetParam().feature) {
        return;  // it shows no feature of its own
    }
    Options options = standard(GetParam().standard);
    options.locked.add(*GetParam().feature);
    EXPECT_EQ(compile_error(GetParam().source, options), DiagCode::FeatureLocked);
    const Standard since = introduced_in(*GetParam().feature);
    if (since != Standard::Cpp98) {
        const auto before = static_cast<Standard>(static_cast<int>(since) - 1);
        EXPECT_EQ(compile_error(GetParam().source, standard(before)), DiagCode::FeatureRequiresStandard);
    }
}

TEST_P(Mistakes, AreFound) {
    EXPECT_EQ(compile_error(GetParam().source, standard(GetParam().standard)), GetParam().error);
}

TEST_P(Faults, StopTheProgram) {
    EXPECT_EQ(runtime_error(GetParam().source, standard(GetParam().standard)).code, GetParam().error);
}
