#pragma once
#include "Classes.h"
#include "MA/MA_Classes.h"


bool overlapOnAxis(vec3 axis, vector <vec3> triVerts, vec3 boxCenter, vec3 boxHalfSize);

bool Triangle_AABB_intersect (vector <vec3> triVerts, vec3 boxMin, vec3 boxMax);

bool CLN_MeshToTriangles (const Mesh& mesh, const vector <ShadingEngine> &SEngine, vector <AOD_CollisionTriangle> &TriangleList);

unsigned int CLN_GetAttributeFromMaterial (string attributeName);

bool Export_COLLISIONS (MA_IMPORT &MA, string layername);

bool CLN_Write_Collisions(const vector<AOD_CollisionTriangle>& triangles,
						ostringstream &COLLISIONS_DATA,
						int maxDepth,
						unsigned int maxTrianglesPerNode,
						float minOctantSize);