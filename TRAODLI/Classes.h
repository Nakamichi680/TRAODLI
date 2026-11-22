#pragma once
#include "stdafx.h"


enum class AEFileType {LVC, TXS, AST, MDC, SEQ, CLU, AWAD, FNT, LINK, UNKNOWN};
enum class AoDFileType {CAL, CHR, CSS, TXT, CAM, CBH, CLN, EVX, POS, RMX, SCX, TMS, TMT, XXX, ZONE, UNKNOWN};
enum class MeshType {ROOM, OBJECT};
enum class BMPType {RGBA, BGRA, RGB, BGR, GRAYSCALE};
enum class TGAType {RGBA, BGRA, RGB, BGR, GRAYSCALE};
enum class DDSType {DXT1, DXT3, DXT5};
/*enum class AoDMaterialType {NONE,
							DIFFUSE,
							BUMP,
							DIFFUSEBUMP,
							LIGHT,
							DIFFUSELIGHT,
							BUMPLIGHT,
							DIFFUSEBUMPLIGHT,
							DIFFUSEENVELOPE,
							DIFFUSEBUMPENVELOPE,
							DIFFUSEENVELOPELIGHT,
							DIFFUSEBUMPENVELOPELIGHT,
							FUR,
							GREEN,
							GLOW,
							SNOW,
							GLASS,
							DIFFUSESPECULAR,
							DIFFUSEBUMPSPECULAR,
							DIFFUSESPECULARENVELOPE,
							DIFFUSEBUMPSPECULARENVELOPE,
							IRIDESCENCE,
							HAIR,
							METAL,
							SKIN};*/
//enum class AoDBlendingType {NORMAL, SUBTRACT, OVERLAY};
enum class MaterialType {LAMBERT, PHONG, BLINN};
enum class InputType {MA, GMX, LEVEL};					// Tipo di input: scena Maya ASCII, file GMX (test), cartella di livello estratta da TRAODLE


class TRAODLI_IO_CLASS {
public:
	TCHAR Console_OldTitle[MAX_PATH];
	LPCWSTR Console_NewTitle = L"Tomb Raider - The Angel of Darkness Level Importer  (by Nakamichi680)";
	LPWSTR folder_exe_lpwstr = new TCHAR[MAX];			// Cartella in cui si trova il programma
	LPWSTR folder_ma_lpwstr = new TCHAR[MAX];			// Cartella in cui si trova il file MA
	string folder_ma;									// Cartella in cui si trova il file MA con backslash \ alla fine del nome (non usare per cambiare cartella)
	LPWSTR folder_output_lpwstr = new TCHAR[MAX];		// Cartella in cui verranno esportati i file creati da TRAODLI
	string folder_output;								// Cartella in cui verranno esportati i file creati da TRAODLI con backslash \ alla fine del nome
	string file_ma;										// Nome del file Maya ASCII (può avere estensione solo estensione MA)
	string ma_name;										// Nome del file Maya ASCII senza estensione
	LPWSTR folder_temp_lpwstr = new TCHAR[MAX];			// Cartella temporanea di lavoro per le varie subroutines
	string folder_temp;									// Cartella temporanea di lavoro per le varie subroutines con backslash \ alla fine del nome
	InputType input = InputType::MA;					// Tipo di input
	string level;										// Nome del livello in maiuscolo (input GMX e LEVEL)
	string folder_level;								// Cartella del livello estratto da TRAODLE con backslash \ alla fine del nome (input LEVEL)
	string file_gmx;									// GMX in ingresso (input GMX) o GMX originale accanto alla cartella del livello (input LEVEL, puo' non esistere)
};


class vec2 {
public:
	float x;
	float y;
	vec2(float a = 0, float b = 0) : x(a), y(b) {}
};


struct vec3 {
	float x, y, z;

	// Costruttore
	vec3(float x = 0.0f, float y = 0.0f, float z = 0.0f)
		: x(x), y(y), z(z) {}

	// Uguaglianza
	bool operator==(const vec3& other) const {
		return x == other.x && y == other.y && z == other.z;
	}

