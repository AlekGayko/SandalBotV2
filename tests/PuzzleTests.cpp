#include <gtest/gtest.h>

#include "TestFileReader.h"

#include "Bot.h"

#include <ostream>
#include <sstream>
#include <stdexcept>
#include <utility>
#include <vector>

using namespace SandalBot;

namespace {

struct PuzzleCase {
    std::string name;
    int moveTime;
    std::string fen;
    std::string bestMove;
    std::string expectedResult;
    std::string description;
};

void PrintTo(const PuzzleCase& puzzle, std::ostream* output) {
    *output << puzzle.name;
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

std::vector<PuzzleCase> loadPuzzleCases() {
    const std::vector<std::string> fileNames = {
        "EasyPuzzles.txt",
        "MediumPuzzles.txt",
        "HardPuzzles.txt",
        "OtherPuzzles.txt"
    };
    std::vector<PuzzleCase> puzzles;

    for (const std::string& fileName : fileNames) {
        std::string inputFileName = "puzzles/inputs/" + fileName;
        std::string expectedFileName = "puzzles/expected/" + fileName;
        std::vector<std::string> inputLines = TestFileReader::readFile(inputFileName);
        std::vector<std::string> expectedLines = TestFileReader::readFile(expectedFileName);

        if (inputLines.size() != expectedLines.size()) {
            throw std::runtime_error(
                "Puzzle input and expected line counts differ for " + fileName
            );
        }

        for (size_t i = 0; i < inputLines.size(); ++i) {
            std::vector<std::string> input = split(inputLines[i], '|');
            std::vector<std::string> expected = split(expectedLines[i], '|');

            if (input.size() != 2 || expected.size() < 2 || expected.size() > 3) {
                throw std::runtime_error(
                    "Invalid puzzle format in " + fileName + " at line " + std::to_string(i + 1)
                );
            }

            PuzzleCase puzzle = {
                fileName.substr(0, fileName.find('.')) + "_" + std::to_string(i + 1),
                std::stoi(input[0]),
                input[1],
                expected[0],
                expected[1],
                expected.size() == 3 ? expected[2] : ""
            };
            puzzles.push_back(std::move(puzzle));
        }
    }

    return puzzles;
}

std::string puzzleTestName(const ::testing::TestParamInfo<PuzzleCase>& info) {
    return info.param.name;
}

}

class PuzzleTest : public ::testing::TestWithParam<PuzzleCase> {};

TEST_P(PuzzleTest, FindBestMove) {
    const PuzzleCase& puzzle = GetParam();
    Bot bot;
    bot.setPosition(puzzle.fen);
    std::optional<Searcher::SearchStatistics> stats = bot.generateMove(puzzle.moveTime);

    ASSERT_TRUE(stats.has_value());

    const std::string botMove = stats->bestMove.uciStr();
    const std::string errorMessage = std::format(
        "Expected: {}, Received: {}, FEN: {}, Description: {}, Time: {}", 
        puzzle.bestMove, botMove, puzzle.fen, puzzle.description, puzzle.moveTime
    );

    if (puzzle.bestMove != "_") {
        EXPECT_EQ(puzzle.bestMove, botMove) << errorMessage;
    }

    if (puzzle.expectedResult == "pos") {
        EXPECT_GT(stats->eval, 0) << errorMessage;
    } else if (puzzle.expectedResult.starts_with("mate")) {
        EXPECT_EQ(puzzle.expectedResult, stats->prepareEval()) << errorMessage;
    }
}

INSTANTIATE_TEST_SUITE_P(
    PuzzlePerformance,
    PuzzleTest,
    ::testing::ValuesIn(loadPuzzleCases()),
    puzzleTestName
);