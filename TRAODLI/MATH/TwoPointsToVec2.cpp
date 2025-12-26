#include "stdafx.h"
#include "Classes.h"


vec2 TwoPointsToVec2 (XY p1, XY p2)
{
	vec2 v12;
	v12.x = p2.x - p1.x;
	v12.y = p2.y - p1.y;
	return v12;
}