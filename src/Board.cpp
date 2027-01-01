#include "Bitboards.h"
#include "Board.h"
#include "BoardState.h"
#include "Evaluator.h"
#include "FEN.h"
#include "MoveGen.h"
#include "PieceEvaluations.h"
#include "Types.h"
#include "ZobristHash.h"

#include <algorithm>
#include <cassert>
#include <iostream>
#include <stdexcept>
#include <string>
#include <chrono>
#include <thread>

using namespace std;

namespace SandalBot {

	Board::Board() {
		loadPosition(FEN::startpos);
	}

	// Parses a given FEN string and initialises position accordingly
	void Board::loadPosition(std::string_view fen) {
		PositionInfo newPos { FEN::fenToPosition(fen) }; // Extract info from FEN string
		std::copy(std::begin(newPos.squares), std::end(newPos.squares), squares); // Overwrite board squares

		stateHistory.clear();
		history.clear();

		Square enPassantSquare = newPos.enPassantSquare;
		int fiftyMoveCounter = newPos.fiftyMoveCount;
		CastlingRights cr = newPos.cr;

		std::fill(pieceCount, pieceCount + int(PIECE_NB), 0);
		std::fill(sideValues, sideValues + int(COLOR_NB), 0);
		std::fill(pieceSquareValues, pieceSquareValues + int(COLOR_NB), 0);
		std::fill(MMPieces, MMPieces + int(COLOR_NB), 0);

		for (Square sq = START_SQUARE; sq < SQUARES_NB; ++sq) {
			Piece piece = squares[sq];

			if (piece == NO_PIECE) {
				continue;
			}

			PieceType type = typeOf(piece);
			Color color = colorOf(piece);

			pieceCount[piece] += 1;

			sideValues[color] += pieceScores[type];
			pieceSquareValues[color] += PieceEvaluations::sqEvals[type][color == WHITE ? sq : flipRow(sq)];

			if (type != PAWN && type != KING) {
				MMPieces[color] += 1;
			} else if (type == KING) {
				kingSquares[color] = sq;
			}
		}

		// If number of kings of either side isn't one, illegal board position
		if (pieceCount[W_KING] != 1 || pieceCount[B_KING] != 1) {
			assert(false && "Illegal number of kings");
			loadPosition(FEN::startpos);
			return;
		}

		// Init the histories and state of the board
		mMoveCounter = newPos.moveCount;
		mSideToMove = newPos.sideToMove;

		BoardState newState = BoardState(NO_PIECE, enPassantSquare, cr, fiftyMoveCounter, EMPTY_BITBOARD, Move{});
		stateHistory.push(newState);
		state = &stateHistory.back();
		state->zobristHash = ZobristHash::hashBoard(this);
		history.push(state->zobristHash, false);

		initBitboards(); // Init bitboards

		bool inCheck = threatsBB(kingSquares[mSideToMove], mSideToMove);
		setCheckState(inCheck);
	}

	// Synchronise the board position with the bitboards
	void Board::initBitboards() {
		std::fill(typesBB, typesBB + int(PIECE_TYPE_NB), EMPTY_BITBOARD);
		std::fill(colorsBB, colorsBB + int(COLOR_NB), EMPTY_BITBOARD);

		for (Square sq = START_SQUARE; sq < SQUARES_NB; ++sq) {
			Piece piece = squares[sq];
			if (piece == NO_PIECE) {
				continue;
			}

			PieceType type = typeOf(piece);
			Color color = colorOf(piece);

			typesBB[type] ^= 1ULL << sq;
			typesBB[ALL_PIECES] ^= 1ULL << sq;
			colorsBB[color] ^= 1ULL << sq;
		}
	}

	void Board::makeMove(Move move) {
		bool checkGiven = givesCheck(move);
		makeMove(move, checkGiven);
	}

