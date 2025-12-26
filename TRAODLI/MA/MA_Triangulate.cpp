#include "stdafx.h"
#include "MATH/math_Functions.h"
#include "MA/MA_Classes.h"


void MA_Triangulate (MA_IMPORT &MA)
{
	for (unsigned int m = 0; m < MA.Mesh.size(); m++)
	{
		for (unsigned int f = 0; f < MA.Mesh[m].Face.size(); f++)
		{
			if (MA.Mesh[m].Face[f].Type == PolyType::QUAD)
			{
				int v1, v2, v3, v4;

				// v1
				if (MA.Mesh[m].Face[f].e1 >= 0)
					v1 = MA.Mesh[m].Edge[MA.Mesh[m].Face[f].e1].v1;
				else
					v1 = MA.Mesh[m].Edge[MA.Mesh[m].Face[f].e1 ^ -1].v2;

				// v2
				if (MA.Mesh[m].Face[f].e2 >= 0)
					v2 = MA.Mesh[m].Edge[MA.Mesh[m].Face[f].e2].v1;
				else
					v2 = MA.Mesh[m].Edge[MA.Mesh[m].Face[f].e2 ^ -1].v2;

				// v3
				if (MA.Mesh[m].Face[f].e3 >= 0)
					v3 = MA.Mesh[m].Edge[MA.Mesh[m].Face[f].e3].v1;
				else
					v3 = MA.Mesh[m].Edge[MA.Mesh[m].Face[f].e3 ^ -1].v2;

				// v4
				if (MA.Mesh[m].Face[f].e4 >= 0)
					v4 = MA.Mesh[m].Edge[MA.Mesh[m].Face[f].e4].v1;
				else
					v4 = MA.Mesh[m].Edge[MA.Mesh[m].Face[f].e4 ^ -1].v2;
				XYZ p1(MA.Mesh[m].X[v1], MA.Mesh[m].Y[v1], MA.Mesh[m].Z[v1]);
				XYZ p2(MA.Mesh[m].X[v2], MA.Mesh[m].Y[v2], MA.Mesh[m].Z[v2]);
				XYZ p3(MA.Mesh[m].X[v3], MA.Mesh[m].Y[v3], MA.Mesh[m].Z[v3]);
				XYZ p4(MA.Mesh[m].X[v4], MA.Mesh[m].Y[v4], MA.Mesh[m].Z[v4]);
				float v13_distance = CalcDistance3D(p1, p3);
				float v24_distance = CalcDistance3D(p2, p4);

				if (v13_distance < v24_distance)
				{
					vector <MA_Edge>::iterator it, itr;
					MA_Edge shared_edge, shared_edge_r;
					shared_edge.Type = shared_edge_r.Type = EdgeType::SMOOTH;
					shared_edge.v1 = shared_edge_r.v2 = v1;
					shared_edge.v2 = shared_edge_r.v1 = v3;

					it = find_if(MA.Mesh[m].Edge.begin(), MA.Mesh[m].Edge.end(), [&shared_edge](const MA_Edge& current) {return current.v1 == shared_edge.v1 && current.v2 == shared_edge.v2 && current.Type == shared_edge.Type; });			// Cerca lo spigolo condiviso nel vettore degli spigoli
					itr = find_if(MA.Mesh[m].Edge.begin(), MA.Mesh[m].Edge.end(), [&shared_edge_r](const MA_Edge& current) {return current.v1 == shared_edge_r.v1 && current.v2 == shared_edge_r.v2 && current.Type == shared_edge_r.Type; });	// Cerca lo spigolo condiviso nel vettore degli spigoli

					MA_Face tri1, tri2;
					tri1.Type = tri2.Type = PolyType::TRI;
					tri1.e1 = MA.Mesh[m].Face[f].e4;
					tri2.e1 = MA.Mesh[m].Face[f].e2;
					if (it != MA.Mesh[m].Edge.end())								// Se è stata trovata una corrispondenza nel vettore Edge
					{
						tri1.e2 = distance(MA.Mesh[m].Edge.begin(), it);
						tri2.e2 = distance(MA.Mesh[m].Edge.begin(), it) ^ -1;
					}
					else
						if (itr != MA.Mesh[m].Edge.end())							// Se è stata trovata una corrispondenza inversa nel vettore Edge
						{
							tri1.e2 = distance(MA.Mesh[m].Edge.begin(), itr) ^ -1;
							tri2.e2 = distance(MA.Mesh[m].Edge.begin(), itr);
						}
						else														// Se non è stato trovato nulla nel vettore Edge viene aggiunto il nuovo spigolo
						{
							MA.Mesh[m].Edge.push_back(shared_edge);
							tri1.e2 = MA.Mesh[m].Edge.size() - 1;
							tri2.e2 = (MA.Mesh[m].Edge.size() - 1) ^ -1;
						}
					tri1.e3 = MA.Mesh[m].Face[f].e3;
					tri2.e3 = MA.Mesh[m].Face[f].e1;
					MA.Mesh[m].Face.insert(MA.Mesh[m].Face.begin() + f, tri1);
					MA.Mesh[m].Face.insert(MA.Mesh[m].Face.begin() + f + 1, tri2);
					MA.Mesh[m].Face.erase(MA.Mesh[m].Face.begin() + f + 2);
				}
				else
				{
					vector <MA_Edge>::iterator it, itr;
					MA_Edge shared_edge, shared_edge_r;
					shared_edge.Type = shared_edge_r.Type = EdgeType::SMOOTH;
					shared_edge.v1 = shared_edge_r.v2 = v2;
					shared_edge.v2 = shared_edge_r.v1 = v4;

					it = find_if(MA.Mesh[m].Edge.begin(), MA.Mesh[m].Edge.end(), [&shared_edge](const MA_Edge& current) {return current.v1 == shared_edge.v1 && current.v2 == shared_edge.v2 && current.Type == shared_edge.Type; });			// Cerca lo spigolo condiviso nel vettore degli spigoli
					itr = find_if(MA.Mesh[m].Edge.begin(), MA.Mesh[m].Edge.end(), [&shared_edge_r](const MA_Edge& current) {return current.v1 == shared_edge_r.v1 && current.v2 == shared_edge_r.v2 && current.Type == shared_edge_r.Type; });	// Cerca lo spigolo condiviso nel vettore degli spigoli

					MA_Face tri1, tri2;
					tri1.Type = tri2.Type = PolyType::TRI;
					tri1.e1 = MA.Mesh[m].Face[f].e1;
					tri2.e1 = MA.Mesh[m].Face[f].e3;
					if (it != MA.Mesh[m].Edge.end())								// Se è stata trovata una corrispondenza nel vettore Edge
					{
						tri1.e2 = distance(MA.Mesh[m].Edge.begin(), it);
						tri2.e2 = distance(MA.Mesh[m].Edge.begin(), it) ^ -1;
					}
					else
						if (itr != MA.Mesh[m].Edge.end())							// Se è stata trovata una corrispondenza inversa nel vettore Edge
						{
							tri1.e2 = distance(MA.Mesh[m].Edge.begin(), itr) ^ -1;
							tri2.e2 = distance(MA.Mesh[m].Edge.begin(), itr);
						}
						else														// Se non è stato trovato nulla nel vettore Edge viene aggiunto il nuovo spigolo
						{
							MA.Mesh[m].Edge.push_back(shared_edge);
							tri1.e2 = MA.Mesh[m].Edge.size() - 1;
							tri2.e2 = (MA.Mesh[m].Edge.size() - 1) ^ -1;
						}
					tri1.e3 = MA.Mesh[m].Face[f].e4;
					tri2.e3 = MA.Mesh[m].Face[f].e2;
					MA.Mesh[m].Face.insert(MA.Mesh[m].Face.begin() + f, tri1);
					MA.Mesh[m].Face.insert(MA.Mesh[m].Face.begin() + f + 1, tri2);
					MA.Mesh[m].Face.erase(MA.Mesh[m].Face.begin() + f + 2);
				}
			}
		}
	}
}