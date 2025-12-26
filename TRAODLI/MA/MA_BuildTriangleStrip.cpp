#include "stdafx.h"
#include "MA/MA_Classes.h"


void MA_BuildTriangleStrip (const vector <Face>& Faces, vector <unsigned int> &Triangle_strip)
{
	udword* tList = new udword[Faces.size() * 3];

	for (unsigned int f = 0; f < Faces.size(); f++)
	{
		tList[f * 3] = Faces[f].v1;
		tList[f * 3 + 1] = Faces[f].v2;
		tList[f * 3 + 2] = Faces[f].v3;
	}

	STRIPERCREATE sc;
	sc.DFaces = tList;
	sc.NbFaces = Faces.size();
	sc.AskForWords = false;
	sc.ConnectAllStrips = true;
	sc.OneSided = true;
	sc.SGIAlgorithm = true;

	Striper Strip;
	Strip.Init(sc);

	STRIPERRESULT sr;
	Strip.Compute(sr);

	udword* Refs = (udword*)sr.StripRuns;
	Triangle_strip.resize(sr.StripLengths[0]);
	for (unsigned int i = 0; i < sr.StripLengths[0]; i++)
	{
		Triangle_strip[i] = *Refs;
		*Refs++;
	}

	// Rimozione sequenze di 4 o 5 indici uguali (possono essere ridotte rispettivamente a 2 e 3 indici uguali). Piccola ma utile ottimizzazione
	if (Triangle_strip.size() > 4)
	{
		for (unsigned int i = 0; i < Triangle_strip.size() - 4; i++)
		{
			unsigned int n1 = Triangle_strip[i];
			unsigned int n2 = Triangle_strip[i + 1];
			unsigned int n3 = Triangle_strip[i + 2];
			unsigned int n4 = Triangle_strip[i + 3];
			unsigned int n5 = Triangle_strip[i + 4];
			if (n1 == n2 && n2 == n3 && n3 == n4 && n4 == n5)
				Triangle_strip.erase(Triangle_strip.begin() + i + 3, Triangle_strip.begin() + i + 5);
		}
		for (unsigned int i = 0; i < Triangle_strip.size() - 3; i++)
		{
			unsigned int n1 = Triangle_strip[i];
			unsigned int n2 = Triangle_strip[i + 1];
			unsigned int n3 = Triangle_strip[i + 2];
			unsigned int n4 = Triangle_strip[i + 3];
			if (n1 == n2 && n2 == n3 && n3 == n4)
				Triangle_strip.erase(Triangle_strip.begin() + i + 2, Triangle_strip.begin() + i + 4);
		}
	}
}