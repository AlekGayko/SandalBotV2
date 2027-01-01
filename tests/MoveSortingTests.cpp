#include <algorithm>
#include <random>

#include <gtest/gtest.h>

#include "Move.h"
#include "MoveGen.h"
#include "MoveOrderer.h"

using namespace SandalBot;

// Tests the sorting of moves
constexpr int movesSize = 218;

void checkSortedMoves(MovePoint moves[], int numMoves) {
	if (numMoves <= 1) {
		return;
	}

	for (int i{ 1 }; i < numMoves; ++i) {
		if (moves[i - 1].value < moves[i].value) {
            ASSERT_FALSE(false);
		}
	}

    ASSERT_TRUE(true);
}

void generateMoves(MovePoint moves[], int numMoves) {
    static std::mt19937 gen(0x1234);
	static std::uniform_int_distribution<int> dist(-500, 500);

	for (int i = 0; i < numMoves; ++i) {
		moves[i].value = dist(gen);
	}
}

TEST(MoveSorting, QuickSort) {
	MovePoint moves[movesSize];
	int moveSizes[]{ 5, 10, 20, 40, 60 };

	for (int size : moveSizes) {
		generateMoves(moves, size);

		MoveOrder::quickSort(moves, moves + size);
		std::sort(moves, moves + size, [](MovePoint& mp1, MovePoint& mp2) { return mp1.value > mp2.value; });

		checkSortedMoves(moves, size);
	}
}

TEST(MoveSorting, BubbleSort) {
	MovePoint moves[movesSize];
	int moveSizes[]{ 5, 10, 20, 40, 60 };

	for (int size : moveSizes) {
		generateMoves(moves, size);

		MoveOrder::bubbleSort(moves, moves + size);

		checkSortedMoves(moves, size);
	}
}

TEST(MoveSorting, InsertionSort) {
	MovePoint moves[movesSize];
	int moveSizes[]{ 5, 10, 20, 40, 60 };
	PointValue pv = 1000;
	for (int size : moveSizes) {
		generateMoves(moves, size);

		MoveOrder::insertionSort(moves, moves + size, pv);

		checkSortedMoves(moves, size);
	}
}

TEST(MoveSorting, SelectionSort) {
	MovePoint moves[movesSize];
	int moveSizes[]{ 5, 10, 20, 40, 60 };

	for (int size : moveSizes) {
		generateMoves(moves, size);

		MoveOrder::selectionSort(moves, moves + size);

		checkSortedMoves(moves, size);
	}
}

TEST(MoveSorting, StdSort) {
	MovePoint moves[movesSize];
	int moveSizes[] { 5, 10, 20, 40, 60 };

	for (int size : moveSizes) {
		generateMoves(moves, size);

		std::sort(moves, moves + size, [](MovePoint& mp1, MovePoint& mp2) { return mp1.value > mp2.value; });

		checkSortedMoves(moves, size);
	}
}

TEST(MoveSorting, InvalidFirstKillerDoesNotHideSecondKiller) {
	Board board;
	Killer killers;
	killers.moveA = Move(A7, A6, Move::Flag::NO_FLAG);
	killers.moveB = Move(G1, F3, Move::Flag::NO_FLAG);
	MoveGen generator(&board, &killers, Move());
	std::vector<Move> moves;
	Move move;
	while (!(move = generator.getMove()).isNull())
		moves.push_back(move);

	EXPECT_EQ(std::count(moves.begin(), moves.end(), killers.moveB), 1);
}

TEST(MoveSorting, CaptureMatchingKillerIsGenerated) {
	Board board;
	board.loadPosition("4k3/8/8/3p4/4P3/8/8/4K3 w - - 0 1");
	Killer killers;
	killers.moveA = Move(E4, D5, Move::Flag::NO_FLAG);
	MoveGen generator(&board, &killers, Move());
	std::vector<Move> moves;
	Move move;
	while (!(move = generator.getMove()).isNull())
		moves.push_back(move);

	EXPECT_EQ(std::count(moves.begin(), moves.end(), killers.moveA), 1);
}

TEST(MoveSorting, PseudolegalCastlingRequiresCorrectSideAndDestination) {
	Board board;
	board.loadPosition("4k3/8/8/8/8/8/8/R3K2R w K - 0 1");
	EXPECT_TRUE(board.pseudolegal(Move(E1, G1, Move::Flag::CASTLE)));
	EXPECT_FALSE(board.pseudolegal(Move(E1, C1, Move::Flag::CASTLE)));
	EXPECT_FALSE(board.pseudolegal(Move(E1, F1, Move::Flag::CASTLE)));
	board.loadPosition("4k3/8/8/8/8/8/8/R3K2R w Q - 0 1");
	EXPECT_TRUE(board.pseudolegal(Move(E1, C1, Move::Flag::CASTLE)));
	EXPECT_FALSE(board.pseudolegal(Move(E1, G1, Move::Flag::CASTLE)));
}

TEST(MoveSorting, InvalidCastleKillerDoesNotReplaceLegalCastle) {
	Board board;
	board.loadPosition("4k3/8/8/8/8/8/8/R3K2R w K - 0 1");
	Killer killers;
	killers.moveA = Move(E1, C1, Move::Flag::CASTLE);
	Move legalCastle(E1, G1, Move::Flag::CASTLE);
	MoveGen generator(&board, &killers, Move());
	std::vector<Move> moves;
	Move move;
	while (!(move = generator.getMove()).isNull())
		moves.push_back(move);
	EXPECT_EQ(std::count(moves.begin(), moves.end(), killers.moveA), 0);
	EXPECT_EQ(std::count(moves.begin(), moves.end(), legalCastle), 1);
}

TEST(MoveSorting, PseudolegalPawnFlagsMustMatchPosition) {
	Board board;
	board.loadPosition("4k3/8/8/4Pp2/4P3/8/8/4K3 w - f6 0 1");
	EXPECT_TRUE(board.pseudolegal(Move(E5, F6, Move::Flag::EN_PASSANT)));
	EXPECT_FALSE(board.pseudolegal(Move(E5, D6, Move::Flag::EN_PASSANT)));
	EXPECT_FALSE(board.pseudolegal(Move(E4, E6, Move::Flag::PAWN_TWO_SQUARES)));
	EXPECT_FALSE(board.pseudolegal(Move(E5, E6, Move::Flag::QUEEN)));
}