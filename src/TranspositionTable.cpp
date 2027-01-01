#include "Evaluator.h"
#include "TranspositionTable.h"

#include <iostream>

using namespace std;

namespace SandalBot {

	TranspositionTable::TranspositionTable(int sizeMB) {
		this->size = (sizeMB * 1024ULL * 1024ULL) / sizeof(Entry);
		this->table = new Entry[size];
		this->slotsFilled = EMPTY_BITBOARD;
	}

	TranspositionTable& TranspositionTable::operator=(const TranspositionTable& other) {
		if (this != &other) {
			delete[] table;  // free old memory
			size = other.size;
			slotsFilled = other.slotsFilled;
			table = new Entry[size];
			std::copy(other.table, other.table + size, table);
		}
		return *this;
	}

	// Store position entry
	void TranspositionTable::store(int eval, int16_t depth, int16_t ply, NodeBound nodeType, Move move, HashKey hashKey) {
		size_t index = getIndex(hashKey);
		if (table[index].hash == 0ULL && slotsFilled < size) {
			slotsFilled++; // Update slots filled
		}
		// Move entry into table
		table[index] = Entry(hashKey, evalToTT(eval, ply), depth, nodeType, std::move(move));
	}

	// Clear table
	void TranspositionTable::clear() {
		if (table == nullptr)
			return;
		slotsFilled = EMPTY_BITBOARD;
		delete[] table;
		table = new Entry[size];
	}

	// Checkmate score needs to be recalibrated to currentDepth
	int TranspositionTable::ttToEval(Entry* entry, int alpha, int beta, int16_t depth, int16_t ply) {
		if (entry == nullptr)
			return SCORE_NEGATIVE_INFINITY;

		int eval = isMateScore(entry->eval) ?
						(entry->eval >= 0
							? entry->eval - ply
							: entry->eval + ply)
						: entry->eval;

		if (entry->depth < depth)
			return SCORE_NEGATIVE_INFINITY;
		if (entry->bound == EXACT
			|| (entry->bound == UPPER_BOUND && eval <= alpha)
			|| (entry->bound == LOWER_BOUND && eval >= beta)) {
			return eval;
		}

		return SCORE_NEGATIVE_INFINITY;
	}

	// Checkmate score needs to be adjusted relative to ply
	int TranspositionTable::evalToTT(int eval, int16_t ply) {
		if (isMateScore(eval)) {
			return eval >= 0 ? eval + ply : eval - ply;
		}
		return eval;
	}

}