	// Enact a move on the board
	void Board::makeMove(Move move, bool checkGiven) {
		Square from = move.from();
		Square to = move.to();
		Move::Flag flag = move.flag();
		Piece piece = squares[from];

		Square capturedSquare = to;
		Piece capturedPiece = squares[capturedSquare];
		
		Square enPassantSquare = NONE_SQUARE;
		CastlingRights cr = state->cr;
		Bitboard newZobristHash = state->zobristHash;
		int fiftyMoveCounter = (piece == makePiece(PAWN, mSideToMove) || capturedPiece != NO_PIECE) ? 0 : state->fiftyMoveCounter + 1;

		assert(typeOf(capturedPiece) != KING);
		assert(piece != NO_PIECE);

		newZobristHash ^= ZobristHash::whiteMoveHash; // Change hash move side
		
		if (state->enPassantSquare != NONE_SQUARE)
			newZobristHash ^= ZobristHash::enPassantHash[state->enPassantSquare];

		if (flag == Move::Flag::EN_PASSANT) {
			capturedSquare -= pawnPush(mSideToMove);
			capturedPiece = squares[capturedSquare];
		}

		if (capturedPiece != NO_PIECE) {
			deletePiece(capturedSquare);

			PieceType type = typeOf(capturedPiece);

			if (type == ROOK) {
				cr = cancelRookCastlingRights(cr, ~mSideToMove, capturedSquare);
			}

			newZobristHash ^= ZobristHash::pieceHashes[~mSideToMove][type][capturedSquare];
		}

		movePiece(from, to);
		newZobristHash ^= ZobristHash::pieceHashes[mSideToMove][typeOf(piece)][from] ^ ZobristHash::pieceHashes[mSideToMove][typeOf(piece)][to];

		if (move.isPromotion()) {
			Piece promotionPiece = makePiece(PieceType(flag), mSideToMove); // Move flag promotions inherit piecetype values
			deletePiece(to);
			placePiece(promotionPiece, to);
			newZobristHash ^= ZobristHash::pieceHashes[mSideToMove][typeOf(piece)][to] ^ ZobristHash::pieceHashes[mSideToMove][typeOf(promotionPiece)][to];
		} else if (flag == Move::Flag::CASTLE) {
			Square rookFrom = rCastleFrom(from, to);
			Square rookTo = rCastleTo(from, to);

			movePiece(rookFrom, rookTo);
			newZobristHash ^= ZobristHash::pieceHashes[mSideToMove][ROOK][rookFrom] ^ ZobristHash::pieceHashes[mSideToMove][ROOK][rookTo];
		} else if (flag == Move::Flag::PAWN_TWO_SQUARES) {
			enPassantSquare = to - pawnPush(mSideToMove);
			newZobristHash ^= ZobristHash::enPassantHash[enPassantSquare];
		}

		switch (typeOf(piece)) {
		case KING:
			cr = cancelCastlingRights(cr, mSideToMove);
			break;
		case ROOK:
			cr = cancelRookCastlingRights(cr, mSideToMove, from);
			break;
		}

		newZobristHash ^= ZobristHash::castlingRightsHash[int(state->cr)]
			^ ZobristHash::castlingRightsHash[int(cr)];

		stateHistory.push(BoardState(capturedPiece, enPassantSquare, cr, fiftyMoveCounter, newZobristHash, move));

		state = &stateHistory.back();

		bool reset = (capturedPiece != NO_PIECE) || (typeOf(piece) == PAWN);

		history.push(state->zobristHash, reset);

		mMoveCounter++;
		mSideToMove = ~mSideToMove;

		setCheckState(checkGiven);
	}

	// Roll back state of board from move
	void Board::unMakeMove() {
		mSideToMove = ~mSideToMove;
		mMoveCounter--;

		Move move = state->prevMove;
		Square from = move.from();
		Square to = move.to();
		Piece piece = squares[to];
		Piece capturedPiece = state->capturedPiece;
		Move::Flag flag = move.flag();

		if (move.isPromotion()) {
			deletePiece(to);
			placePiece(makePiece(PAWN, mSideToMove), to);
		} else if (flag == Move::Flag::CASTLE) {
			Square rookFrom = rCastleFrom(from, to);
			Square rookTo = rCastleTo(from, to);

			movePiece(rookTo, rookFrom);
		}

		movePiece(to, from);

		if (capturedPiece != NO_PIECE) {
			Square capturedSquare = to;

			if (flag == Move::Flag::EN_PASSANT) {
				capturedSquare -= pawnPush(mSideToMove);
			}

			placePiece(capturedPiece, capturedSquare);
		}

		// Rollback states
		history.pop();
		stateHistory.pop();
		state = &stateHistory.back();
	}

