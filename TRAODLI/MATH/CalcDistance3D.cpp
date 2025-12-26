#include "stdafx.h"
#include "Classes.h"


float CalcDistance3D (XYZ p1, XYZ p2)
{
	return sqrt(pow(p2.x - p1.x, 2) + pow(p2.y - p1.y, 2) + pow(p2.z - p1.z, 2));
}