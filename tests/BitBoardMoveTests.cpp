#include <stdexcept>
#include <vector>

#include <gtest/gtest.h>

#include "Board.h"
#include "Bot.h"
#include "Move.h"
#include "Types.h"

using namespace SandalBot;

Move makeMove(Board& board, std::string start, std::string target, Move::Flag flag) {
	Square from = Square(CoordHelper::stringToIndex(start));
	Square to = Square(CoordHelper::stringToIndex(target));

	Move move = Move(from, to, flag);
	board.makeMove(move);

	return move;
}

void compareBitboards(std::vector<Bitboard>& bitboards1, std::vector<Bitboard>& bitboards2) {
	if (bitboards1.size() != bitboards2.size()) {
		throw std::exception();
	}
	for (int i = bitboards1.size() - 1; i >= 0; i--) {
		std::wstringstream message;
		message << i << "\n";
        EXPECT_EQ(bitboards1[i], bitboards2[i]) << message.str();
	}
}

std::vector<Bitboard> getBitboards(Board& board) {
	std::vector<Bitboard> bitboards;
	for (PieceType type = ALL_PIECES; type < PIECE_TYPE_NB; ++type) {
		bitboards.push_back(board.typesBB[type]);
	}
	bitboards.push_back(board.colorsBB[WHITE]);
	bitboards.push_back(board.colorsBB[BLACK]);
	return bitboards;
}

TEST(BitBoardUpdate, MoveUpdate) {
	Board board = Board();

	makeMove(board, "e2", "e4", Move::Flag::PAWN_TWO_SQUARES);
}

TEST(BitBoardUpdate, MoveUndo) {
	Board board = Board();
	std::vector<Bitboard> originalBitboards = getBitboards(board);

	makeMove(board, "e2", "e4", Move::Flag::PAWN_TWO_SQUARES);
	board.unMakeMove();

	std::vector<Bitboard> afterBitboards = getBitboards(board);

	compareBitboards(originalBitboards, afterBitboards);
}

TEST(BitBoardUpdate, MoveUndoPromotion) {
	Board board = Board();
	board.loadPosition("8/1k3P2/8/8/8/8/2K5/8 w - - 0 1");
	std::vector<Bitboard> originalBitboards = getBitboards(board);

	makeMove(board, "f7", "f8", Move::Flag::QUEEN);
	board.unMakeMove();

	std::vector<Bitboard> afterBitboards = getBitboards(board);

	compareBitboards(originalBitboards, afterBitboards);
}

TEST(BitBoardUpdate, MoveUndoTakeOnPromotion) {
	Board board = Board();
	board.loadPosition("6r1/1k3P2/8/8/8/8/2K5/8 w - - 0 1");
	std::vector<Bitboard> originalBitboards = getBitboards(board);

	makeMove(board, "f7", "g8", Move::Flag::QUEEN);
	board.unMakeMove();

	std::vector<Bitboard> afterBitboards = getBitboards(board);

	compareBitboards(originalBitboards, afterBitboards);
}

TEST(BitBoardUpdate, MoveUndoShortCastle) {
	Board board = Board();
	board.loadPosition("8/1k6/8/8/8/8/8/R3K2R w KQ - 0 1");
	std::vector<Bitboard> originalBitboards = getBitboards(board);

	makeMove(board, "e1", "g1", Move::Flag::CASTLE);
	board.unMakeMove();

	std::vector<Bitboard> afterBitboards = getBitboards(board);

	compareBitboards(originalBitboards, afterBitboards);
}

TEST(BitBoardUpdate, MoveUndoLongCastle) {
	Board board = Board();
	board.loadPosition("8/1k6/8/8/8/8/8/R3K2R w KQ - 0 1");
	std::vector<Bitboard> originalBitboards = getBitboards(board);

	makeMove(board, "e1", "c1", Move::Flag::CASTLE);
	board.unMakeMove();

	std::vector<Bitboard> afterBitboards = getBitboards(board);

	compareBitboards(originalBitboards, afterBitboards);
}

TEST(BitBoardUpdate, MoveUndoEnPassant) {
	Board board = Board();
	board.loadPosition("8/1k6/8/5Pp1/8/8/8/R3K2R w KQ g6 0 1");
	std::vector<Bitboard> originalBitboards = getBitboards(board);

	makeMove(board, "f5", "g6", Move::Flag::EN_PASSANT);
	board.unMakeMove();

	std::vector<Bitboard> afterBitboards = getBitboards(board);

	compareBitboards(originalBitboards, afterBitboards);
}

TEST(BitBoardUpdate, SearchRepetitionDistinguishesGameHistoryAndCycles) {
	Board board;
	board.loadPosition("8/8/8/p7/P1K2k2/8/8/8 w - - 0 1");
	for (const auto& [from, to] : std::vector<std::pair<std::string, std::string>>{
		{"c4", "d5"}, {"f4", "f5"}, {"d5", "c4"}, {"f5", "f4"}
	}) {
		makeMove(board, from, to, Move::Flag::NO_FLAG);
	}

	HashKey hash = board.state->zobristHash;
	EXPECT_FALSE(board.history.contains(hash));
	EXPECT_FALSE(board.history.isSearchRepetition(hash, 4));
	EXPECT_TRUE(board.history.isSearchRepetition(hash, 5));
	for (const auto& [from, to] : std::vector<std::pair<std::string, std::string>>{
		{"c4", "d5"}, {"f4", "f5"}, {"d5", "c4"}, {"f5", "f4"}
	}) {
		makeMove(board, from, to, Move::Flag::NO_FLAG);
	}
	EXPECT_TRUE(board.history.contains(board.state->zobristHash));
}