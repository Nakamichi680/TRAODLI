#include "stdafx.h"
#include "Classes.h"


// Calcola il normal di una faccia usando cross product
XYZ calculateFaceNormal(const XYZ& p1, const XYZ& p2, const XYZ& p3)
{
	XYZ v1(p2.x - p1.x, p2.y - p1.y, p2.z - p1.z);
	XYZ v2(p3.x - p1.x, p3.y - p1.y, p3.z - p1.z);

	XYZ normal(v1.y * v2.z - v1.z * v2.y,
		v1.z * v2.x - v1.x * v2.z,
		v1.x * v2.y - v1.y * v2.x);

	// Normalizza
	float length = sqrt(normal.x * normal.x + normal.y * normal.y + normal.z * normal.z);
	if (length > 0.0001f)
	{
		normal.x /= length;
		normal.y /= length;
		normal.z /= length;
	}

	return normal;
}