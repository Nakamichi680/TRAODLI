#pragma once


// Writer e confronto del file dei gruppi di eventi (vedi LEVEL_Functions.h)
bool EVX_Write (const string &filename, vector <char> &data);			// <LIVELLO>.EVX da Scripts\<LIVELLO>_EVENTS.txt e _TEMPLATES.txt
bool EVX_Compare (const string &filename, const vector <char> &original, const vector <char> &rebuilt);
bool EVX_GroupHashes (const string &level, vector <uint32_t> &hashes);	// Hash dei gruppi di eventi in ordine (indice = RMX_MSG.Param)
