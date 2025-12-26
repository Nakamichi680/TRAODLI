#include "stdafx.h"
#include "MATH/math_Functions.h"
#include "MA/MA_Classes.h"


void MA_BuildTangentsBinormals(vector <AOD_Vertex> &Vertices, const vector <Face>& Faces)
{
	// Accumulatori per tangent e binormal
	vector<vec3> tangentSum(Vertices.size(), vec3(0, 0, 0));
	vector<vec3> binormalSum(Vertices.size(), vec3(0, 0, 0));

	for (unsigned int f = 0; f < Faces.size(); f++)
	{
		unsigned int v1(Faces[f].v1), v2(Faces[f].v2), v3(Faces[f].v3);
		XYZ A(Vertices[v1].X, Vertices[v1].Y, Vertices[v1].Z);
		XYZ B(Vertices[v2].X, Vertices[v2].Y, Vertices[v2].Z);
		XYZ C(Vertices[v3].X, Vertices[v3].Y, Vertices[v3].Z);
		XY A_UV(Vertices[v1].U1, Vertices[v1].V1);
		XY B_UV(Vertices[v2].U1, Vertices[v2].V1);
		XY C_UV(Vertices[v3].U1, Vertices[v3].V1);
		vec3 edge1 = TwoPointsToVec3(A, B);
		vec3 edge2 = TwoPointsToVec3(A, C);
		vec2 deltaUV1 = TwoPointsToVec2(A_UV, B_UV);
		vec2 deltaUV2 = TwoPointsToVec2(A_UV, C_UV);
		float det = deltaUV1.x * deltaUV2.y - deltaUV2.x * deltaUV1.y;

		vec3 Tangent, Binormal;

		if (fabs(det) < 1e-6f)  // UV degenerati
		{
			Tangent = VecNormalize(edge1);
			vec3 A_normal(Vertices[v1].Xn, Vertices[v1].Yn, Vertices[v1].Zn);
			Binormal = VecNormalize(CrossProduct(A_normal, Tangent));
		}
		else
		{
			float k = 1.0f / det;
			Tangent = k * (deltaUV2.y * edge1 - deltaUV1.y * edge2);
			Binormal = k * (-deltaUV2.x * edge1 + deltaUV1.x * edge2);
			Tangent = VecNormalize(Tangent);
			Binormal = VecNormalize(Binormal);
		}

		// Accumula per i 3 vertici
		tangentSum[v1] = tangentSum[v1] + Tangent;
		tangentSum[v2] = tangentSum[v2] + Tangent;
		tangentSum[v3] = tangentSum[v3] + Tangent;
		binormalSum[v1] = binormalSum[v1] + Binormal;
		binormalSum[v2] = binormalSum[v2] + Binormal;
		binormalSum[v3] = binormalSum[v3] + Binormal;
	}

	// Normalizza e assegna i risultati finali
	for (unsigned int i = 0; i < Vertices.size(); i++)
	{
		vec3 T = VecNormalize(tangentSum[i]);
		vec3 B = VecNormalize(binormalSum[i]);
		Vertices[i].Xtg = T.x;
		Vertices[i].Ytg = T.y;
		Vertices[i].Ztg = T.z;
		Vertices[i].Xbn = B.x;
		Vertices[i].Ybn = B.y;
		Vertices[i].Zbn = B.z;
	}
}