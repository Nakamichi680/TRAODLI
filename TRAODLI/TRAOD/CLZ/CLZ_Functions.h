#pragma once


// Dati di un GMX -> contenuto di un file .GMX.CLZ (uint32 dimensione + flusso zlib)
bool CLZ_Compress (const vector <char> &data, vector <char> &out);