	// Prints the formatted board position, FEN representation, and the zobrist hash
	void Board::printBoard() const {
		string result = "";

		for (int y = 0; y < 8; y++) {
			result += "+---+---+---+---+---+---+---+---+\n";

			for (int x = 0; x < 8; x++) {
				int squareIndex = CoordHelper::coordToIndex(y, x);

				Piece piece = squares[squareIndex];

				result += "| ";
				result += pieceToSymbol(piece);
				result += " ";

				if (x == 7) {
					// Show rank number
					result += "| " + to_string(8 - y);
					result += '\n';
				}
			}

			if (y == 7) {
				// Show file names
				result += "+---+---+---+---+---+---+---+---+\n";
				const string fileNames = "  a   b   c   d   e   f   g   h  \n";
				const string fileNamesRev = "  h   g   f   e   d   c   b   a  \n";
				result += fileNames;
				result += '\n';
			}
		}

		result += "Fen: ";
		result += FEN::generateFEN(this);
		result += '\n';

		result += "Key: ";
		result += to_string(state->zobristHash);
		result += '\n';

		cout << result << endl;
	}

	void Board::printBitboards() const {
		std::cout << "Piece Type Bitboards:\n";

		for (PieceType type = PAWN; type < PIECE_TYPE_NB; ++type) {
			std::cout << pieceToSymbol(makePiece(type, WHITE)) << " Bitboard:\n";
			printBB(typesBB[type]);
		}

		std::cout << "\nColor Bitboards:\n";

		printBB(colorsBB[BLACK]);
		printBB(colorsBB[WHITE]);

		std::cout << "\nAll Pieces Bitboards:\n";

		printBB(typesBB[ALL_PIECES]);
	}

	void Board::movePiece(Square from, Square to) {
		Piece piece = squares[from];
		
		Bitboard fromTo = (1ULL << from) | (1ULL << to);

		assert(piece != NO_PIECE);
		assert(squares[to] == NO_PIECE);

		typesBB[typeOf(piece)] ^= fromTo;
		colorsBB[colorOf(piece)] ^= fromTo;
		typesBB[ALL_PIECES] ^= fromTo;

		squares[to] = squares[from];
		squares[from] = NO_PIECE;

		Square evalFrom = colorOf(piece) == WHITE ? from : flipRow(from);
		Square evalTo = colorOf(piece) == WHITE ? to : flipRow(to);

		pieceSquareValues[colorOf(piece)] += PieceEvaluations::sqEvals[typeOf(piece)][evalTo] 
			- PieceEvaluations::sqEvals[typeOf(piece)][evalFrom];

		if (typeOf(piece) == KING) {
			kingSquares[colorOf(piece)] = to;
		}
	}

	void Board::placePiece(Piece piece, Square sq) {
		assert(piece != NO_PIECE);
		assert(typeOf(piece) != KING);

		Bitboard sqBB = 1ULL << sq;

		typesBB[typeOf(piece)] |= sqBB;
		colorsBB[colorOf(piece)] |= sqBB;
		typesBB[ALL_PIECES] |= sqBB;

		pieceCount[piece] += 1;

		squares[sq] = piece;

		Square evalSq = colorOf(piece) == WHITE ? sq : flipRow(sq);

		sideValues[colorOf(piece)] += pieceScores[typeOf(piece)];
		pieceSquareValues[colorOf(piece)] += PieceEvaluations::sqEvals[typeOf(piece)][evalSq];

		if (typeOf(piece) != PAWN) {
			MMPieces[colorOf(piece)] += 1;
		}
	}

