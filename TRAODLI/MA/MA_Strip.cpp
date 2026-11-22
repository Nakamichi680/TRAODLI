#include "stdafx.h"
#include <set>
#include <array>
#include "MA/MA_Strip.h"


namespace {

typedef array <unsigned int, 3> Tri;


// Strip di un gruppo con lo Striper (un solo strip, tutti collegati); false se lo Striper lo rifiuta
bool Striper1 (const vector <Tri> &faces, vector <unsigned int> &strip)
{
	vector <udword> list;
	for (const Tri &f : faces)
	{
		list.push_back(f[2]);										// Lo strip pari decodifica (s2, s1, s0)
		list.push_back(f[1]);
		list.push_back(f[0]);
	}
	STRIPERCREATE sc;
	sc.DFaces = list.data();
	sc.NbFaces = (udword)faces.size();
	sc.AskForWords = false;
	sc.ConnectAllStrips = true;
	sc.OneSided = true;
	sc.SGIAlgorithm = true;
	Striper striper;
	STRIPERRESULT sr;
	if (!striper.Init(sc) || !striper.Compute(sr) || sr.NbStrips != 1 || !sr.StripLengths || !sr.StripRuns)
		return false;
	const udword *refs = (const udword*)sr.StripRuns;
	strip.assign(refs, refs + sr.StripLengths[0]);
	return true;
}


// Accoda b ad a con triangoli degeneri, b inizia ad una posizione pari
void Join (vector <unsigned int> &a, const vector <unsigned int> &b)
{
	if (b.empty())
		return;
	if (!a.empty())
	{
		a.push_back(a.back());
		a.push_back(b[0]);
		if (a.size() % 2)
			a.push_back(b[0]);
	}
	a.insert(a.end(), b.begin(), b.end());
}


multiset <Tri> Canonical (const vector <Tri> &faces)
{
	multiset <Tri> s;
	for (Tri t : faces)
	{
		rotate(t.begin(), min_element(t.begin(), t.end()), t.end());
		s.insert(t);
	}
	return s;
}


multiset <Tri> Decode (const vector <unsigned int> &s)
{
	vector <Tri> faces;
	for (size_t i = 0; i + 2 < s.size(); i++)
	{
		if (s[i] == s[i + 1] || s[i] == s[i + 2] || s[i + 1] == s[i + 2])
			continue;
		faces.push_back(i % 2 == 0 ? Tri{s[i + 2], s[i + 1], s[i]} : Tri{s[i], s[i + 1], s[i + 2]});
	}
	return Canonical(faces);
}


// Strip di un gruppo: Striper, altrimenti due meta' (fino al triangolo singolo, sempre valido)
vector <unsigned int> StripGroup (const vector <Tri> &faces)
{
	vector <unsigned int> s;
	if (faces.size() == 1)
		return vector <unsigned int> {faces[0][2], faces[0][1], faces[0][0]};
	if (Striper1(faces, s) && Decode(s) == Canonical(faces))
		return s;
	vector <Tri> a(faces.begin(), faces.begin() + faces.size() / 2), b(faces.begin() + faces.size() / 2, faces.end());
	s = StripGroup(a);
	Join(s, StripGroup(b));
	return s;
}

}		// namespace


bool MA_StripTriangles (const vector <unsigned int> &triangles, vector <unsigned int> &strip)
{
	vector <Tri> faces;
	for (size_t f = 0; f + 2 < triangles.size(); f += 3)
		faces.push_back(Tri{triangles[f], triangles[f + 1], triangles[f + 2]});
	strip.clear();
	if (faces.empty())
		return true;
	multiset <Tri> expected = Canonical(faces);
	if (Striper1(faces, strip) && Decode(strip) == expected)
		return true;

	// Gruppi manifold: un triangolo va nel primo gruppo in cui nessun suo lato e' gia' condiviso da 2 triangoli e in cui
	// non c'e' gia' lo stesso triangolo (anche con l'altro orientamento)
	struct Group {
		vector <Tri> faces;
		map <pair <unsigned int, unsigned int>, int> edges;
		set <Tri> sorted;
	};
	vector <Group> groups;
	for (const Tri &f : faces)
	{
		Tri key = f;
		sort(key.begin(), key.end());
		pair <unsigned int, unsigned int> e[3] = {minmax(f[0], f[1]), minmax(f[1], f[2]), minmax(f[2], f[0])};
		size_t g = 0;
		for (; g < groups.size(); g++)
		{
			Group &gr = groups[g];
			if (gr.sorted.count(key))
				continue;
			bool ok = true;
			for (const auto &x : e)
			{
				auto it = gr.edges.find(x);
				if (it != gr.edges.end() && it->second >= 2)
					ok = false;
			}
			if (ok)
				break;
		}
		if (g == groups.size())
			groups.push_back(Group());
		groups[g].faces.push_back(f);
		groups[g].sorted.insert(key);
		for (const auto &x : e)
			groups[g].edges[x]++;
	}
	strip.clear();
	for (const Group &g : groups)
		Join(strip, StripGroup(g.faces));
	return Decode(strip) == expected;
}
