#pragma once


// Writer e confronti dei file dei filmati (vedi LEVEL_Functions.h)
bool TXT_Write (const string &filename, vector <char> &data);			// <FILMATO>.TXT da Cameras\<FILMATO>_SWITCHES.txt
bool TXT_Compare (const string &filename, const vector <char> &original, const vector <char> &rebuilt);
bool CSS_Write (const string &filename, vector <char> &data);			// <FILMATO>.CSS da Subtitles\<FILMATO>.txt
bool CSS_Compare (const string &filename, const vector <char> &original, const vector <char> &rebuilt);
