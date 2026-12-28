#ifndef MOVEORDERER_H
#define MOVEORDERER_H

#include "Types.h"
namespace SandalBot {
	
	class MoveGen;
	struct MovePoint;

	namespace MoveOrder {
		// Heuristically orders an array of moves from best to worst.
		void order(MoveGen* generator);
		void quickSort(MovePoint* start, MovePoint* end);
		void bubbleSort(MovePoint* start, MovePoint* end);
		void insertionSort(MovePoint* start, MovePoint* end, PointValue limit);
		void selectionSort(MovePoint* start, MovePoint* end);
	};

}

#endif