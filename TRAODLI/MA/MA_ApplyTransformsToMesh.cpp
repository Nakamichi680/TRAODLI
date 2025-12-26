#include "stdafx.h"
#include "MA/MA_Classes.h"
#include "MATH/math_Functions.h"


void MA_ApplyTransformsToMesh (MA_IMPORT &MA, unsigned int m)
{
	// Applicazione traslazioni Points ai vertici della Mesh
	for (unsigned int point = 0; point < MA.Mesh[m].Point.size(); point++)
	{
		if (point < MA.Mesh[m].X.size())
		{
			MA.Mesh[m].X[point] += MA.Mesh[m].Point[point].x;
			MA.Mesh[m].Y[point] += MA.Mesh[m].Point[point].y;
			MA.Mesh[m].Z[point] += MA.Mesh[m].Point[point].z;
		}
	}


	// Applicazioni scalature, rotazioni e traslazioni delle transforms collegate alla mesh
	for (unsigned int t = 0; t < MA.Transform.size(); t++)
	{
		if (MA.Mesh[m].parent == MA.Transform[t].name)
		{
			for (unsigned int v = 0; v < MA.Mesh[m].X.size(); v++)
			{
				// Scalatura
				MA.Mesh[m].X[v] *= MA.Transform[t].sX;
				MA.Mesh[m].Y[v] *= MA.Transform[t].sY;
				MA.Mesh[m].Z[v] *= MA.Transform[t].sZ;

				// Rotazione
				vec3 position(MA.Mesh[m].X[v], MA.Mesh[m].Y[v], MA.Mesh[m].Z[v]);
				position = RotateEulerXYZ(position, MA.Transform[t].rX, MA.Transform[t].rY, MA.Transform[t].rZ);
				MA.Mesh[m].X[v] = position.x;
				MA.Mesh[m].Y[v] = position.y;
				MA.Mesh[m].Z[v] = position.z;

				// Traslazione
				MA.Mesh[m].X[v] += MA.Transform[t].tX;
				MA.Mesh[m].Y[v] += MA.Transform[t].tY;
				MA.Mesh[m].Z[v] += MA.Transform[t].tZ;
			}
			for (unsigned int n = 0; n < MA.Mesh[m].Xn.size(); n++)
			{
				// Rotazione
				vec3 normal(MA.Mesh[m].Xn[n], MA.Mesh[m].Yn[n], MA.Mesh[m].Zn[n]);
				normal = RotateEulerXYZ(normal, MA.Transform[t].rX, MA.Transform[t].rY, MA.Transform[t].rZ);
				MA.Mesh[m].Xn[n] = normal.x;
				MA.Mesh[m].Yn[n] = normal.y;
				MA.Mesh[m].Zn[n] = normal.z;
			}
		}
	}
}