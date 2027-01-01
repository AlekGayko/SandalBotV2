#include <array>
#include <iostream>
#include <sstream>
#include <unordered_map>
#include <vector>

#include <gtest/gtest.h>

#include "TestFileReader.h"
#include "Bot.h"

using namespace SandalBot;

namespace {
struct ExpectedCase {
    int depth;
    uint64_t nodes;
};
struct PerftCase {
    std::string name;
    std::string FEN;
    int maxDepth;
    std::vector<ExpectedCase> expectedCases;
};

void PrintTo(const PerftCase& perftCase, std::ostream* output) {
    *output << perftCase.name;
}

uint64_t performPerftTest(std::string FEN, int depth) {
	Bot bot = Bot();

	bot.setPosition(FEN);

	uint64_t moves = bot.perft(depth);
	return moves;
}

std::vector<std::string> split(const std::string& line, char delimiter) {
    std::vector<std::string> parts;
    std::stringstream stream(line);
    std::string part;

    while (std::getline(stream, part, delimiter)) {
        parts.push_back(part);
    }

    return parts;
}

PerftCase loadPerftCase(const std::string& fileName) {
    std::string testName = fileName.substr(0, fileName.find('.')) + "_" + fileName.substr(fileName.find('.') + 1);
    std::string inputFileName = "perft/inputs/" + fileName;
    std::string expectedFileName = "perft/expected/" + fileName;

    std::vector<std::string> inputLines = TestFileReader::readFile(inputFileName);
    std::vector<std::string> expectedLines = TestFileReader::readFile(expectedFileName);

    if (inputLines.size() != 1) {
        throw std::runtime_error(
            "Perft input does not have 1 line for " + fileName
        );
    }

    // Extract maximum depth to test and the FEN position
    const auto input = split(inputLines[0], '|');
    
    if (input.size() != 2) {
        throw std::runtime_error(
            "Perft input line counts differ for " + fileName
        );
    }
    int maxDepth = std::stoi(input[0]);
    std::string FEN = input[1];
    std::vector<ExpectedCase> expectedCases;

    // Populate expected cases
    for (std::string& line : expectedLines) {
        const auto expect = split(line, '|');

        if (expect.size() != 2) {
            throw std::runtime_error(
                "Perft input line counts differ for " + fileName
            );
        }

        int exDepth = std::stoi(expect[0]);
        uint64_t moveCount = std::stoll(expect[1]);

        if (exDepth > maxDepth) {
            throw std::runtime_error(
                "Perft input line counts differ for " + fileName
            );
        }

        expectedCases.push_back({ exDepth, moveCount });
    }

    return {
        testName, FEN, maxDepth, expectedCases
    };
}

std::vector<PerftCase> loadPerftCases() {
    std::array<std::string, 7> fileNames {
        "PerftPosition1.txt",
        "PerftPosition2.txt",
        "PerftPosition3.txt",
        "PerftPosition4.txt",
        "PerftPosition5.txt",
        "PerftPosition6.txt",
        "PerftPosition7.txt"
    };
    std::vector<PerftCase> cases;

    for (const std::string& fileName : fileNames) {
        cases.emplace_back(std::move(loadPerftCase(fileName)));
    }

    return cases;
}

std::string perftTestName(const ::testing::TestParamInfo<PerftCase>& info) {
    return info.param.name;
}

}

class PerftTest : public ::testing::TestWithParam<PerftCase> {};

TEST_P(PerftTest, CorrectMoveGeneration) {   
    const PerftCase& perftCase = GetParam();
    const std::string& FEN = perftCase.FEN;

    // Test perft
    for (const ExpectedCase& expectedCase : perftCase.expectedCases) {
        const int depth = expectedCase.depth;
        const uint64_t expectedCount = expectedCase.nodes;

        uint64_t moveCount = performPerftTest(FEN, depth);

        std::string errorMessage = std::format(
            "Expected: {}, Received: {}, FEN: {}, Depth: {}.", 
            expectedCount, moveCount, FEN, depth
        );

        EXPECT_EQ(expectedCount, moveCount) << errorMessage;
    }
}

INSTANTIATE_TEST_SUITE_P(
    PerftTests, 
    PerftTest, 
    ::testing::ValuesIn(loadPerftCases()),
    perftTestName
);