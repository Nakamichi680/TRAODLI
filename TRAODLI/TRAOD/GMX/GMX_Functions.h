#pragma once
#include <set>
#include "TRAOD/GMX/GMX_Classes.h"


bool GMX_Read (const string &filename, GMX_ARCHIVE &gmx);					// Legge directory, file e reGMX_filelist di un GMX
bool GMX_Write (const string &filename, const GMX_ARCHIVE &gmx);				// Scrive un GMX: residenti in testa, poi gli altri e reGMX_filelist
bool GMX_Compare (const GMX_ARCHIVE &original, const GMX_ARCHIVE &rebuilt, const set <uint32_t> &equivalent = set <uint32_t> ());	// Confronta due GMX file per file (l'ordine non conta); equivalent: hash dei file gia' verificati equivalenti dal confronto del formato
bool GMX_IsResident (const string &filename, const string &level, const vector <string> &files);	// Regola dei file residenti dei GMX originali
bool GMX_RoundTrip ();														// Test: legge il GMX in ingresso, lo riscrive e confronta
