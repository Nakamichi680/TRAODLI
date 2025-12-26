#include "stdafx.h"
#include "Classes.h"


vec3 TwoPointsToVec3 (XYZ p1, XYZ p2)
{
	vec3 v12;
	v12.x = p2.x - p1.x;
	v12.y = p2.y - p1.y;
	v12.z = p2.z - p1.z;
	return v12;
}