	void Board::deletePiece(Square sq) {
		Piece piece = squares[sq];

		assert(piece != NO_PIECE);
		assert(typeOf(piece) != KING);

		Bitboard captureBB = 1ULL << sq;

		typesBB[typeOf(piece)] &= ~captureBB;
		colorsBB[colorOf(piece)] &= ~captureBB;
		typesBB[ALL_PIECES] &= ~captureBB;

		pieceCount[piece] -= 1;

		squares[sq] = NO_PIECE;

		Square evalSq = colorOf(piece) == WHITE ? sq : flipRow(sq);
		sideValues[colorOf(piece)] -= pieceScores[typeOf(piece)];
		pieceSquareValues[colorOf(piece)] -= PieceEvaluations::sqEvals[typeOf(piece)][evalSq];

		if (typeOf(piece) != PAWN) {
			MMPieces[colorOf(piece)] -= 1;
		}
	}


	template<Color Us>
	inline Bitboard Board::sliderBlockers() {
		Square kSq = kingSquares[Us];
		Bitboard blockers = EMPTY_BITBOARD;
		state->pinners[~Us] = EMPTY_BITBOARD;

		Bitboard attackers = ((getMovementBoard<ROOK>(kSq, EMPTY_BITBOARD) & pieces(ROOK, QUEEN))
								| (getMovementBoard<BISHOP>(kSq, EMPTY_BITBOARD) & pieces(BISHOP, QUEEN))) & colorsBB[~Us];
		Bitboard nonAttackers = typesBB[ALL_PIECES] & ~attackers & ~(1ULL << kSq);

		while (!isEmpty(attackers)) {
			Square sq = popLSB(attackers);
			Bitboard pinBlockers = getLineBetweenBB(kSq, sq) & nonAttackers;

			if (pinBlockers && !moreThanOne(pinBlockers)) {
				blockers |= pinBlockers;
				if (pinBlockers & colorsBB[Us]) {
					state->pinners[~Us] |= (1ULL << sq);
				}
			}
		}

		return blockers;
	}

	void Board::setCheckState(bool checkGiven) {
		state->checkBlockers[WHITE] = sliderBlockers<WHITE>();
		state->checkBlockers[BLACK] = sliderBlockers<BLACK>();

		Square kSq = kingSquares[mSideToMove];
		Square themKSq = kingSquares[~mSideToMove];

		

		state->checkSquares[PAWN] = getPawnAttackMoves(themKSq, ~mSideToMove);
		state->checkSquares[KNIGHT] = getMovementBoard<KNIGHT>(themKSq, EMPTY_BITBOARD);
		state->checkSquares[BISHOP] = getMovementBoard<BISHOP>(themKSq, typesBB[ALL_PIECES]);
		state->checkSquares[ROOK] = getMovementBoard<ROOK>(themKSq, typesBB[ALL_PIECES]);
		state->checkSquares[QUEEN] = state->checkSquares[BISHOP] | state->checkSquares[ROOK];
		state->checkSquares[KING] = EMPTY_BITBOARD;

		state->checkBB = checkGiven ? threatsBB(kSq, mSideToMove) : EMPTY_BITBOARD;
	}

	Bitboard Board::threatsBB(Square sq, Color color) const {
		return colorsBB[~color] & (
			   (getPawnAttackMoves(sq, color) & pieces(PAWN))
			|  (getMovementBoard<KNIGHT>(sq, EMPTY_BITBOARD) & pieces(KNIGHT))
			|  (getMovementBoard<BISHOP>(sq, typesBB[ALL_PIECES]) & pieces(BISHOP, QUEEN))
			|  (getMovementBoard<ROOK>(sq, typesBB[ALL_PIECES]) & pieces(ROOK, QUEEN))
			|  (getMovementBoard<KING>(sq, EMPTY_BITBOARD) & pieces(KING))
		);
	}

	Bitboard Board::threatsBB(Square sq, Color color, Bitboard occupied) const {
		return colorsBB[~color] & (
			(getPawnAttackMoves(sq, color) & pieces(PAWN))
			| (getMovementBoard<KNIGHT>(sq, EMPTY_BITBOARD) & pieces(KNIGHT))
			| (getMovementBoard<BISHOP>(sq, occupied) & pieces(BISHOP, QUEEN))
			| (getMovementBoard<ROOK>(sq, occupied) & pieces(ROOK, QUEEN))
			| (getMovementBoard<KING>(sq, EMPTY_BITBOARD) & pieces(KING))
		);
	}

