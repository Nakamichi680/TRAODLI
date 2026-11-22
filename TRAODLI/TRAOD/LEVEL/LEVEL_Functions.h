#pragma once


/*------------------------------------------------------------------------------------------------------------------
Writer di un file del livello: ricostruisce il file del gioco dalle scene e dai testi scritti da TRAODLE nella
cartella del livello (TRAODLI_IO.folder_level). Le stringhe convertite in hash vanno calcolate con AOD_Hash.
INPUT: filename (nome del file del gioco in maiuscolo, es. "PARIS1B.CBH")
OUTPUT: data (contenuto del file); false se il file non puo' essere ricostruito
------------------------------------------------------------------------------------------------------------------*/
typedef bool (*LEVEL_WRITER) (const string &filename, vector <char> &data);


/*------------------------------------------------------------------------------------------------------------------
Confronto campo per campo di un file ricostruito con l'originale, per i formati che contengono dati senza significato
(residui di memoria, puntatori del runtime, padding [GARBAGE]) che non si possono riprodurre: confronta solo i dati
che il gioco usa e scrive nel log le differenze.
OUTPUT: true se i due file sono equivalenti per il gioco
------------------------------------------------------------------------------------------------------------------*/
typedef bool (*LEVEL_COMPARE) (const string &filename, const vector <char> &original, const vector <char> &rebuilt);


class LEVEL_FORMAT {
public:
	LEVEL_WRITER write = nullptr;						// nullptr: il file viene copiato dal livello estratto
	LEVEL_COMPARE compare = nullptr;					// nullptr: il file deve essere identico byte per byte
};


bool Import_Level (const string &build_output = "");				// build_output non vuoto: costruzione per l'editor (vedi Build_Level)
bool Build_Level (const string &folder, const string &output);			// TRAODLI.exe --build <cartella livello> <GMX o .GMX.CLZ>
bool Make_LevelFiles (const string &folder, const vector <string> &extensions);	// TRAODLI.exe --make <cartella livello> RMX EVX ...
bool Write_CharacterFile (const string &folder, const string &name, const string &output);	// TRAODLI.exe --chr <cartella livello> <NOME> <file CHR>: il CHR di Characters<NOME>.MA
LEVEL_FORMAT LEVEL_GetFormat (const string &filename);				// Writer e confronto del formato del file
