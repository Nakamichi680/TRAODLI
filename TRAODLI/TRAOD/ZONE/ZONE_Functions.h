#pragma once
#include "Classes.h"
#include "MA/MA_Classes.h"


bool Export_ROOMS (MA_IMPORT &MA, string layername);

bool Export_OBJECTS (MA_IMPORT &MA, string layername);

bool ZONE_Write_Rooms (ostringstream &ZONE_ROOMS_DATA, vector <AOD_ZoneMesh> &MeshesList);

bool isValidZoneName (string layername, string append);


// Writer e confronto dei file ZONE del livello (vedi LEVEL_Functions.h). Fase 1: file estratto senza la geometria PS2
bool ZONE_Write (const string &filename, vector <char> &data);
bool ZONE_Compare (const string &filename, const vector <char> &original, const vector <char> &rebuilt);

// Fase 2 (ZONE_Scene.cpp): stanze, materiali, textures, oggetti e Fakes dalla scena Zones\<LIVELLO>_Z<nn>.MA (oggetti anche
// dalle scene delle altre zone, ZONE_Objects.cpp). orig_slots: slot non vuoti nella zona estratta. 0 = scena assente, -1 = errore
class ZONE_SCENE_RESULT;
int ZONE_FromScene (const string &filename, const vector <char> &orig_materials, const vector <char> &orig_meshes, const vector <bool> &orig_slots, ZONE_SCENE_RESULT &out);
