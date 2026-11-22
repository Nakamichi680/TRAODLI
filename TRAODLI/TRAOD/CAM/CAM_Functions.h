#pragma once


// Writer e confronti dei file delle telecamere (vedi LEVEL_Functions.h)
bool CBH_Write (const string &filename, vector <char> &data);			// <LIVELLO>.CBH da Cameras\<LIVELLO>_GAME_CAMERAS.MA
bool CBH_Compare (const string &filename, const vector <char> &original, const vector <char> &rebuilt);
