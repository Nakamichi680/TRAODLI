#include "stdafx.h"
#include "Classes.h"


float GetAngleBetweenTwoVec3 (vec3 a, vec3 b)
{
	return (float)acos((a.x * b.x + a.y * b.y + a.z * b.z) / (sqrt(a.x * a.x + a.y * a.y + a.z * a.z) + sqrt(b.x * b.x + b.y * b.y + b.z * b.z)));
}