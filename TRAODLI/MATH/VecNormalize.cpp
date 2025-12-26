#include "stdafx.h"
#include "Classes.h"


vec3 VecNormalize (vec3 a)
{
	vec3 out;
	float magnitude = sqrt(a.x * a.x + a.y * a.y + a.z * a.z);
	if (magnitude > 0)
	{
		out.x = a.x / magnitude;
		out.y = a.y / magnitude;
		out.z = a.z / magnitude;
	}
	else
	{
		out.x = 0;
		out.y = 0;
		out.z = 0;
	}
	return out;
}