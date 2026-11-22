#pragma once
#include <array>
#include <map>
#include "TRAOD/ZONE/ZONE_Struct.h"
#include "TRAOD/MAT/MAT_Functions.h"


/*------------------------------------------------------------------------------------------------------------------
Funzioni comuni alla ricostruzione delle stanze (ZONE_Scene.cpp) e degli oggetti (ZONE_Objects.cpp) dei file ZONE dalle
scene di Maya.
------------------------------------------------------------------------------------------------------------------*/


class MA_SCENE;
class MA_NODE;


struct ZONE_M44 {												// Matrice 4x4 a vettore riga
	double m[16];
	ZONE_M44 () { for (int i = 0; i < 16; i++) m[i] = (i % 5 == 0) ? 1 : 0; }
};

ZONE_M44 ZONE_Mul (const ZONE_M44 &a, const ZONE_M44 &b);
ZONE_M44 ZONE_Local (const MA_NODE &n);							// S * R (XYZ) * T del transform (pivot ignorati)
ZONE_M44 ZONE_World (const MA_SCENE &scene, const string &node);
ZONE_M44 ZONE_Relative (const MA_SCENE &scene, const string &node, const string &ancestor);	// Dal nodo allo spazio di ancestor
string ZONE_NodeOf (const string &plug);						// "nodo.attributo" -> "nodo"
inline bool ZONE_IsObjectCollisionLayer (const string &layer)		// Layer delle collisioni degli oggetti: ..._Objects_Collisions
{
	auto Ends = [&layer](const char *tail) { size_t n = strlen(tail); return layer.size() >= n && layer.compare(layer.size() - n, n, tail) == 0; };
	return Ends("_Objects_Collisions");
}
bool ZONE_Inside (const MA_SCENE &scene, const MA_NODE &n, const string &group);	// n e' un discendente di group
const MA_NODE *ZONE_MeshShape (const MA_SCENE &scene, const string &transform);	// Shape mesh (non intermedia) del transform

// Zone dal file di progetto (<LIVELLO>.PRJ, righe "zone"): ogni ID e' associato a una scena Maya e a un gruppo che contiene le stanze e gli
// oggetti della zona (nome libero). Le zone non associate non entrano nel livello e le scene / i gruppi non associati nemmeno
bool ZONE_Link (const string &zone, string &path, string &group);			// "Z00" -> percorso assoluto della scena e gruppo; false se non associata
bool ZONE_LoadScene (const string &zone, MA_SCENE &scene, string &path);	// Legge la scena e toglie tutto cio' che sta fuori dal gruppo della zona
vector <string> ZONE_LinkedZones ();										// "Z00", "Z01", ... associate nel progetto, per ID


struct ZONE_VERTEX {
	float p[3], uv1[2], uv2[2];
	double n[3];
	uint8_t col[3];
	double tg[3] = {0, 0, 0}, bn[3] = {0, 0, 0};
};


struct ZONE_ELEMENT {											// Una mesh di Maya = un elemento (un materiale)
	vector <ZONE_VERTEX> vertices;
	vector <unsigned int> tris;									// Indici locali, orientamento di Maya
	string material;											// Nodo del materiale ("" = nessuno)
	bool double_sided = true;
	int mat = -1;												// Materiale risolto (indice in ZONE_MATDEFS)
};

// Mesh di Maya -> elemento: vertici trasformati da w, meno origin
bool ZONE_ReadMesh (const MA_SCENE &scene, const MA_NODE &transform, const ZONE_M44 &w, const double origin[3], ZONE_ELEMENT &el);


// Materiale per contenuto: record con gli indici degli slot locali a textures
class ZONE_MATDEFS {
public:
	vector <ZONE_MATERIALS_LIST> records;
	vector <MAT_TEXTURE> textures;
};

// Risolve i materiali di Maya degli elementi di una scena (tipo dalla rete di nodi, textures): el->mat = indice in defs
bool ZONE_ResolveMaterials (const MA_SCENE &scene, const string &folder, const string &prefix, const string &filename, const vector <ZONE_ELEMENT*> &elements, ZONE_MATDEFS &defs);


// Materiali e textures di una zona, uniti per contenuto
class ZONE_MATLIST {
public:
	int Add (const ZONE_MATDEFS &defs, int index);				// Indice nella lista della zona del materiale defs[index]
	int AddRecord (ZONE_MATERIALS_LIST record, const vector <MAT_TEXTURE> &textures);	// Record con slot che indicizzano textures
	void Write (vector <char> &out) const;						// Sezione materiali e textures
	size_t Materials () const { return materials.size(); }
	size_t Textures () const { return textures.size(); }
private:
	vector <ZONE_MATERIALS_LIST> materials;
	vector <MAT_TEXTURE> textures;
	map <string, int> material_keys, texture_keys;
	int AddTexture (const MAT_TEXTURE &texture);
};


// Blocco della geometria PC (header di 13 parole, vertici, strip, elementi): un elemento per ZONE_ELEMENT, Material_Ref =
// materials[e]. Bounding box dei vertici in box (min, max). false se lo strip non si costruisce o ci sono troppi vertici.
bool ZONE_BuildBlock (const vector <ZONE_ELEMENT> &elements, const vector <int> &materials, const string &name, vector <char> &block, float box[6]);
void ZONE_EmptyBlock (vector <char> &block);					// Blocco senza geometria (copie, collisioni, mesh solo PS2)


// Oggetti (slot) di una zona dalle scene del livello (ZONE_Objects.cpp)
class ZONE_OBJECTS {
public:
	vector <vector <char>> slots;								// Lista di comandi (bounding box + comandi) di ogni slot, vuota = slot vuoto
	vector <ZONE_OBJECT_INFO> infos;							// Puntatori (DATA_PTR, CollisionPtr) scritti da ZONE_Write
	vector <vector <char>> collisions;							// Nodo ZONE_OBJECT_COLLISION (puntatori da fissare) + triangoli + TLIST
	vector <vector <char>> blocks;								// Geometria PC di ogni mesh
};

// Risultato di ZONE_FromScene (sezioni che sostituiscono quelle del file estratto)
class ZONE_SCENE_RESULT {
public:
	vector <uint32_t> rooms;									// Ordine della tabella delle stanze
	vector <char> materials, meshes;							// TEXTURE_PTR .. MESH_PTR, MESH_PTR .. EOF_PTR
	vector <ZONE_FAKES_ELEMENT> fakes;
	bool objects = false;										// Oggetti ricostruiti (slots, infos, collisions validi)
	vector <vector <char>> slots;
	vector <ZONE_OBJECT_INFO> infos;
	vector <vector <char>> collisions;
};

// zone = estensione (es. "Z00"); original_slots = slot non vuoti nella zona estratta (numero = nSlots originale).
// 0 = nessun oggetto nelle scene (oggetti originali), 1 = ricostruiti, -1 = errore
int ZONE_BuildObjects (const string &filename, const string &zone, const MA_SCENE &scene, const vector <bool> &original_slots, ZONE_MATLIST &list, ZONE_OBJECTS &out);
