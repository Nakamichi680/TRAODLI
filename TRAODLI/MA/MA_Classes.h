#pragma once
#include "stdafx.h"
#include "Classes.h"


enum class PolyType {TRI, QUAD, UNK};
enum class EdgeType {HARD, SMOOTH};
enum class AttrDataType {Vector, Integer, String, Float, Boolean, Enum};


class CustomAttribute {
public:
	string name;
	AttrDataType type;
	vec3 vvalue;
	int ivalue;
	string svalue;
	float fvalue;
	bool bvalue;
	string evalue;
	vector <string> elist;
};


class ConnectAttr {
public:
	string firstname;
	string firstattribute;
	string secondname;
	string secondattribute;
};


class ShadingEngine {
public:
	string name;
	string surfaceShader;
	string volumeShader;
	string displacementShader;
};


class GroupId {
public:
	string name;
};


class GroupParts {
public:
	string name;
	vector <unsigned int> ComponentList;
};


class Transform {
public:
	string name;					// Nome del gruppo
	string parent;					// Nome del gruppo/oggetto da cui dipende 
	string layer;					// Nome layer di appartenenza, se vuoto non appartiene ad alcun layer (solo file Maya ASCII)
	vector <CustomAttribute> attr;	// Lista di attributi extra
	float tX = 0;					// Traslazione X
	float tY = 0;					// Traslazione Y
	float tZ = 0;					// Traslazione Z
	float rX = 0;					// Rotazione X
	float rY = 0;					// Rotazione Y
	float rZ = 0;					// Rotazione Z
	float sX = 1;					// Scalatura X
	float sY = 1;					// Scalatura Y
	float sZ = 1;					// Scalatura Z
};


class Camera {
public:
	string name;					// Nome della telecamera (ad esempio "IG_9_15")
	string parent;					// Nome del gruppo/oggetto da cui dipende
	string layer;					// Nome layer di appartenenza, se vuoto non appartiene ad alcun layer (solo file Maya ASCII)
	float tX = 0;					// Traslazione X
	float tY = 0;					// Traslazione Y
	float tZ = 0;					// Traslazione Z
	float rX = 0;					// Rotazione X
	float rY = 0;					// Rotazione Y
	float rZ = 0;					// Rotazione Z
	float sX = 1;					// Scalatura X
	float sY = 1;					// Scalatura Y
	float sZ = 1;					// Scalatura Z
	float hfa = 1.417f;				// Horizontal Film Aperture
	float vfa = 0.945f;				// Vertical Film Aperture
	float fl = 35;					// Focal Lenght
	float coi = 45.453f;			// Center Of Interest
};


class MA_Face {
public:
	PolyType Type = PolyType::UNK;
	bool uv_set0_flag = false;
	bool uv_set1_flag = false;
	bool vcolors_flag = false;
	int e1;
	int e2;
	int e3;
	int e4;
	int vc1;
	int vc2;
	int vc3;
	int vc4;
	int uv01;
	int uv02;
	int uv03;
	int uv04;
	int uv11;
	int uv12;
	int uv13;
	int uv14;
};


class MA_Edge {
public:
	EdgeType Type;
	int v1;
	int v2;
};


class Mesh {
public:
	string name;								// Nome del modello geometrico
	string parent;								// Nome del gruppo/oggetto da cui dipende
	string layer;								// Nome layer di appartenenza, se vuoto non appartiene ad alcun layer (solo file Maya ASCII)
	vector <string> material_name;				// Nome del materiale associato alla mesh. Solo un membro per mesh unimateriali
	vector <vector <unsigned int>> groupParts;	// Lista di facce suddivise per materiale (solo per mesh multimateriali)
	vector <float> X, Y, Z;
	vector <float> U1, V1;
	vector <float> U2, V2;
    vector <float> Xn, Yn, Zn;
    vector <float> R, G, B, A;
	vector <MA_Edge> Edge;
	vector <MA_Face> Face;
	vector <XYZ> Point;
};


enum class LayerDisplayType {
	Normal,			// L'oggetto è renderizzato e può essere selezionato
	Reference,		// L'oggetto è renderizzato e non può essere selezionato
	Template		// L'oggetto è in wireframe e non può essere selezionato
};


class Layer {
public:
	string name;											// Nome del layer
	unsigned int Label_ARGB = 0xFFFFFFFF;					// Colore etichetta (la trasparenza viene ignorata)
	bool Visible = true;									// Controlla la visibilità del layer
	LayerDisplayType Type = LayerDisplayType::Normal;		// Controlla se la selezione del layer è bloccata						
};


class NurbsSurface {
public:
	string name;					// Nome del nurbs
	string parent;					// Nome del gruppo/oggetto da cui dipende
	string layer;					// Nome layer di appartenenza, se vuoto non appartiene ad alcun layer (solo file Maya ASCII)
	string Type;					// Tipologia di nurbs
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
	unsigned int Sections = 8;			// Numero di settori (linee divisorie verticali)
	unsigned int Spans = 6;				// Numero di spans (linee divisorie orizzontali)
	float Radius = 1;					// Raggio della sfera
};


class MA_KeyTimeValue {
public:
	vector <unsigned int> Time;
	vector <float> Value;
};


class MA_animCurve {
public:
	string name;
	string parent;
	unsigned int nFrames;
	bool translateX_flag = false;
	bool translateY_flag = false;
	bool translateZ_flag = false;
	bool rotateX_flag = false;
	bool rotateY_flag = false;
	bool rotateZ_flag = false;
	bool scaleX_flag = false;
	bool scaleY_flag = false;
	bool scaleZ_flag = false;
	bool focalLength_flag = false;
	bool centerOfInterest_flag = false;
	MA_KeyTimeValue tX;
	MA_KeyTimeValue tY;
	MA_KeyTimeValue tZ;
	MA_KeyTimeValue rX;
	MA_KeyTimeValue rY;
	MA_KeyTimeValue rZ;
	MA_KeyTimeValue sX;
	MA_KeyTimeValue sY;
	MA_KeyTimeValue sZ;
	MA_KeyTimeValue fl;
	MA_KeyTimeValue coi;
};


class MA_IMPORT {
public:
	char UpAxis = 'z';
	//vector <Texture> Texture;
	//vector <Material> Material;
	vector <Layer> Layer;
	vector <Transform> Transform;
	vector <Mesh> Mesh;
	vector <GroupId> GroupId;
	vector <GroupParts> GroupParts;
	vector <ShadingEngine> ShadingEngine;
	//vector <Light> Light;
	vector <Camera> Camera;
	vector <ConnectAttr> ConnectAttr;
	//vector <Locator> Locator;
	vector <NurbsSurface> NurbsSurface;
	vector < vector <MA_animCurve> > Animation;

	//stringstream MA_Header;
	//stringstream MA_Nodes;
	//stringstream MA_Select;
	//stringstream MA_Connections;
	//stringstream MA_Relationships;
};