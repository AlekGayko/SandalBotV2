#include "BoardHistory.h"

#include <iostream>

using namespace std;

namespace SandalBot {

	BoardHistory::BoardHistory() {
		hashHistory = new HashKey[historySize];
		startSearchIndicies = new int[historySize + 1];

		startSearchIndicies[0] = 0;
	}

	BoardHistory::~BoardHistory() {
		delete[] hashHistory;
		delete[] startSearchIndicies;
	}

	// Standard push function which adds new hash and start indice.
	// Also dynamically adjusts size of arrays if needed
	void BoardHistory::push(HashKey value, bool reset) {
		// Double size of arrays if memory has run out
		if (numBoards >= historySize) {
			historySize *= 2;
			HashKey* newHashHistory = new HashKey[historySize];
			int* newSearchIndice = new int[historySize + 1];

			for (int i = 0; i < numBoards; i++) {
				newHashHistory[i] = hashHistory[i];
				newSearchIndice[i] = startSearchIndicies[i];
			}
			newSearchIndice[numBoards] = startSearchIndicies[numBoards];

			delete[] hashHistory;
			delete[] startSearchIndicies;

			hashHistory = newHashHistory;
			startSearchIndicies = newSearchIndice;
		}
		// Push new values
		hashHistory[numBoards] = value;
		startSearchIndicies[numBoards + 1] = reset ? numBoards : startSearchIndicies[numBoards];
		numBoards++; // Increment index
	}

	// Returns a boolean, depending on whether a given hash causes a threefold-repetition
	bool BoardHistory::contains(const HashKey key) const {
		return isSearchRepetition(key, 0);
	}

	bool BoardHistory::isSearchRepetition(const HashKey key, int ply) const {
		int matches = 0;
		for (int i = numBoards - 3; i >= startSearchIndicies[numBoards]; i -= 2) {
			if (hashHistory[i] == key
				&& (numBoards - 1 - i < ply || ++matches == 2))
				return true;
		}
		return false;
	}

	// Resets history by resetting index
	void BoardHistory::clear() {
		numBoards = 0;
		startSearchIndicies[0] = 0;
	}

}