#pragma once

namespace RuntimeData {

	struct WordsOfPower : iListable <RE::TESWordOfPower> {

		//Absorb Shout
		Entry(GTSWordAb1,          GTSP, 0x5B5551); // "Sor"
		Entry(GTSWordAb2,          GTSP, 0x9120CB); // "Vor"
		Entry(GTSWordAb3,          GTSP, 0x9120CC); // "Aete"

		//Calamity Shout
		Entry(GTSWordCatastrophe1, GTSP, 0x5ED063); // "Des"
		Entry(GTSWordCatastrophe2, GTSP, 0x9120CF); // "Eind"
		Entry(GTSWordCatastrophe3, GTSP, 0x9120D0); // "Wor"
	};
}