	Bitboard Board::attacksBB(Color color, PieceType type) const {
		if (type == NO_PIECE_TYPE) {
			return (
				attacksBB(color, KING) | attacksBB(color, PAWN) | attacksBB(color, KNIGHT)
				| attacksBB(color, BISHOP) | attacksBB(color, ROOK) | attacksBB(color, QUEEN)
			);
		}

		Bitboard piecesBB = pieces() & sidePieces(color);
		Bitboard attacks = EMPTY_BITBOARD;

		while (!isEmpty(piecesBB)) {
			Square sq = popLSB(piecesBB);
			Bitboard movement = getAttackBoard(sq, color, type, pieces());
			movement &= ~colorsBB[color];

			attacks |= movement;
		}

		return attacks;
	}
	
	// Returns true if move (assumed pseudolegal) gives check
	bool Board::givesCheck(Move move) const {
		Square from = move.from();
		Square to = move.to();
		PieceType type = typeOf(squares[from]);

		Square kSq = kingSquares[~mSideToMove];

		// Direct Check
		if (state->checkSquares[type] & (1ULL << to)) {
			return true;
		}

		// Discovered Check
		if ((state->checkBlockers[~mSideToMove] & (1ULL << from))
			&& !(getLineBB(from, to) & (1ULL << kSq))) {
			return true;
		}

		switch (move.flag()) {
		case Move::Flag::NO_FLAG:
			return false;
		case Move::Flag::EN_PASSANT:
		{
			Square capturedSquare = to - pawnPush(mSideToMove);
			Bitboard blockers = ((typesBB[ALL_PIECES] & ~(1ULL << from)) & ~(1ULL << capturedSquare)) | (1ULL << to);
			return (getMovementBoard<ROOK>(kSq, blockers) & (pieces(QUEEN, ROOK) & colorsBB[mSideToMove]))
				| (getMovementBoard<BISHOP>(kSq, blockers) & (pieces(QUEEN, BISHOP) & colorsBB[mSideToMove]));
		}
		case Move::Flag::CASTLE:
		{
			Square rookTo = rCastleTo(from, to);
			return (getMovementBoard<ROOK>(rookTo, EMPTY_BITBOARD) & (1ULL << kSq)) 
				&& (getMovementBoard<ROOK>(rookTo, (typesBB[ALL_PIECES] & ~(1ULL << from)) | (1ULL << to)) & (1ULL << kSq));
		}
		default: // Promotion
			return getAttackBoard(to, mSideToMove /*irrelevant*/, PieceType(move.flag()), typesBB[ALL_PIECES] & ~(1ULL << from)) & (1ULL << kSq);
		}
	}

	// Returns true if move (assumed pseudolegal) is legal
	bool Board::legalMove(Move move) const {
		Square from = move.from();
		Square to = move.to();
		Move::Flag moveType = move.flag();
		Square kSq = kingSquares[mSideToMove];

		if (moveType == Move::Flag::EN_PASSANT) {
			Square captureSq = to - pawnPush(mSideToMove);
			Bitboard blockers = (pieces() & ~(1ULL << from) & ~(1ULL << captureSq)) | (1ULL << to);

			return !(getMovementBoard<ROOK>(kSq, blockers) & (pieces(QUEEN, ROOK) & colorsBB[~mSideToMove]))
				&& !(getMovementBoard<BISHOP>(kSq, blockers) & (pieces(QUEEN, BISHOP) & colorsBB[~mSideToMove]));
		} else if (moveType == Move::Flag::CASTLE) {
			Direction castleDir = to > from ? EAST : WEST;
			if (threatsBB(from + castleDir, mSideToMove)) {
				return false;
			} else if (threatsBB(Square(from + 2 * castleDir), mSideToMove)) {
				return false;
			}
		}

		if (from == kSq) { // If moving king
			return !(threatsBB(to, mSideToMove, pieces() & ~(1ULL << kSq)));
		}

		if (from != kSq && !isEmpty(checkBB())) {
			if (moreThanOne(checkBB()))
				return false;

			Square checker = LSB(checkBB());
			Square capturedSquare = moveType == Move::Flag::EN_PASSANT
				? to - pawnPush(mSideToMove)
				: to;

			if (capturedSquare != checker
				&& !(getLineBetweenBB(kSq, checker) & (1ULL << to))) {
				return false;
			}
		}

		return !(state->checkBlockers[mSideToMove] & (1ULL << from)) || (getLineBB(from, to) & (1ULL << kSq));
	}

