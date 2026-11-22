#pragma once


/*------------------------------------------------------------------------------------------------------------------
Archivio GMX in memoria (formato in GMX_Struct.h).
Residenti: i primi nResident file della directory vengono letti dal gioco in un unico blocco all'avvio del livello
(sysWadLoadResident, Debug.elf: legge sum(Size) bytes dall'offset 2048, quindi i residenti devono essere i primi file,
contigui, con Size multipla di 2048); sysWadFileLoadFile restituisce per questi un puntatore nel blocco invece di
allocare e leggere il file. Gli altri file possono stare in qualsiasi ordine.
------------------------------------------------------------------------------------------------------------------*/


const float GMX_VERSION = 3.6f;							// Versione di tutti i GMX del gioco
const unsigned int GMX_MAX_FILES = 170;					// (2048 - 8) / 12 voci nella directory
const char GMX_FILELIST_NAME[] = "reGMX_filelist";		// File nascosto con le stringhe degli hash (hash del nome cosi' com'e')
const uint8_t GMX_FILELIST_KEY[] = { 0x47, 0x4D, 0x58, 0x52, 0x65, 0x47, 0x4D, 0x58 };	// "GMXReGMX": XOR del contenuto


class GMX_FILE {
public:
	string name;										// Nome del file in maiuscolo ("" se si conosce solo l'hash)
	uint32_t hash = 0;									// GetHashValue(nome in maiuscolo)
	bool resident = false;
	vector <char> data;
};


class GMX_ARCHIVE {
public:
	float version = GMX_VERSION;
	vector <GMX_FILE> files;							// Senza il file reGMX_filelist
	vector <string> strings;							// Contenuto del file reGMX_filelist (una stringa per riga)
};
