#pragma once


class MA_SCENE;


// Writer e confronto dei file CHR (vedi LEVEL_Functions.h)
bool CHR_Write (const string &filename, vector <char> &data);			// <NOME>.CHR da Characters\<NOME>.MA (oggetti animati "NODE" e personaggi)
bool CHR_Compare (const string &filename, const vector <char> &original, const vector <char> &rebuilt);

void CHR_EulerMatrix (float rx, float ry, float rz, float m[16]);		// Rotazione XYZ di Maya (gradi) come matrice a vettore riga

class CHR_FACE {							// MESH2 del volto come la scrive CHR_WriteCharacter (per il writer del TMT)
public:
	uint32_t id = 0;						// ID della MESH2 richiesta (TMT_HEADER.BaseId)
	vector <float> pos, normal, uv;			// Per vertice nell'ordine del CHR: posizione e normale (3 float, spazio della bone, non quantizzate), UV (2)
	vector <unsigned int> faces;			// Triangoli (indici dei vertici, orientamento di Maya)
	double world_to_bone[16];				// Inversa della matrice globale della bone (vettore riga): offset dei blend shapes -> spazio della bone
	map <string, vector <int>> index;		// Transform Maya di ogni elemento -> indice nel CHR di ogni suo vertice
};

// Personaggio (CHR_Character.cpp). Con face: solo le mesh, restituisce in face la MESH2 face->id (falso se non esiste)
bool CHR_WriteCharacter (const MA_SCENE &scene, const string &name, vector <char> &data, CHR_FACE *face = nullptr);

// Writer e confronto dei file TMT (TMT_Write.cpp)
bool TMT_Write (const string &filename, vector <char> &data);
bool TMT_Compare (const string &filename, const vector <char> &original, const vector <char> &rebuilt);

bool CHR_CompareCharacter (const string &filename, const vector <char> &original, const vector <char> &rebuilt);
