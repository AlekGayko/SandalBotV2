#ifndef BOARDSTATE_H
#define BOARDSTATE_H

#include "Move.h"
#include "Types.h"

#include <bitset>

namespace SandalBot {

	// BoardState holds state information of a board at a single position
	struct BoardState {
		// State information
		HashKey zobristHash{};
		int16_t fiftyMoveCounter{};
		Move prevMove{};
		Piece capturedPiece{};
		Square enPassantSquare{};
		CastlingRights cr{}; // Store castling rights in binary form to conserve memory

		// Check information
		Bitboard checkSquares[PIECE_TYPE_NB];
		Bitboard pinners[COLOR_NB];
		Bitboard checkBlockers[COLOR_NB] { EMPTY_BITBOARD, EMPTY_BITBOARD };
		Bitboard checkBB{ EMPTY_BITBOARD };

		BoardState() = default;

		BoardState(Piece capturedPiece, Square enPassantSquare, CastlingRights cr, int fiftyMoveCounter, HashKey zobristHash, Move move)
			: zobristHash(zobristHash), fiftyMoveCounter(fiftyMoveCounter),  prevMove(move),
				capturedPiece(capturedPiece), enPassantSquare(enPassantSquare), cr(cr) {
		}

		BoardState(BoardState&& other) noexcept
			: zobristHash(other.zobristHash), fiftyMoveCounter(other.fiftyMoveCounter),  prevMove(other.prevMove),
				capturedPiece(other.capturedPiece), enPassantSquare(other.enPassantSquare), cr(other.cr) {
		}

		BoardState& operator=(const BoardState& other) {
			this->zobristHash = other.zobristHash;
			this->fiftyMoveCounter = other.fiftyMoveCounter;
			this->prevMove = other.prevMove;
			this->capturedPiece = other.capturedPiece;
			this->enPassantSquare = other.enPassantSquare;
			this->cr = other.cr;

			return *this;
		}

		BoardState& operator=(BoardState&& other) noexcept {
			this->zobristHash = other.zobristHash;
			this->fiftyMoveCounter = other.fiftyMoveCounter;
			this->prevMove = other.prevMove;
			this->capturedPiece = other.capturedPiece;
			this->enPassantSquare = other.enPassantSquare;
			this->cr = other.cr;
			return *this;
		}
	};

}

#endif // !BOARDSTATE_H
