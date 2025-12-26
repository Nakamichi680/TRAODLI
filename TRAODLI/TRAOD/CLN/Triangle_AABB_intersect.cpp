#include "stdafx.h"
#include "Classes.h"
#include "MATH/math_Functions.h"


bool overlapOnAxis(vec3 axis, vector <vec3> triVerts, vec3 boxCenter, vec3 boxHalfSize)
{
	// Proietta triangolo
	float triMin = axis.dot(triVerts[0]);
	float triMax = triMin;
	for (unsigned int i = 1; i < 3; i++)
	{
		float proj = axis.dot(triVerts[i]);
		triMin = min(triMin, proj);
		triMax = max(triMax, proj);
	}

	// Proietta AABB
	float boxCenterProj = axis.dot(boxCenter);
	float r = abs(axis.x * boxHalfSize.x) + abs(axis.y * boxHalfSize.y) + abs(axis.z * boxHalfSize.z);
	float boxMin = boxCenterProj - r;
	float boxMax = boxCenterProj + r;

	return !(triMax < boxMin || triMin > boxMax);
}


bool Triangle_AABB_intersect (vector <vec3> triVerts, vec3 boxMin, vec3 boxMax)
{
	vec3 boxCenter = (boxMin + boxMax) * 0.5f;
	vec3 boxHalfSize = (boxMax - boxMin) * 0.5f;
	vector <vec3> boxAxes = { {1,0,0}, {0,1,0}, {0,0,1} }; // X, Y, Z

	// Edges del triangolo
	vec3 e0 = triVerts[1] - triVerts[0];
	vec3 e1 = triVerts[2] - triVerts[1];
	vec3 e2 = triVerts[0] - triVerts[2];

	// Test normale del triangolo
	vec3 triNormal = VecNormalize(e0.cross(e1));
	if (!overlapOnAxis(triNormal, triVerts, boxCenter, boxHalfSize))
		return false;

	// Test assi del box
	for (unsigned int i = 0; i < 3; i++)
	{
		if (!overlapOnAxis(boxAxes[i], triVerts, boxCenter, boxHalfSize))
			return false;
	}

	// Test 9 assi risultanti dal prodotto vettoriale fra gli assi del triangolo e gli assi del box
	vector <vec3> edges = { e0, e1, e2 };
	for (unsigned int i = 0; i < 3; i++) {
		for (unsigned int j = 0; j < 3; j++) {
			vec3 axis = edges[i].cross(boxAxes[j]);
			if (axis.x == 0 && axis.y == 0 && axis.z == 0)
				continue;
			axis = VecNormalize(axis);
			if (!overlapOnAxis(axis, triVerts, boxCenter, boxHalfSize))
				return false;
		}
	}

	return true;
}