	// Tests if a move is pseudolegal. Does not cover all edge cases like promotions or checks
	bool Board::pseudolegal(Move move) const {
		Square from = move.from();
		Square to = move.to();
		Move::Flag flag = move.flag();
		PieceType type = typeOf(squares[from]);
		Color color = colorOf(squares[from]);

		// If moving nothing or moving other side piece
		if (type == NO_PIECE_TYPE || color != mSideToMove) {
			return false;
		}
		// If capturing own piece
		if ((1ULL << to) & sidePieces(mSideToMove)) {
			return false;
		}

		Bitboard toBB = 1ULL << to;
		Bitboard moveBB;
		
		// Ensure flags can only be set on certain piece types
		switch (flag) {
		case Move::Flag::CASTLE:
			if (type != KING) {
				return false;
			}
			break;
		case Move::Flag::EN_PASSANT:
		case Move::Flag::PAWN_TWO_SQUARES:
			if (type != PAWN)
				return false;
			break;
		case Move::Flag::NO_FLAG:
			break;
		default: // Promotion flags
			if (type != PAWN)
				return false;
			break;
		}

		if (type == PAWN) {
			Direction push = pawnPush(mSideToMove);
			Row promotionRow = mSideToMove == WHITE ? ROW_8 : ROW_1;
			Row startRow = mSideToMove == WHITE ? ROW_2 : ROW_7;
			bool attacksTo = !isEmpty(getPawnAttackMoves(from, mSideToMove) & toBB);
			if (flag == Move::Flag::EN_PASSANT)
				return to == state->enPassantSquare && attacksTo && squares[to] == NO_PIECE
					&& squares[to - push] == makePiece(PAWN, ~mSideToMove);
			if (flag == Move::Flag::PAWN_TWO_SQUARES)
				return toRow(from) == startRow && to == from + push + push
					&& squares[from + push] == NO_PIECE && squares[to] == NO_PIECE;
			if (flag != Move::Flag::NO_FLAG && !move.isPromotion())
				return false;
			if ((toRow(to) == promotionRow) != move.isPromotion())
				return false;
			return (to == from + push && squares[to] == NO_PIECE)
				|| (attacksTo && squares[to] != NO_PIECE);
		} else if (flag == Move::Flag::CASTLE) {
			Square kingHome = mSideToMove == WHITE ? E1 : E8;
			if (from != kingHome || !isEmpty(checkBB()))
				return false;
			if (to == kingHome + EAST + EAST)
				return canShortCastle(mSideToMove, state->cr)
					&& squares[mSideToMove == WHITE ? H1 : H8] == makePiece(ROOK, mSideToMove)
					&& isEmpty(emptyShortCastleSQ[mSideToMove] & pieces());
			if (to == kingHome + WEST + WEST)
				return canLongCastle(mSideToMove, state->cr)
					&& squares[mSideToMove == WHITE ? A1 : A8] == makePiece(ROOK, mSideToMove)
					&& isEmpty(emptyLongCastleSQ[mSideToMove] & pieces());
			return false;
		} else {
			moveBB = getAttackBoard(from, mSideToMove, type, pieces());
		}

		return toBB & moveBB;
	}

	// seeGE (Static Exchnage Evaluation Greater than or Equal) evaluates whether a capturing move
	// causes a series of exchanges which gains or loses material. Used to determine whether a capture
	// is 'good' or 'bad'.
	bool Board::seeGE(Move move, int threshold) const {
		return true;
	}

}