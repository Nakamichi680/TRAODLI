#pragma once
#include "Classes.h"
#include "MA/MA_Classes.h"


bool overlapOnAxis(vec3 axis, vector <vec3> triVerts, vec3 boxCenter, vec3 boxHalfSize);

bool Triangle_AABB_intersect (vector <vec3> triVerts, vec3 boxMin, vec3 boxMax);

bool CLN_MeshToTriangles (const Mesh& mesh, const vector <ShadingEngine> &SEngine, vector <AOD_CollisionTriangle> &TriangleList);

unsigned int CLN_GetAttributeFromMaterial (string attributeName);

string CLN_GetAttributeName (unsigned int composition, unsigned int mapping, unsigned int bitattrib);	// Nome dell'attributo come lo scrive TRAODLE (file condiviso)

bool Export_COLLISIONS (MA_IMPORT &MA, string layername);

bool CLN_BuildFromScene (MA_IMPORT &MA, const string &layername, vector <char> &data);	// CLN dalle mesh di un layer (CLN_Write.cpp)

bool CLN_IsDegenerate (const float p1[3], const float p2[3], const float p3[3]);				// Triangolo ad area nulla (non esportato)

bool CLN_Write (const string &filename, vector <char> &data);							// Writer del livello (vedi LEVEL_Functions.h)

bool CLN_Compare (const string &filename, const vector <char> &original, const vector <char> &rebuilt);

bool CLN_Write_Collisions(const vector<AOD_CollisionTriangle>& triangles,
						ostringstream &COLLISIONS_DATA,
						int maxDepth,
						unsigned int maxTrianglesPerNode,
						float minOctantSize);