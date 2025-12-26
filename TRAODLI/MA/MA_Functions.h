#pragma once
#include "MA/MA_Classes.h"

void MA_Parse (string input_filename, MA_IMPORT &MA);

void MA_Parse_Transform (unsigned int *linecount, ifstream &MayaASCII, MA_IMPORT &MA);

void MA_Parse_GroupId (unsigned int *linecount, ifstream &MayaASCII, MA_IMPORT &MA);

void MA_Parse_GroupParts (unsigned int *linecount, ifstream &MayaASCII, MA_IMPORT &MA);

void MA_Parse_ShadingEngine (unsigned int *linecount, ifstream &MayaASCII, MA_IMPORT &MA);

void MA_Parse_Mesh (unsigned int *linecount, ifstream &MayaASCII, MA_IMPORT &MA);

void MA_Parse_Camera (unsigned int *linecount, ifstream &MayaASCII, MA_IMPORT &MA);

void MA_Parse_Layer (unsigned int *linecount, ifstream &MayaASCII, MA_IMPORT &MA);

void MA_Parse_ConnectAttr (unsigned int *linecount, ifstream &MayaASCII, MA_IMPORT &MA);

bool MA_LinkNodes (MA_IMPORT &MA);

void MA_ApplyTransformsToMesh (MA_IMPORT &MA, unsigned int m);

void MA_Triangulate (MA_IMPORT &MA);

vector <AOD_Vertex> MA_ConvertMeshToVertices(const Mesh& mesh);

vector <Face> MA_BuildTrisList (unsigned int nTris);		// Crea l'elenco delle facce

void MA_OptimizeVertices (vector <AOD_Vertex> &Vertices, vector <Face> &Faces);	// Trova vertici uguali e li unisce, aggiorna la lista facce

void MA_BuildTangentsBinormals (vector <AOD_Vertex> &Vertices, const vector <Face>& Faces);			// Crea i tangents ed i binormals

void MA_BuildTriangleStrip (const vector <Face>& Faces, vector <unsigned int> &Triangle_strip);		// Crea il triangle strip

void getFaceVertices (const Mesh& mesh, int faceIdx, int& v1, int& v2, int& v3, int& v4, bool& isQuad);




//void MA_Cleanup_Layers (MA_IMPORT &MA);

/*void MA_IMPORT (string output_filename, MA_IMPORT &MA);

void MA_Write_Header (MA_IMPORT &MA);

void MA_Write_Animation (unsigned int a, MA_IMPORT &MA);

string MA_Write_Animation_Subroutine (MA_KeyTimeValue *Data);

void MA_Write_PointLight (unsigned int l, MA_IMPORT &MA);

void MA_Write_Camera (unsigned int c, MA_IMPORT &MA);

void MA_Write_Locator (unsigned int l, MA_IMPORT &MA);

void MA_Write_DefaultNodes (MA_IMPORT &MA);

void MA_Write_Transform (unsigned int t, MA_IMPORT &MA);

void MA_Write_Mesh (Mesh mesh, MA_IMPORT &MA);

void MA_Write_DisplayLayer (unsigned int l, MA_IMPORT &MA);

void MA_Write_NurbsSurface (unsigned int n, MA_IMPORT &MA);

void MA_Write_Texture (unsigned int t, MA_IMPORT &MA);

void MA_Write_Material (unsigned int m, MA_IMPORT &MA);*/