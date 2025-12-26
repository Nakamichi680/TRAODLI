#include "stdafx.h"
#include "Classes.h"
#include "MATH/math_Functions.h"


vec3 RotateEulerXYZ(vec3 v, float degX, float degY, float degZ)
{
	// Converti in radianti
	float rx = DegToRad(degX);
	float ry = DegToRad(degY);
	float rz = DegToRad(degZ);

	// Rotazione attorno a X
	float cx = cos(rx), sx = sin(rx);
	vec3 vx = {
		v.x,
		v.y * cx - v.z * sx,
		v.y * sx + v.z * cx
	};

	// Rotazione attorno a Y
	float cy = cos(ry), sy = sin(ry);
	vec3 vy = {
		vx.x * cy + vx.z * sy,
		vx.y,
		-vx.x * sy + vx.z * cy
	};

	// Rotazione attorno a Z
	float cz = cos(rz), sz = sin(rz);
	vec3 vz = {
		vy.x * cz - vy.y * sz,
		vy.x * sz + vy.y * cz,
		vy.z
	};

	return vz;
}