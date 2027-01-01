// tests/test_main.cpp
#include <gtest/gtest.h>
#include "InitGlobals.h"

int main(int argc, char** argv) {
    testing::InitGoogleTest(&argc, argv);

    // GTest takes ownership of the pointer; do NOT delete it yourself.
    testing::AddGlobalTestEnvironment(new GlobalInit());

    return RUN_ALL_TESTS();
}