	// Prodotto scalare
	float dot(const vec3& other) const {
		return x * other.x + y * other.y + z * other.z; 
	}

	// Prodotto vettoriale
	vec3 cross(const vec3& other) const {
		return {
			y * other.z - z * other.y,
			z * other.x - x * other.z,
			x * other.y - y * other.x
		};
	}

	// Somma vettore + vettore
	vec3 operator+(const vec3& other) const {
		return vec3(x + other.x, y + other.y, z + other.z);
	}

	// Sottrazione vettore - vettore
	vec3 operator-(const vec3& other) const {
		return vec3(x - other.x, y - other.y, z - other.z);
	}

	// Moltiplicazione vettore * scalare
	vec3 operator*(float scalar) const {
		return vec3(x * scalar, y * scalar, z * scalar);
	}

	// Moltiplicazione scalare * vettore (friend per simmetria)
	friend vec3 operator*(float scalar, const vec3& v) {
		return v * scalar;
	}

	// Operatori compound (in-place)
	vec3& operator+=(const vec3& other) {
		x += other.x; y += other.y; z += other.z;
		return *this;
	}

	vec3& operator-=(const vec3& other) {
		x -= other.x; y -= other.y; z -= other.z;
		return *this;
	}

	vec3& operator*=(float scalar) {
		x *= scalar; y *= scalar; z *= scalar;
		return *this;
	}
};


class XY {
public:
	float x;
	float y;
	XY(float a = 0, float b = 0) : x(a), y(b) {}
};


class XYZ {
public:
	float x = 0;
	float y = 0;
	float z = 0;
	XYZ(float a = 0, float b = 0, float c = 0) : x(a), y(b), z(c){}
};


class Normal {
public:
	unsigned int vertex_ID;
	bool shared = false;

	Normal(unsigned int ID, bool SMOOTH) : vertex_ID(ID), shared(SMOOTH) {}
	bool operator==(const Normal& other) const {return vertex_ID == other.vertex_ID && shared == other.shared;}
};


/*class Quaternion {
public:		float x;	float y;	float z;	float w; };


class EulerRotation{
public:		float x;	float y;	float z; };


class matrix4x4 {
public:		float row1[4];		float row2[4];		float row3[4];		float row4[4]; };*/


class TextureHeader {
public:
	unsigned int Number;								// Numero della texture
    int DXT;											// 0 = ARGB, 1 = DXT1, 3 = DXT3, 5 = DXT5
    int ColourBumpShadow;								// 1 = shadow map, 2 = colour map, 4 = bump map, 5 = fur
};


class RoomInfo {
public:
	unsigned int RoomHash;
	float tX;
	float tY;
	float tZ;
};





class Material {
public:
	string name;										// Nome del materiale
	MaterialType Type = MaterialType::LAMBERT;			// Tipologia di shader
	string color = "";									// Texture diffuse
	string shadow = "";									// Texture shadow map
	string transparency = "";							// Texture trasparenza
	string bump = "";									// Texture bump map
};









///////////// CLASSI BUONE
class Texture {
private:
	class uvChooser {
	public:
		unsigned int UVset;						// 1, 2, 3, 4... (l'UVset 0 non va inserito, non è necessario l'uvChooser). MA Exporter al momento supporta solo UVset 0 e 1
		string mesh_name;
	};

public:
	string name;								// Nome dell'oggetto texture (ad esempio "PRAGUE3_ZONE2_TEXTURE5")
	string filename;							// Nome e percorso del file della texture (ad esempio "D:\AoD\C++\PARIS2_1_Z00_34.dds")
	vector <uvChooser> UV_mesh_list;			// Aggiungere solo le mesh con UVset diverso da 0
	float Exposure = 0;
	bool AlphaIsLuminance = false;
	
	int UVChannel = 1;	// 1 o 2. DA RIMUOVERE!!!!!!
};


