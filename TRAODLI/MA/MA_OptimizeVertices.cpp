#include "stdafx.h"
#include "MATH/math_Functions.h"
#include "MA/MA_Classes.h"


void MA_OptimizeVertices (vector <AOD_Vertex> &Vertices, vector <Face> &Faces)
{
	// STEP 1: rimuovere i triangoli degenerati
	for (unsigned int f = 0; f < Faces.size(); f++)
	{
		unsigned int v1_index(Faces[f].v1), v2_index(Faces[f].v2), v3_index(Faces[f].v3);
		vec3 v1(Vertices[v1_index].X, Vertices[v1_index].Y, Vertices[v1_index].Z);
		vec3 v2(Vertices[v2_index].X, Vertices[v2_index].Y, Vertices[v2_index].Z);
		vec3 v3(Vertices[v3_index].X, Vertices[v3_index].Y, Vertices[v3_index].Z);
		if (v1 == v2 || v1 == v3 || v2 == v3)
		{
			Faces.erase(Faces.begin() + f);		// Cancella la faccia degenerata
			Vertices.erase(Vertices.begin() + v1_index, Vertices.begin() + v1_index + 3);		// Cancella i suoi vertici
			
			for (unsigned int ff = f; ff < Faces.size(); ff++)		// Aggiorna gli indici delle facce successive
			{
				Faces[ff].v1 -= 3;
				Faces[ff].v2 -= 3;
				Faces[ff].v3 -= 3;
			}
			f--;			// Torna indietro di una faccia nella ricerca (visto che un elemento è stato eliminato)
		}
	}


	// STEP 2: Controllare i vertici che hanno attributi uguali e unificarli, aggiornando la lista facce
	vector <AOD_Vertex> NewVertices;
	vector <Face> NewFaces = Faces;

	for (unsigned int v = 0; v < Vertices.size(); v++)
	{
		vector <AOD_Vertex>::iterator it = find_if(NewVertices.begin(), NewVertices.end(), [&Vertices, v](const AOD_Vertex& current)
			{return current.v_index == Vertices[v].v_index &&
					current.Xn == Vertices[v].Xn && current.Yn == Vertices[v].Yn && current.Zn == Vertices[v].Zn &&
					current.U1 == Vertices[v].U1 && current.V1 == Vertices[v].V1 && current.U2 == Vertices[v].U2 && current.V2 == Vertices[v].V2 &&
					current.R == Vertices[v].R && current.G == Vertices[v].G && current.B == Vertices[v].B;});
		if (it == NewVertices.end())		// Se il vertice non è stato trovato, viene aggiunto alla lista dei vertici nuovi
		{
			NewVertices.push_back(Vertices[v]);
			for (unsigned int f = 0; f < Faces.size(); f++)			// Aggiornamento indici vertici nei vettori facce
			{
				if (Faces[f].v1 == v)
					NewFaces[f].v1 = NewVertices.size() - 1;
				if (Faces[f].v2 == v)
					NewFaces[f].v2 = NewVertices.size() - 1;
				if (Faces[f].v3 == v)
					NewFaces[f].v3 = NewVertices.size() - 1;
			}
		}
		else								// Se il vertice viene trovato, il suo indice viene inserito nel vettore facce al posto del vecchio
		{
			size_t pos = distance(NewVertices.begin(), it);
			for (unsigned int f = 0; f < Faces.size(); f++)			// Aggiornamento indici vertici nei vettori facce
			{
				if (Faces[f].v1 == v)
					NewFaces[f].v1 = pos;
				if (Faces[f].v2 == v)
					NewFaces[f].v2 = pos;
				if (Faces[f].v3 == v)
					NewFaces[f].v3 = pos;
			}
		}
	}
	Vertices = NewVertices;
	Faces = NewFaces;


	// STEP 3: rimuovere le facce sovrapposte (facce che condividono gli stessi tre vertici)
	for (unsigned int f = 0; f < Faces.size(); f++)
	{
		unsigned int v1_index(Faces[f].v1), v2_index(Faces[f].v2), v3_index(Faces[f].v3);
		for (unsigned int j = f + 1; j < Faces.size(); j++)
			if ((v1_index == Faces[j].v1 && v2_index == Faces[j].v2 && v3_index == Faces[j].v3) ||
				(v1_index == Faces[j].v2 && v2_index == Faces[j].v3 && v3_index == Faces[j].v1) ||
				(v1_index == Faces[j].v3 && v2_index == Faces[j].v1 && v3_index == Faces[j].v2))
			{
				Faces.erase(Faces.begin() + j);		// Cancella la faccia ripetuta
				j--;								// Torna indietro di un elemento che altrimenti verrebbe saltato
			}
	}
}