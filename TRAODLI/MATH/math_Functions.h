#pragma once
#include "Classes.h"

vec3 CrossProduct (vec3 a, vec3 b);
vec3 VecNormalize (vec3 a);
float DotProduct (vec3 a, vec3 b);
vec2 TwoPointsToVec2 (XY p1, XY p2);
vec3 TwoPointsToVec3 (XYZ p1, XYZ p2);
float GetAngleBetweenTwoVec3 (vec3 a, vec3 b);
float RadToDeg (float rad);
float DegToRad (float deg);
float CalcDistance3D (XYZ p1, XYZ p2);
vec3 RotateEulerXYZ(vec3 v, float degX, float degY, float degZ);
XYZ calculateFaceNormal(const XYZ& p1, const XYZ& p2, const XYZ& p3);


// Restituisce gli angoli euleriani partendo da una matrice
//EulerRotation mathMatrixToEuler (matrix4x4 matrix);

// Applica le trasformazioni di scalatura e traslazione
//matrix4x4 mathMulMatrices (matrix4x4 a, matrix4x4 b);

// Moltiplica due quaternioni
//Quaternion mathMulQuaternions (Quaternion a, Quaternion b);

// Normalizza il quaternione
//void mathQuatNormalise (Quaternion *quat);

// Converte il quaternione in matrice
//matrix4x4 mathQuatToMatrix (Quaternion quat);