class Locator {
public:
	string name;						// Nome dell'oggetto locator (ad esempio "PRAGUE3_ROOM_5_NODE_2")
	string parent;						// Nome del gruppo/oggetto da cui dipende
	string FBX_parent = "0";			// hashID del gruppo/oggetto da cui dipende
	string layer;						// Nome layer di appartenenza, se vuoto non appartiene ad alcun layer (solo file Maya ASCII)
	bool translate_flag = false;
	bool rotate_flag = false;
	bool scale_flag = false;
	float tX = 0;						// Traslazione X
	float tY = 0;						// Traslazione Y
	float tZ = 0;						// Traslazione Z
	float rX = 0;						// Rotazione X
	float rY = 0;						// Rotazione Y
	float rZ = 0;						// Rotazione Z
	float sX = 1;						// Scalatura X
	float sY = 1;						// Scalatura Y
	float sZ = 1;						// Scalatura Z
};


class Light {
public:
	string name;						// Nome della luce (ad esempio "PRAGUE3_ROOM_5_LIGHT_2")
	string parent;						// Nome del gruppo/oggetto da cui dipende
	string FBX_parent = "0";			// hashID del gruppo/oggetto da cui dipende
	string layer;						// Nome layer di appartenenza, se vuoto non appartiene ad alcun layer (solo file Maya ASCII)
	string type = "Point";				// Tipo di luce (Point/Ambient/Spot)
	bool translate_flag = false;
	bool rotate_flag = false;
	bool scale_flag = false;
	float tX = 0;						// Traslazione X
	float tY = 0;						// Traslazione Y
	float tZ = 0;						// Traslazione Z
	float rX = 0;						// Rotazione X
	float rY = 0;						// Rotazione Y
	float rZ = 0;						// Rotazione Z
	float sX = 1;						// Scalatura X
	float sY = 1;						// Scalatura Y
	float sZ = 1;						// Scalatura Z
	float Intensity = 100;				// Intensità luce
	float R = 1;						// Intensità colore rosso (0-1)
	float G = 1;						// Intensità colore verde (0-1)
	float B = 1;						// Intensità colore blu (0-1)
	float Attenuation_Near_Start = -1;	// Di regola è sempre 0 in AoD
	float Attenuation_Near_End = -1;;	// Uguale ad Attenuation_Far_Start
	float Attenuation_Far_Start = -1;;	// Uguale ad Attenuation_Near_End
	float Attenuation_Far_End = -1;;	// Distanza massima raggiunta dalla sfera di luce
};


class Face {
public:
	unsigned char TrisOrQuads = 3;		// Di default è impostato su "Tris"
	unsigned int v1;
	unsigned int v2;
	unsigned int v3;
	unsigned int v4;
	string material;
};

class AOD_Vertex {
public:
	float X = 0;
	float Y = 0;
	float Z = 0;
	unsigned int v_index;
	float U1 = 0;
	float V1 = 0;
	float U2 = 0;
	float V2 = 0;
	float Xn = 0;
	float Yn = 0;
	float Zn = 0;
	float Xtg = 0;
	float Ytg = 0;
	float Ztg = 0;
	float Xbn = 0;
	float Ybn = 0;
	float Zbn = 0;
	float R = 1.0f;
	float G = 1.0f;
	float B = 1.0f;
	float A = 1.0f;
};


class AOD_ZoneMesh {
public:
	string name;					// Nome della mesh di origine del file MA
	string room;					// Nome della stanza di appartenenza (solo per ZONE_Rooms)
	string object;					// Nome dell'oggetto di appartenenza (solo per ZONE_Objects)
	vector <AOD_Vertex> Vertices;
	vector <Face> Faces;
	vector <unsigned int> Triangle_strip;
	int Material;
};


class AOD_CollisionTriangle {
public:
	string name;					// Nome della mesh di provenienza del triangolo
	XYZ p1;
	XYZ p2;
	XYZ p3;
	XYZ normal;
	unsigned int attribute;
	unsigned int set = 0;				// Set di collisioni (campo "padding" delle TLIST): mesh <LIVELLO>_CollisionMap_Set<N>, 0 = sempre attivo
};