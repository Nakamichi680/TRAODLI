#include "stdafx.h"
#include <set>
#include <array>
#include <functional>
#include <tuple>
#include "Classes.h"
#include "AOD_HashNames.h"
#include "MA/MA_Scene.h"
#include "MA/MA_Functions.h"
#include "MA/MA_Strip.h"
#include "TEXTURE/TEX_Functions.h"
#include "TRAOD/MAT/MAT_Functions.h"
#include "TRAOD/CHR/CHR_Struct.h"
#include "TRAOD/CHR/CHR_Functions.h"


/*==================================================================================================================
	PERSONAGGI (CHR con Magic 0, formato in CHR_Struct.h) dalla scena Characters\<NOME>.MA di TRAODLE.

	Attributi scritti da TRAODLE (CHR_Read_*.cpp):
		gruppo <NOME>		chrSlots (CHR_HEADER.Unknown1), chrMaterials (7 interi per materiale), chrTextures (DXT,
							ColourBumpShadow, Unknown1, Mips per texture; i dati dai file di Characters\<NOME>_Textures\Originals)
		joint				chrBone (indice), chrBoneFlags (Hierarchy senza i bit 0-1), chrBoneName, chrBoneMatrix (matrice
							locale esatta), chrBoneInvBind (solo se diversa dall'inversa della globale), chrBoneSphere
		oggetti agganciati	chrAttach (indice del nodo), chrAttachSlot (voce CHR_ATTACH_GROUP), chrAttachFlags, chrAttachName,
							chrAttachQuat, rotateOrient (se non identita')
		mesh (un elemento)	chrMesh (0 = MESH1, m + 1 = MESH2 m), chrElement, chrMeshId, chrMeshVertices, chrMaterial,
							chrVertices (indice nel CHR di ogni vertice Maya), MESH2: chrMeshFlags, chrMeshBone, chrMeshAnim
		gruppo <NOME>		chrEmptyMeshes: MESH2 senza triangoli (non esportate come mesh Maya)
		<NOME>_TMT_<TMT>	dati del TMT applicato al volto (TMT_Write.cpp); tmtMesh = MESH2 del volto, scritta come
							liste di triangoli
	Gli attributi esatti (matrici, quaternioni) si usano solo se la scena non e' stata modificata: altrimenti i valori si
	ricavano da Maya (gerarchia dei joints, t/r/s, pivot, skinning, materiali assegnati).
	Vertici (scelta dell'utente): le due posizioni dei vertici MESH1 si ricavano dal punto di Maya in posa di bind
	(identiche nelle due ossa); tangenti e binormali si calcolano dalle UV.
==================================================================================================================*/


namespace {

struct M44 {								// Matrice 4x4 a vettore riga (traslazione nella riga 3)
	double m[16];
	M44 () { for (int i = 0; i < 16; i++) m[i] = (i % 5 == 0) ? 1 : 0; }
};


M44 FromFloats (const float *f)
{
	M44 r;
	for (int i = 0; i < 16; i++)
		r.m[i] = f[i];
	return r;
}


M44 Mul (const M44 &a, const M44 &b)
{
	M44 r;
	for (int i = 0; i < 4; i++)
		for (int j = 0; j < 4; j++)
		{
			double s = 0;
			for (int k = 0; k < 4; k++)
				s += a.m[4 * i + k] * b.m[4 * k + j];
			r.m[4 * i + j] = s;
		}
	return r;
}


M44 Inverse (const M44 &a)					// Gauss-Jordan con pivot parziale
{
	double t[4][8];
	for (int i = 0; i < 4; i++)
		for (int j = 0; j < 8; j++)
			t[i][j] = (j < 4) ? a.m[4 * i + j] : (j - 4 == i ? 1 : 0);
	for (int c = 0; c < 4; c++)
	{
		int p = c;
		for (int r = c + 1; r < 4; r++)
			if (fabs(t[r][c]) > fabs(t[p][c]))
				p = r;
		if (fabs(t[p][c]) < 1e-300)
			return M44();
		for (int j = 0; j < 8; j++)
			swap(t[c][j], t[p][j]);
		double d = t[c][c];
		for (int j = 0; j < 8; j++)
			t[c][j] /= d;
		for (int r = 0; r < 4; r++)
			if (r != c)
			{
				double f = t[r][c];
				for (int j = 0; j < 8; j++)
					t[r][j] -= f * t[c][j];
			}
	}
	M44 r;
	for (int i = 0; i < 4; i++)
		for (int j = 0; j < 4; j++)
			r.m[4 * i + j] = t[i][j + 4];
	return r;
}


M44 Translation (double x, double y, double z)
{
	M44 r;
	r.m[12] = x;	r.m[13] = y;	r.m[14] = z;
	return r;
}


M44 Euler (float x, float y, float z)
{
	float f[16];
	CHR_EulerMatrix(x, y, z, f);
	return FromFloats(f);
}


struct V3 {
	double x = 0, y = 0, z = 0;
	V3 () {}
	V3 (double a, double b, double c) : x(a), y(b), z(c) {}
	V3 operator + (const V3 &o) const { return V3(x + o.x, y + o.y, z + o.z); }
	V3 operator - (const V3 &o) const { return V3(x - o.x, y - o.y, z - o.z); }
	V3 operator * (double k) const { return V3(x * k, y * k, z * k); }
	double Dot (const V3 &o) const { return x * o.x + y * o.y + z * o.z; }
	double Length () const { return sqrt(Dot(*this)); }
	V3 Normalized () const { double l = Length(); return l > 0 ? *this * (1 / l) : *this; }
};


V3 Point (const M44 &m, const V3 &v)
{
	return V3(v.x * m.m[0] + v.y * m.m[4] + v.z * m.m[8] + m.m[12], v.x * m.m[1] + v.y * m.m[5] + v.z * m.m[9] + m.m[13], v.x * m.m[2] + v.y * m.m[6] + v.z * m.m[10] + m.m[14]);
}


V3 Direction (const M44 &m, const V3 &v)
{
	return V3(v.x * m.m[0] + v.y * m.m[4] + v.z * m.m[8], v.x * m.m[1] + v.y * m.m[5] + v.z * m.m[9], v.x * m.m[2] + v.y * m.m[6] + v.z * m.m[10]);
}


bool Near (const M44 &a, const M44 &b, double tolerance)
{
	for (int i = 0; i < 16; i++)
		if (fabs(a.m[i] - b.m[i]) > tolerance * max(1.0, fabs(b.m[i])))
			return false;
	return true;
}


int16_t Int16 (double v)
{
	double r = floor(v + 0.5);
	return (int16_t)max(-32768.0, min(32767.0, r));
}


int8_t Int8 (double v)
{
	double r = floor(v * 127 + 0.5);
	return (int8_t)max(-127.0, min(127.0, r));
}


template <class T> void Append (vector <char> &data, const T &value)
{
	data.insert(data.end(), reinterpret_cast<const char*>(&value), reinterpret_cast<const char*>(&value) + sizeof(T));
}


void Align (vector <char> &data, size_t alignment)
{
	data.resize((data.size() + alignment - 1) / alignment * alignment, 0);
}


vector <int> Ints (const MA_NODE &n, const string &a)		// Interi di un attributo stringa (esatti anche oltre 2^24)
{
	vector <int> values;
	auto it = n.attr.find(a);
	if (it == n.attr.end())
		return values;
	for (const string &v : it->second)
	{
		stringstream ss(v);
		string w;
		while (ss >> w)
			values.push_back((int)(uint32_t)strtoll(w.c_str(), nullptr, 10));
	}
	return values;
}


string NodeOf (const string &plug)
{
	return plug.substr(0, plug.find('.'));
}


// Vertice di una mesh del CHR in costruzione (coordinate del mondo per la MESH1, della bone o del nodo per la MESH2)
struct Vertex {
	bool set = false;
	V3 pos, normal, tangent, binormal;
	double u = 0, v = 0;
	vector <pair <int, double>> weights;		// (bone, peso)
	int b1 = 0, b2 = 0;							// MESH1: bones (b1 < b2, oppure b1 = b2 se una sola) e peso di b1
	double w1 = 1;
};


struct Element {
	int index = 0;
	int material = 0;							// Indice nella lista dei materiali scritta (BuildMaterials)
	string material_node;						// Materiale di Maya assegnato
	vector <unsigned int> faces;				// Triangoli (indici nel CHR) nell'orientamento di Maya
};


struct ChrMesh {
	uint32_t id = 0;
	unsigned int nVertices = 0;
	uint32_t flags = 1;
	int bone = -1;
	int anim = -1;
	bool local = false;							// Vertici gia' nello spazio del nodo agganciato (nessuno skinning)
	bool list = false;							// Elementi come liste di triangoli (volti con TMT, come gli originali)
	vector <Vertex> vertices;
	vector <Element> elements;
	map <string, vector <int>> maya_index;		// Transform Maya di ogni elemento -> indice nel CHR di ogni suo vertice
};


/*------------------------------------------------------------------------------------------------------------------
Legge una mesh Maya (shape intermedia "Orig" se c'e': geometria in posa di bind) e la aggiunge alla mesh del CHR.
------------------------------------------------------------------------------------------------------------------*/
bool ReadMayaMesh (const MA_SCENE &scene, const MA_NODE &transform, const map <string, int> &bone_of_joint, ChrMesh &mesh, const string &chrname)
{
	const MA_NODE *orig = nullptr, *out = nullptr;
	for (const MA_NODE *c : scene.Children(transform.name))
		if (c->type == "mesh")
		{
			if (c->Str("io") == "yes")
				orig = c;
			else
				out = c;
		}
	const MA_NODE *shape = orig ? orig : out;
	if (!shape || !out)
	{
		msg(msg::TGT::FILE_CONS, msg::TYP::WARN) << transform.name << ": mesh shape not found.";
		return false;
	}
	vector <float> vt = shape->Array("vt"), ed = shape->Array("ed"), uv = shape->Array("uvst[0].uvsp"), nr = shape->Array("n");
	vector <string> fc = shape->Tokens("fc");
	unsigned int nV = vt.size() / 3;

	// Facce (polyFaces: lati con segno -> vertici) con UV e normali per vertice di faccia
	vector <unsigned int> faces;
	map <unsigned int, int> uv_of_vertex;
	vector <V3> normal_sum(nV);
	unsigned int face_vertex = 0;
	bool normals = nr.size() >= 3;
	for (size_t i = 0; i < fc.size();)
	{
		if (fc[i] == "f" && i + 1 < fc.size())
		{
			int n = atoi(fc[i + 1].c_str());
			vector <unsigned int> poly;
			for (int k = 0; k < n && i + 2 + k < fc.size(); k++)
			{
				int e = atoi(fc[i + 2 + k].c_str());
				unsigned int edge = e >= 0 ? e : -e - 1;
				if (3 * edge + 1 >= ed.size())
					return false;
				poly.push_back((unsigned int)(e >= 0 ? ed[3 * edge] : ed[3 * edge + 1]));
			}
			i += 2 + n;
			vector <int> uvs;
			while (i < fc.size() && fc[i] != "f")
			{
				if (fc[i] == "mu" && i + 2 < fc.size())
				{
					int m = atoi(fc[i + 2].c_str());
					if (atoi(fc[i + 1].c_str()) == 0)
						for (int k = 0; k < m && i + 3 + k < fc.size(); k++)
							uvs.push_back(atoi(fc[i + 3 + k].c_str()));
					i += 3 + m;
				}
				else
					i++;
			}
			for (size_t k = 0; k < poly.size(); k++)
			{
				if (k < uvs.size() && !uv_of_vertex.count(poly[k]))
					uv_of_vertex[poly[k]] = uvs[k];
				if (normals && 3 * face_vertex + 2 < nr.size() && poly[k] < nV && fabs(nr[3 * face_vertex]) < 1e10f)
					normal_sum[poly[k]] = normal_sum[poly[k]] + V3(nr[3 * face_vertex], nr[3 * face_vertex + 1], nr[3 * face_vertex + 2]);
				face_vertex++;
			}
			for (size_t k = 1; k + 1 < poly.size(); k++)		// Poligoni triangolati a ventaglio
			{
				faces.push_back(poly[0]);
				faces.push_back(poly[k]);
				faces.push_back(poly[k + 1]);
			}
		}
		else
			i++;
	}
	for (unsigned int f = 0; f + 2 < faces.size(); f += 3)			// Normali mancanti: dalle facce
	{
		if (faces[f] >= nV || faces[f + 1] >= nV || faces[f + 2] >= nV)
			return false;
		V3 p[3];
		for (int k = 0; k < 3; k++)
			p[k] = V3(vt[3 * faces[f + k]], vt[3 * faces[f + k] + 1], vt[3 * faces[f + k] + 2]);
		V3 a = p[1] - p[0], b = p[2] - p[0];
		V3 n(a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x);
		for (int k = 0; k < 3; k++)
			if (normal_sum[faces[f + k]].Length() == 0 || !normals)
				normal_sum[faces[f + k]] = normal_sum[faces[f + k]] + n;
	}

	// Skinning: skinCluster collegato alla shape di output, influenze dalle connessioni <joint>.wm -> .ma[k]
	vector <vector <pair <int, double>>> weights(nV);
	const MA_NODE *skin = nullptr;
	for (const pair <string, string> &c : scene.connections)
		if (c.second == out->name + ".i" || c.second == out->name + ".inMesh")
		{
			const MA_NODE *n = scene.Find(NodeOf(c.first));
			if (n && n->type == "skinCluster")
				skin = n;
		}
	if (skin)
	{
		map <int, int> influence_bone;
		string prefix = skin->name + ".ma[";
		for (const pair <string, string> &c : scene.connections)
			if (c.second.compare(0, prefix.size(), prefix) == 0)
			{
				map <string, int>::const_iterator b = bone_of_joint.find(NodeOf(c.first));
				if (b != bone_of_joint.end())
					influence_bone[atoi(c.second.c_str() + prefix.size())] = b->second;
			}
		for (const pair <const string, vector <string>> &a : skin->attr)
		{
			if (a.first.compare(0, 3, "wl[") != 0)
				continue;
			unsigned int v = strtoul(a.first.c_str() + 3, nullptr, 10);
			size_t w = a.first.find(".w[");
			if (w == string::npos || v >= nV)
				continue;
			const char *range = a.first.c_str() + w + 3;
			char *end;
			int first = strtol(range, &end, 10);
			for (size_t k = 0; k < a.second.size(); k++)
			{
				map <int, int>::iterator b = influence_bone.find(first + (int)k);
				double value = strtod(a.second[k].c_str(), nullptr);
				if (b != influence_bone.end() && value > 0)
					weights[v].push_back(make_pair(b->second, value));
			}
		}
	}

	// Materiale: shadingEngine della shape (intera o per facce, .iog / .iog.og[k]) -> materiale (quelli esportati sono
	// <LIVELLO>_<CHR>_Material_<n>, gli altri sono materiali nuovi); senza shadingEngine quello di chrMaterial.
	// Una mesh deve avere un solo materiale (regola dell'utente, non vale per i CLN): con piu' shadingEngine e' un errore
	Element element;
	element.index = transform.Int("chrElement");
	element.material_node = TRAODLI_IO.level + "_" + chrname + "_Material_" + to_string(transform.Int("chrMaterial"));
	set <string> engines;
	for (const pair <string, string> &c : scene.connections)
		if (NodeOf(c.first) == out->name && c.first.find(".iog") != string::npos && c.second.size() > 4 && c.second.compare(c.second.size() - 4, 4, ".dsm") == 0)
		{
			const MA_NODE *sg = scene.Find(NodeOf(c.second));
			if (sg && sg->type == "shadingEngine")
				engines.insert(sg->name);
		}
	if (engines.size() > 1)
	{
		string list;
		for (const string &e : engines)
			list += (list.empty() ? "" : ", ") + e;
		msg(msg::TGT::FILE_CONS, msg::TYP::ERR) << transform.name << ": " << engines.size() << " materials assigned to one mesh (" << list << "). Each mesh must have a single material: split the mesh in Maya.";
		return false;
	}
	for (const string &sg : engines)
		for (const pair <string, string> &s : scene.connections)
			if (s.second == sg + ".ss")
				element.material_node = NodeOf(s.first);

	// Indici dei vertici nel CHR: chrVertices se la topologia non e' cambiata, altrimenti vertici nuovi in coda
	vector <int> index = Ints(transform, "chrVertices");
	if (index.size() != nV)
	{
		if (!index.empty())
			msg(msg::TGT::FILE_CONS, msg::TYP::WARN) << transform.name << ": vertex count changed in Maya (" << index.size() << " -> " << nV << "). Vertices appended.";
		index.resize(nV);
		unsigned int next = max((unsigned int)mesh.vertices.size(), mesh.nVertices);
		for (unsigned int v = 0; v < nV; v++)
			index[v] = next + v;
	}
	for (unsigned int v = 0; v < nV; v++)
	{
		if (index[v] < 0)
			return false;
		if ((size_t)index[v] >= mesh.vertices.size())
			mesh.vertices.resize(index[v] + 1);
		Vertex &x = mesh.vertices[index[v]];
		if (x.set)
			continue;
		x.set = true;
		x.pos = V3(vt[3 * v], vt[3 * v + 1], vt[3 * v + 2]);
		x.normal = normal_sum[v].Normalized();
		map <unsigned int, int>::iterator t = uv_of_vertex.find(v);
		if (t != uv_of_vertex.end() && 2 * (size_t)t->second + 1 < uv.size())
		{
			x.u = uv[2 * t->second];
			x.v = uv[2 * t->second + 1];
		}
		else if (uv.size() == 2 * (size_t)nV)					// Vertice senza facce: TRAODLE scrive un UV per vertice
		{
			x.u = uv[2 * v];
			x.v = uv[2 * v + 1];
		}
		x.weights = weights[v];
	}
	for (unsigned int f : faces)
		element.faces.push_back(index[f]);
	mesh.elements.push_back(element);
	mesh.maya_index[transform.name] = index;
	return true;
}


/*------------------------------------------------------------------------------------------------------------------
Tangenti e binormali dalle UV (somma sui triangoli, ortogonalizzate rispetto alla normale).
------------------------------------------------------------------------------------------------------------------*/
void BuildTangents (ChrMesh &mesh)
{
	for (const Element &e : mesh.elements)
		for (size_t f = 0; f + 2 < e.faces.size(); f += 3)
		{
			Vertex *v[3] = {&mesh.vertices[e.faces[f]], &mesh.vertices[e.faces[f + 1]], &mesh.vertices[e.faces[f + 2]]};
			V3 e1 = v[1]->pos - v[0]->pos, e2 = v[2]->pos - v[0]->pos;
			double du1 = v[1]->u - v[0]->u, dv1 = v[1]->v - v[0]->v, du2 = v[2]->u - v[0]->u, dv2 = v[2]->v - v[0]->v;
			double r = du1 * dv2 - du2 * dv1;
			if (fabs(r) < 1e-12)
				continue;
			V3 t = (e1 * dv2 - e2 * dv1) * (1 / r), b = (e2 * du1 - e1 * du2) * (1 / r);
			for (int k = 0; k < 3; k++)
			{
				v[k]->tangent = v[k]->tangent + t;
				v[k]->binormal = v[k]->binormal + b;
			}
		}
	for (Vertex &v : mesh.vertices)
	{
		v.tangent = (v.tangent - v.normal * v.normal.Dot(v.tangent)).Normalized();
		v.binormal = (v.binormal - v.normal * v.normal.Dot(v.binormal)).Normalized();
	}
}


/*------------------------------------------------------------------------------------------------------------------
Strip e elementi di una mesh: un triangle strip per elemento (MA_StripTriangles: Striper, con le mesh non manifold
divise in gruppi manifold uniti da triangoli degeneri), offset pari (la parita' decide l'orientamento, vedi
Calculate_Faces di TRAODLE: il triangolo (s0, s1, s2) e' la faccia Maya (s2, s1, s0)). Se lo strip non riproduce le
facce l'elemento diventa una lista di triangoli (draw mode 4). Le mesh dei volti con un
TMT (mesh.list) sono sempre liste, come in tutti i 114 volti originali con il TMT nel livello.
Come negli originali ogni strip comincia con il primo indice ripetuto e finisce con l'ultimo ripetuto (due indici in testa: la
parita' non cambia): il gioco puo' unire in una sola chiamata gli elementi adiacenti con gli stessi stati (nelle zone lo fa:
SYS_DRAW_BATCH::Merge) e senza l'imbottitura il giunto avrebbe triangoli tra vertici lontani. Controllo finale su tutti gli strip di fila.
------------------------------------------------------------------------------------------------------------------*/
static size_t StripTriangles (const uint16_t *s, size_t n)				// Triangoli non degeneri di uno strip
{
	size_t count = 0;
	for (size_t i = 0; i + 2 < n; i++)
		count += s[i] != s[i + 1] && s[i + 1] != s[i + 2] && s[i] != s[i + 2];
	return count;
}


void WriteElements (vector <char> &data, const ChrMesh &mesh)
{
	vector <uint16_t> strip;
	vector <CHR_MESH_ELEMENT> elements;
	size_t element_triangles = 0;
	bool all_strips = true;
	for (const Element &e : mesh.elements)
	{
		vector <unsigned int> tris;
		for (size_t f = 0; f + 2 < e.faces.size(); f += 3)
		{
			unsigned int a = e.faces[f], b = e.faces[f + 1], c = e.faces[f + 2];
			if (a == b || b == c || a == c)
				continue;
			tris.insert(tris.end(), {a, b, c});
		}
		if (tris.empty())
			continue;
		vector <unsigned int> s;
		bool strip_ok = !mesh.list && MA_StripTriangles(tris, s);
		CHR_MESH_ELEMENT el;
		el.Draw_mode = 5;
		if (!strip_ok)
		{
			s.clear();
			for (size_t f = 0; f + 2 < tris.size(); f += 3)			// Lista: (c, b, a) come i triangoli pari dello strip
				s.insert(s.end(), {tris[f + 2], tris[f + 1], tris[f]});
			el.Draw_mode = 4;
		}
		if (el.Draw_mode == 5)
		{
			s.insert(s.begin(), 2, s.front());
			s.push_back(s.back());
			s.push_back(s.back());
			vector <uint16_t> check(s.begin(), s.end());
			element_triangles += StripTriangles(check.data(), check.size());
		}
		else
			all_strips = false;
		if (strip.size() % 2)
			strip.push_back(strip.back());					// Offset pari
		el.Offset = (int16_t)strip.size();
		el.nElement_Indices = (int16_t)s.size();
		el.nElement_Triangles = (int16_t)(el.Draw_mode == 5 ? s.size() - 2 : s.size() / 3);
		el.Material_Ref = (uint16_t)e.material;
		el.Unknown1 = 0xFFFF;
		for (unsigned int i : s)
			strip.push_back((uint16_t)i);
		elements.push_back(el);
	}
	if (all_strips && StripTriangles(strip.data(), strip.size()) != element_triangles)	// Tutti gli strip di fila devono dare i triangoli dei singoli elementi
		msg(msg::TGT::FILE_CONS, msg::TYP::ERR) << "CHR mesh: the elements joined in one strip have " << StripTriangles(strip.data(), strip.size()) << " triangles instead of " << element_triangles << ".";
	Append(data, (uint32_t)strip.size());
	for (uint16_t i : strip)
		Append(data, i);
	Append(data, (uint32_t)elements.size());
	for (const CHR_MESH_ELEMENT &el : elements)
		Append(data, el);
}


/*------------------------------------------------------------------------------------------------------------------
Texture del CHR da Characters\<NOME>_Textures\Originals (MAT_ReadOriginal): DDS o BMP (ARGB, 1 livello nei CHR).
------------------------------------------------------------------------------------------------------------------*/
bool ReadTexture (const string &path_noext, uint32_t format, vector <char> &raw, uint32_t &x, uint32_t &y)
{
	uint32_t f = 0;
	unsigned int mips = 1;											// ARGB dei CHR: sempre 1 livello
	return MAT_ReadOriginal(path_noext, f, mips, raw, x, y) && f == format;
}


bool SamePath (string a, string b)
{
	for (string *s : {&a, &b})
	{
		replace(s->begin(), s->end(), '/', '\\');
		transform(s->begin(), s->end(), s->begin(), ::tolower);
	}
	return a == b;
}


bool FileExists (const string &path)
{
	return GetFileAttributesA(path.c_str()) != INVALID_FILE_ATTRIBUTES;
}


/*------------------------------------------------------------------------------------------------------------------
Texture t dell'originale ancora valida per il file source (il file di un nodo qualsiasi, il nome del nodo non conta):
source e' la TGA della texture t scritta da TRAODLE in Characters\<NOME>_Textures e coincide con l'originale decodificato
(se la TGA non esiste piu' si usa l'originale). In quel caso raw = dati originali.
------------------------------------------------------------------------------------------------------------------*/
bool OriginalTexture (const string &name, unsigned int t, uint32_t format, const string &source, vector <char> &raw, uint32_t &ox, uint32_t &oy)
{
	uint32_t f = 0;
	unsigned int mips = 0;
	string folder = TRAODLI_IO.folder_level + "Characters\\" + name + "_Textures\\";
	return MAT_OriginalTexture(folder, TRAODLI_IO.level + "_" + name + "_" + to_string(t), source, f, mips, raw, ox, oy, 1) && f == format;
}


/*------------------------------------------------------------------------------------------------------------------
Texture t nel formato originale (l.DXT da chrTextures, usata per i materiali speciali che mantengono il formato e i cui
slot non sono rappresentati da una rete di nodi: il file e' la TGA della texture t in Characters\<NOME>_Textures):
 - i dati originali esatti se la texture non e' cambiata (OriginalTexture);
 - altrimenti il file (TGA, PNG, BMP, JPEG, TIFF, DDS di qualunque formato leggibile): un DDS nello stesso
   formato DXT viene usato com'e' (blocchi), le altre immagini vengono compresse (TEX_Encode). Lati non potenze di 2:
   immagine ridimensionata. Mipmap: quelle dell'originale se la dimensione non cambia, altrimenti fino al lato 4.
I dati del gioco hanno le righe in ordine inverso rispetto all'immagine visualizzata (vedi TEX_Functions.h).
------------------------------------------------------------------------------------------------------------------*/
bool BuildTexture (const MA_SCENE &scene, const string &name, unsigned int t, CHR_TEXTURES_LIST &l, vector <char> &raw)
{
	string base = TRAODLI_IO.level + "_" + name + "_" + to_string(t);
	string folder = TRAODLI_IO.folder_level + "Characters\\" + name + "_Textures\\";
	string source = folder + base + ".tga";
	uint32_t ox = 0, oy = 0;
	vector <char> original;
	bool has_original = ReadTexture(folder + "Originals\\" + base, l.DXT, original, ox, oy);
	if (OriginalTexture(name, t, l.DXT, source, raw, ox, oy))
	{
		l.Xsize = ox;
		l.Ysize = oy;
		return true;
	}

	// Texture nuova o modificata
	unsigned int levels = 0, width = 0, height = 0;
	TEX_IMAGE image;
	raw.clear();
	uint32_t fourcc;
	unsigned int dw, dh, dmips;
	vector <char> blocks;
	if (l.DXT != TEX_ARGB && TEX_LoadDDSBlocks(source, fourcc, dw, dh, dmips, blocks) && fourcc == l.DXT && blocks.size() >= TEX_LevelSize(l.DXT, dw, dh) && TEX_IsPowerOfTwo(dw) && TEX_IsPowerOfTwo(dh) && dw >= 4 && dh >= 4)
	{
		width = dw;
		height = dh;
		size_t size = 0;
		for (unsigned int w = dw, h = dh, k = 0; k < dmips && w >= 4 && h >= 4 && size + TEX_LevelSize(l.DXT, w, h) <= blocks.size(); k++, w /= 2, h /= 2)
		{
			size += TEX_LevelSize(l.DXT, w, h);
			levels++;
		}
		blocks.resize(size);
		TEX_FlipDXT(l.DXT, blocks, dw, dh);										// Orientamento del gioco
		raw = blocks;
		TEX_DecodeDXT(l.DXT, reinterpret_cast<const uint8_t*>(&raw[size - TEX_LevelSize(l.DXT, dw >> (levels - 1), dh >> (levels - 1))]), dw >> (levels - 1), dh >> (levels - 1), image);
	}
	else
	{
		string error;
		if (!TEX_Load(source, image, error))
		{
			msg(msg::TGT::FILE_CONS, msg::TYP::ERR) << name << ": texture " << t << " (" << source << "): " << error << ".";
			return false;
		}
		TEX_FlipVertical(image);
		width = image.width;
		height = image.height;
		if (!TEX_IsPowerOfTwo(width) || !TEX_IsPowerOfTwo(height))
		{
			width = max(4u, TEX_NextPowerOfTwo(width));
			height = max(4u, TEX_NextPowerOfTwo(height));
			msg(msg::TGT::FILE_CONS, msg::TYP::WARN) << name << ": " << source << " is " << image.width << "x" << image.height << ", resized to " << width << "x" << height << ".";
			image = TEX_Resize(image, width, height);
		}
	}
	unsigned int wanted = 1;													// Mipmap
	if (has_original && width == ox && height == oy)
		wanted = l.Mips;
	else
		for (unsigned int s = min(width, height); s >= 8; s /= 2)
			wanted++;
	if (levels > wanted)
	{
		size_t size = 0;
		for (unsigned int k = 0; k < wanted; k++)
			size += TEX_LevelSize(l.DXT, max(1u, width >> k), max(1u, height >> k));
		raw.resize(size);
		levels = wanted;
	}
	for (; levels < wanted; levels++)
	{
		if (levels > 0)
			image = TEX_HalfSize(image);
		vector <char> level = TEX_Encode(l.DXT, image);
		raw.insert(raw.end(), level.begin(), level.end());
	}
	l.Xsize = width;
	l.Ysize = height;
	l.Mips = levels;
	msg(msg::TGT::FILE_CONS, msg::TYP::LOG) << name << ": texture " << t << " built from " << source << " (" << width << "x" << height << ", " << levels << " mipmaps).";
	return true;
}



/*------------------------------------------------------------------------------------------------------------------
Lista dei materiali e delle textures del CHR, creata dai materiali di Maya assegnati agli elementi (solo quelli usati):
prima i materiali esportati <LIVELLO>_<NOME>_Material_<n> in ordine di n, poi quelli nuovi; gli indici degli
elementi vengono aggiornati.
Materiali standard (diffuse, bump, light, env, vedi MAT_Functions.h): il tipo viene dalla rete di nodi (MAT_ReadNetwork).
Per un materiale esportato il valore originale (chrMaterials) viene mantenuto quando la rete ha gli stessi slot
(conserva il bit 0x20, la fusione 1 e DoubleSided); la fusione cambia se la trasparenza e' stata aggiunta (3) o tolta.
Materiali speciali (Fur, Glass, Snow, 0x80, 0x90, ...: TRAODLE non ne esporta ancora le reti dei CHR) e shader non
riconosciuti: valori originali e textures originali dei loro slot (BuildTexture).
Textures: quella originale quando lo slot usa un solo file (con il suo alfa) che e' la TGA esportata della texture
originale, non modificata (OriginalTexture: conta il file, non il nome del nodo); altrimenti
un'immagine composta (RGB di un nodo, alfa di un altro: trasparenza della diffuse, maschera env della bump) codificata in
DXT1 / DXT3 / DXT5 secondo l'alfa (MAT_ChooseFormat). Nei CHR DoubleSided non cambia la faccia (sempre doppia): viene
mantenuto, 0 per i materiali nuovi, 1 per la fusione sottrattiva.
------------------------------------------------------------------------------------------------------------------*/
struct ChrTexture {
	CHR_TEXTURES_LIST list;
	vector <char> raw;
};


bool BuildMaterials (const MA_SCENE &scene, const string &name, const MA_NODE &root, vector <Element*> &elements, vector <CHR_MATERIALS_LIST> &materials, vector <ChrTexture> &textures)
{
	vector <int> orig_mat = Ints(root, "chrMaterials"), orig_tex = Ints(root, "chrTextures");
	string prefix = TRAODLI_IO.level + "_" + name;
	string folder = TRAODLI_IO.folder_level + "Characters\\" + name + "_Textures\\";
	auto ExportedFile = [&](size_t t) { return folder + TRAODLI_IO.level + "_" + name + "_" + to_string(t) + ".tga"; };	// TGA della texture t
	auto OriginalIndex = [&](const string &node) -> int		// n di <LIVELLO>_<NOME>_Material_<n> esportato, altrimenti -1
	{
		string p = prefix + "_Material_";
		if (node.compare(0, p.size(), p) != 0 || node.size() == p.size() || node.find_first_not_of("0123456789", p.size()) != string::npos)
			return -1;
		int n = atoi(node.c_str() + p.size());
		return (size_t)n * 7 + 6 < orig_mat.size() ? n : -1;
	};

	// Ordine: materiali esportati per indice, poi i nuovi nell'ordine di uso
	vector <string> order;
	for (Element *e : elements)
		if (find(order.begin(), order.end(), e->material_node) == order.end())
			order.push_back(e->material_node);
	stable_sort(order.begin(), order.end(), [&](const string &a, const string &b)
	{
		int x = OriginalIndex(a), y = OriginalIndex(b);
		if ((x < 0) != (y < 0))
			return x >= 0;
		return x >= 0 && x < y;
	});

	// Textures: richieste uguali -> stessa texture
	struct Request {
		int original = -1;						// Texture esportata: dati originali (OriginalTexture) o, con keep, BuildTexture
		bool keep = false;						// Formato originale (materiali speciali)
		MAT_SOURCE rgb, alpha;
		uint32_t type = 2;						// ColourBumpShadow
		bool operator < (const Request &o) const
		{
			return make_tuple(original, keep, rgb, alpha, type) < make_tuple(o.original, o.keep, o.rgb, o.alpha, o.type);
		}
	};
	map <Request, int> requested;
	bool ok = true;
	auto Texture = [&](Request r) -> int
	{
		const Request key = r;
		map <Request, int>::iterator it = requested.find(key);
		if (it != requested.end())
			return it->second;
		// Un solo nodo file esportato con il suo alfa (o senza alfa), con la TGA esportata non modificata: dati originali;
		// altrimenti (file cambiato, alfa da un altro nodo, ...) l'immagine viene composta e ricompressa
		vector <char> original_raw;
		uint32_t ox = 0, oy = 0;
		if (r.keep && OriginalTexture(name, (unsigned int)r.original, orig_tex[4 * r.original], ExportedFile(r.original), original_raw, ox, oy))
			r.keep = false;											// Materiale speciale con la texture non modificata
		for (size_t t = 0; r.original < 0 && 4 * t + 3 < orig_tex.size(); t++)
			if (!r.rgb.Empty() && (r.alpha.Empty() || (r.alpha.node == r.rgb.node && r.alpha.channel == MAT_CHANNEL::ALPHA)) && (uint32_t)orig_tex[4 * t + 1] == r.type
				&& OriginalTexture(name, (unsigned int)t, orig_tex[4 * t], MAT_FilePath(scene, r.rgb.node, folder), original_raw, ox, oy))
			{
				r.original = (int)t;
				r.rgb = r.alpha = MAT_SOURCE();
			}
		if (r.original >= 0 && requested.count(r))					// Stessa texture originale richiesta in altro modo
			return requested[key] = requested[r];
		ChrTexture tex;
		CHR_TEXTURES_LIST &l = tex.list;
		memset(&l, 0, sizeof(l));
		if (r.original >= 0 && !r.keep)
		{
			l.DXT = orig_tex[4 * r.original];
			l.ColourBumpShadow = orig_tex[4 * r.original + 1];
			l.Unknown1 = orig_tex[4 * r.original + 2];
			l.Mips = orig_tex[4 * r.original + 3];
			l.Xsize = ox;
			l.Ysize = oy;
			tex.raw = original_raw;
		}
		else if (r.original >= 0)
		{
			l.DXT = orig_tex[4 * r.original];
			l.ColourBumpShadow = orig_tex[4 * r.original + 1];
			l.Unknown1 = orig_tex[4 * r.original + 2];
			l.Mips = orig_tex[4 * r.original + 3];
			if (!BuildTexture(scene, name, r.original, l, tex.raw))
				ok = false;
		}
		else
		{
			TEX_IMAGE image;
			string error, reason;
			if (!MAT_ComposeImage(scene, r.rgb, r.alpha, folder, image, error))
			{
				msg(msg::TGT::FILE_CONS, msg::TYP::ERR) << name << ": texture " << error << ".";
				ok = false;
				image.width = image.height = 4;
				image.rgba.assign(64, 255);
			}
			l.DXT = MAT_ChooseFormat(image, !r.alpha.Empty(), &reason);
			l.ColourBumpShadow = r.type;
			l.Unknown1 = 1;
			unsigned int mips = 0, w, h, levels;
			unsigned int pw = max(4u, TEX_IsPowerOfTwo(image.width) ? image.width : TEX_NextPowerOfTwo(image.width));
			unsigned int ph = max(4u, TEX_IsPowerOfTwo(image.height) ? image.height : TEX_NextPowerOfTwo(image.height));
			for (size_t t = 0; 4 * t + 3 < orig_tex.size(); t++)		// Mipmap della texture esportata dello stesso nodo, se ha la stessa dimensione
			{
				uint32_t ox = 0, oy = 0;
				vector <char> original;
				if (MAT_SamePath(MAT_FilePath(scene, r.rgb.node, folder), ExportedFile(t)) && ReadTexture(folder + "Originals\\" + TRAODLI_IO.level + "_" + name + "_" + to_string(t), orig_tex[4 * t], original, ox, oy) && ox == pw && oy == ph)
					mips = orig_tex[4 * t + 3];
			}
			MAT_EncodeTexture(image, l.DXT, mips, tex.raw, w, h, levels);
			l.Xsize = w;
			l.Ysize = h;
			l.Mips = levels;
			const char *format = l.DXT == TEX_DXT1 ? "DXT1" : l.DXT == TEX_DXT3 ? "DXT3" : "DXT5";
			msg(msg::TGT::FILE_CONS, msg::TYP::LOG) << name << ": texture " << textures.size() << " built from " << (r.rgb.Empty() ? string("-") : r.rgb.node)
				<< (r.alpha.Empty() || r.alpha.node == r.rgb.node ? string() : " + alpha of " + r.alpha.node) << ": " << format << " (" << reason << "), " << w << "x" << h << ", " << levels << " mipmaps.";
		}
		l.RAWsize = tex.raw.size();
		textures.push_back(tex);
		requested[key] = requested[r] = (int)textures.size() - 1;
		return (int)textures.size() - 1;
	};

	struct Pending {						// Slot di un materiale in attesa della sua texture
		size_t material;
		int slot;							// 0 diffuse, 1 shadow map, 2 bump/env, 3 fur
		Request request;
	};
	vector <Pending> pending;
	map <string, int> index;
	for (const string &node : order)
	{
		int o = OriginalIndex(node);
		CHR_MATERIALS_LIST l;
		memset(&l, 0, sizeof(l));
		l.Unknown1 = 4;
		l.DiffuseID = l.ShadowMapID = l.BumpSpecID = l.FurID = -1;
		int omode = o >= 0 ? orig_mat[7 * o] : 0, ods = o >= 0 ? orig_mat[7 * o + 1] : 0;
		MAT_NETWORK net = MAT_ReadNetwork(scene, node);
		bool special = o >= 0 && !MAT_IsStandardType(omode & 0xFC);
		if (!scene.Find(node) && o < 0)
			msg(msg::TGT::FILE_CONS, msg::TYP::WARN) << name << ": material " << node << " not found.";
		else if (!net.supported && o < 0)
			msg(msg::TGT::FILE_CONS, msg::TYP::WARN) << name << ": material " << node << " (" << net.type << ") not supported: written without textures.";
		if (special || (o >= 0 && (!net.supported || !scene.Find(node))))	// Valori originali (materiali speciali)
		{
			l.TextureMode = (uint16_t)omode;
			l.DoubleSided = (uint16_t)ods;
			l.Unknown1 = orig_mat[7 * o + 2];
			for (int s = 0; s < 4; s++)
			{
				int t = orig_mat[7 * o + 3 + s];
				if (t >= 0 && (size_t)t * 4 + 3 < orig_tex.size())
				{
					Request r;
					r.original = t;
					r.keep = true;
					r.type = orig_tex[4 * t + 1];
					pending.push_back({materials.size(), s, r});
				}
			}
			if (special)
				msg(msg::TGT::FILE, msg::TYP::LOG) << name << ": special material " << node << " (TextureMode 0x" << hex << omode << dec << ") written as exported.";
		}
		else
		{
			int type = MAT_StandardType(net);
			if (type < 0)
			{
				msg(msg::TGT::FILE_CONS, msg::TYP::WARN) << name << ": material " << node << " has a reflection map without a color map (no such game material). Reflection ignored.";
				net.env = MAT_SOURCE();
				type = MAT_StandardType(net);
			}
			for (const string &i : net.ignored)
				msg(msg::TGT::FILE_CONS, msg::TYP::WARN) << name << ": material " << node << ": connection " << i << " has no equivalent in standard materials. Ignored.";
			if (o >= 0 && ((omode & 0xFC) & ~0x20) == type)
				type = omode & 0xFC;									// Bit 0x20 dell'originale
			int blend = omode & 3, ds = ods;
			bool transparent = false;
			switch (net.blend)
			{
			case MAT_BLEND::ADD:
				blend = 2;
				break;
			case MAT_BLEND::SUBTRACT:
				blend = 0;
				ds = 1;
				break;
			default:
				transparent = !net.opacity.Empty() && !net.diffuse.Empty();
				if (transparent)
					blend = (blend == 1 || blend == 3) ? blend : 3;
				else if (blend == 3 || blend == 2)
					blend = 0;
				if (o >= 0 && (omode & 3) == 0 && ods == 1)				// Era sottrattiva
					ds = 0;
				break;
			}
			l.TextureMode = (uint16_t)(type | blend);
			l.DoubleSided = (uint16_t)ds;
			if (o >= 0)
				l.Unknown1 = orig_mat[7 * o + 2];
			if (!net.diffuse.Empty())
			{
				Request r;
				r.rgb = net.diffuse;
				r.rgb.channel = MAT_CHANNEL::COLOR;
				if (transparent)
					r.alpha = net.opacity;
				else if (blend == 1 || (blend == 2 && o >= 0))				// Alfa dell'originale (fusione 1 / additiva)
					r.alpha = MAT_SOURCE{net.diffuse.node, MAT_CHANNEL::ALPHA};
				r.type = 2;
				pending.push_back({materials.size(), 0, r});
			}
			if (!net.shadow.Empty())
			{
				Request r;
				r.rgb = net.shadow;
				r.rgb.channel = MAT_CHANNEL::COLOR;
				r.type = 1;
				pending.push_back({materials.size(), 1, r});
			}
			if (!net.bump.Empty() || !net.env.Empty())
			{
				Request r;
				r.rgb.node = net.bump.Empty() ? net.env.node : net.bump.node;
				r.rgb.channel = MAT_CHANNEL::COLOR;
				r.alpha = net.env.Empty() ? MAT_SOURCE{net.bump.node, MAT_CHANNEL::ALPHA} : net.env;	// Maschera di riflesso
				r.type = 4;
				pending.push_back({materials.size(), 2, r});
			}
			if (o < 0)
				msg(msg::TGT::FILE_CONS, msg::TYP::LOG) << name << ": new material " << node << ": TextureMode 0x" << hex << l.TextureMode << dec << ".";
			else if (l.TextureMode != omode || l.DoubleSided != ods)
				msg(msg::TGT::FILE_CONS, msg::TYP::LOG) << name << ": material " << node << " changed in Maya: TextureMode 0x" << hex << omode << " -> 0x" << l.TextureMode << dec << ".";
		}
		index[node] = (int)materials.size();
		materials.push_back(l);
	}

	// Una texture per immagine (regola dell'utente, spazio su disco e in memoria): i nodi file che usano lo stesso file
	// sono lo stesso ingresso (il primo incontrato, tutti i nodi sono equivalenti); una richiesta senza alfa usa la
	// versione con alfa della stessa immagine se un altro materiale la richiede (un materiale opaco legge solo il colore:
	// niente copia DXT1 + DXT3 della stessa diffuse)
	map <string, string> by_path;
	auto Path = [&](const string &node)
	{
		string path = MAT_FilePath(scene, node, folder);
		for (char &c : path)
			c = (c == '/') ? '\\' : (char)toupper((unsigned char)c);
		return path;
	};
	for (const Pending &q : pending)
		for (const MAT_SOURCE *s : {&q.request.rgb, &q.request.alpha})
			if (!s->Empty() && !Path(s->node).empty())
				by_path.emplace(Path(s->node), s->node);
	map <pair <MAT_SOURCE, uint32_t>, MAT_SOURCE> with_alpha;
	for (Pending &q : pending)
	{
		for (MAT_SOURCE *s : {&q.request.rgb, &q.request.alpha})
			if (!s->Empty() && by_path.count(Path(s->node)))
				s->node = by_path[Path(s->node)];
		if (!q.request.alpha.Empty() && q.request.original < 0)
			with_alpha.emplace(make_pair(q.request.rgb, q.request.type), q.request.alpha);
	}
	for (Pending &q : pending)
	{
		Request &r = q.request;
		auto a = with_alpha.find(make_pair(r.rgb, r.type));
		if (r.original < 0 && r.alpha.Empty() && a != with_alpha.end())
			r.alpha = a->second;
		int32_t *slot[4] = {&materials[q.material].DiffuseID, &materials[q.material].ShadowMapID, &materials[q.material].BumpSpecID, &materials[q.material].FurID};
		*slot[q.slot] = Texture(r);
	}
	for (Element *e : elements)
		e->material = index[e->material_node];
	if (orig_mat.size() / 7 != materials.size())
		msg(msg::TGT::FILE, msg::TYP::LOG) << name << ": " << materials.size() << " materials used (" << orig_mat.size() / 7 << " exported).";
	return ok;
}

}		// namespace


bool CHR_WriteCharacter (const MA_SCENE &scene, const string &name, vector <char> &data, CHR_FACE *face)
{
	const MA_NODE *root = scene.Find(name);
	if (!root || !root->Has("chrMaterials"))
		return false;

	///////////////////    SCHELETRO: joints in ordine di visita (gerarchia canonica, vedi CHR_Struct.h)
	vector <const MA_NODE*> joints;
	map <string, vector <const MA_NODE*>> children;
	for (const MA_NODE &n : scene.nodes)
		if (n.type == "joint")
			children[n.parent].push_back(&n);
	vector <int> parent;
	function <void (const MA_NODE*, int)> Visit = [&](const MA_NODE *j, int p)
	{
		int b = (int)joints.size();
		joints.push_back(j);
		parent.push_back(p);
		for (const MA_NODE *c : children[j->name])
			Visit(c, b);
	};
	for (const MA_NODE &n : scene.nodes)
		if (n.type == "joint" && (!scene.Find(n.parent) || scene.Find(n.parent)->type != "joint"))
		{
			if (!joints.empty())
				msg(msg::TGT::FILE_CONS, msg::TYP::WARN) << name << ": more than one root joint (" << n.name << ").";
			Visit(&n, joints.empty() ? -1 : 0);
		}
	if (joints.empty() || joints.size() > 255)
	{
		msg(msg::TGT::FILE_CONS, msg::TYP::ERR) << name << ": invalid skeleton (" << joints.size() << " joints).";
		return false;
	}
	unsigned int nBones = joints.size();
	map <string, int> bone_of_joint;
	vector <CHR_BONE> bones(nBones);
	vector <M44> global(nBones);
	vector <string> bone_name(nBones);
	unsigned int changed_matrices = 0;
	for (unsigned int b = 0; b < nBones; b++)
	{
		const MA_NODE &j = *joints[b];
		bone_of_joint[j.name] = b;
		CHR_BONE &bone = bones[b];
		memset(&bone, 0, sizeof(bone));
		uint32_t stack = 0;
		if (b > 0)
		{
			const vector <const MA_NODE*> &siblings = children[joints[parent[b]]->name];
			size_t k = find(siblings.begin(), siblings.end(), &j) - siblings.begin();
			if (k == 0)
				stack = siblings.size() > 1 ? CHR_BONEFLAG_MATRIXPUSH : 0;
			else
				stack = (k + 1 == siblings.size()) ? CHR_BONEFLAG_MATRIXPOP : (CHR_BONEFLAG_MATRIXPUSH | CHR_BONEFLAG_MATRIXPOP);
		}
		bone.Hierarchy = ((uint32_t)j.Int("chrBoneFlags") & ~(uint32_t)CHR_HIER_STACK_MASK) | stack;
		bone_name[b] = j.Str("chrBoneName");
		if (bone_name[b].empty())
			bone_name[b] = j.name.compare(0, name.size() + 1, name + "_") == 0 ? j.name.substr(name.size() + 1) : j.name;
		strncpy(bone.Bone_name, bone_name[b].c_str(), sizeof(bone.Bone_name) - 1);
		bone.Bone_name_hashed = AOD_Hash(bone_name[b], false);

		// Matrice locale da Maya: S * RA * R * JO * T, esatta da chrBoneMatrix se coincide
		float t[3] = {0, 0, 0}, r[3] = {0, 0, 0}, s[3] = {1, 1, 1}, jo[3] = {0, 0, 0}, ra[3] = {0, 0, 0};
		j.Vec3("t", t[0], t[1], t[2]);
		j.Vec3("r", r[0], r[1], r[2]);
		j.Vec3("s", s[0], s[1], s[2]);
		j.Vec3("jo", jo[0], jo[1], jo[2]);
		j.Vec3("ra", ra[0], ra[1], ra[2]);
		M44 S;
		S.m[0] = s[0];	S.m[5] = s[1];	S.m[10] = s[2];
		M44 L = Mul(Mul(Mul(Mul(S, Euler(ra[0], ra[1], ra[2])), Euler(r[0], r[1], r[2])), Euler(jo[0], jo[1], jo[2])), Translation(t[0], t[1], t[2]));
		vector <float> exact = j.Floats("chrBoneMatrix");
		if (exact.size() == 16 && Near(L, FromFloats(exact.data()), 1e-4))
			memcpy(bone.LocalMatrix, exact.data(), sizeof(bone.LocalMatrix));
		else
		{
			if (exact.size() == 16)
				changed_matrices++;
			for (int i = 0; i < 16; i++)
				bone.LocalMatrix[i] = (float)L.m[i] + 0.0f;
		}
		global[b] = (parent[b] < 0) ? FromFloats(bone.LocalMatrix) : Mul(FromFloats(bone.LocalMatrix), global[parent[b]]);
		vector <float> inv = j.Floats("chrBoneInvBind");
		if (inv.size() == 16)
			memcpy(bone.InverseBindMatrix, inv.data(), sizeof(bone.InverseBindMatrix));
		else
		{
			M44 I = Inverse(global[b]);
			for (int i = 0; i < 16; i++)
				bone.InverseBindMatrix[i] = (float)I.m[i] + 0.0f;
		}
		vector <float> sphere = j.Floats("chrBoneSphere");
		if (sphere.size() == 5)
		{
			memcpy(bone.Vector, sphere.data(), sizeof(bone.Vector));
			bone.Unknown3 = sphere[4];
		}
		else
			bone.Vector[3] = 1;
	}
	if (changed_matrices)
		msg(msg::TGT::FILE_CONS, msg::TYP::LOG) << name << ": " << changed_matrices << " joints changed in Maya.";

	///////////////////    OGGETTI AGGANCIATI (gruppi con chrAttach)
	map <int, const MA_NODE*> attach_nodes;
	for (const MA_NODE &n : scene.nodes)
		if (n.type == "transform" && n.Has("chrAttach"))
			attach_nodes[n.Int("chrAttach")] = &n;
	map <string, int> attach_index;
	vector <char> attach;										// Blocco da HeaderSize (offset relativi al file)
	attach.assign(sizeof(CHR_HEADER), 0);
	int slot = -1;
	size_t group_header = 0;
	for (auto &it : attach_nodes)
	{
		const MA_NODE &n = *it.second;
		int index = (int)attach_index.size();
		attach_index[n.name] = index;
		string p = n.parent;										// Bone di aggancio: primo joint antenato
		while (!p.empty() && !bone_of_joint.count(p))
		{
			const MA_NODE *pn = scene.Find(p);
			p = pn ? pn->parent : "";
		}
		if (p.empty())
		{
			msg(msg::TGT::FILE_CONS, msg::TYP::ERR) << name << ": attached object " << n.name << " is not under a joint.";
			return false;
		}
		int s = n.Int("chrAttachSlot", slot < 0 ? 0 : slot);
		if (s != slot)												// Nuovo gruppo: voci vuote fino alla sua
		{
			for (slot++; slot < s; slot++)
				attach.resize(attach.size() + sizeof(CHR_ATTACH_GROUP), 0);
			slot = s;
			group_header = attach.size();
			CHR_ATTACH_GROUP g;
			g.nNodes = 0;
			g.BoneHash = bones[bone_of_joint[p]].Bone_name_hashed;
			Append(attach, g);
		}
		reinterpret_cast<CHR_ATTACH_GROUP*>(&attach[group_header])->nNodes++;
		string node_name = n.Str("chrAttachName", n.name);
		attach.insert(attach.end(), node_name.begin(), node_name.end());
		attach.push_back(0);
		Align(attach, 4);
		Append(attach, AOD_Hash(node_name, false));
		Append(attach, (uint32_t)n.Int("chrAttachFlags"));
		Align(attach, 16);
		CHR_ATTACH_NODE d;
		memset(&d, 0, sizeof(d));
		float r[3] = {0, 0, 0}, ra[3] = {0, 0, 0};
		auto Vec4 = [&](const char *a, float *out, float def) { out[3] = 1; if (!n.Vec3(a, out[0], out[1], out[2])) out[0] = out[1] = out[2] = def; };
		Vec4("rp", d.RotatePivot, 0);
		Vec4("sp", d.ScalePivot, 0);
		Vec4("rpt", d.RotatePivotTranslate, 0);
		Vec4("spt", d.ScalePivotTranslate, 0);
		Vec4("t", d.Translate, 0);
		Vec4("s", d.Scale, 1);
		vector <float> orient = n.Floats("rotateOrient");
		if (orient.size() == 16)
			memcpy(d.RotateOrient, orient.data(), sizeof(d.RotateOrient));
		else
		{
			n.Vec3("ra", ra[0], ra[1], ra[2]);
			CHR_EulerMatrix(ra[0], ra[1], ra[2], d.RotateOrient);
		}
		n.Vec3("r", r[0], r[1], r[2]);
		M44 R = Euler(r[0], r[1], r[2]);
		vector <float> q = n.Floats("chrAttachQuat");
		auto QuatMatrix = [](double x, double y, double z, double w)
		{
			double l = sqrt(x * x + y * y + z * z + w * w);
			if (l > 0) { x /= l; y /= l; z /= l; w /= l; } else w = 1;
			M44 m;
			m.m[0] = 1 - 2 * (y * y + z * z);	m.m[1] = 2 * (x * y + z * w);		m.m[2] = 2 * (x * z - y * w);
			m.m[4] = 2 * (x * y - z * w);		m.m[5] = 1 - 2 * (x * x + z * z);	m.m[6] = 2 * (y * z + x * w);
			m.m[8] = 2 * (x * z + y * w);		m.m[9] = 2 * (y * z - x * w);		m.m[10] = 1 - 2 * (x * x + y * y);
			return m;
		};
		if (q.size() == 4 && Near(QuatMatrix(q[0], q[1], q[2], q[3]), R, 1e-4))
			memcpy(d.Rotate, q.data(), sizeof(d.Rotate));
		else												// Quaternione della matrice di rotazione (convenzione di QuatMatrix)
		{
			const double *m = R.m;
			double w = sqrt(max(0.0, 1 + m[0] + m[5] + m[10])) / 2, x, y, z;
			if (w > 1e-4)
			{
				x = (m[6] - m[9]) / (4 * w);	y = (m[8] - m[2]) / (4 * w);	z = (m[1] - m[4]) / (4 * w);
			}
			else
			{
				x = sqrt(max(0.0, 1 + m[0] - m[5] - m[10])) / 2;
				y = sqrt(max(0.0, 1 - m[0] + m[5] - m[10])) / 2;
				z = sqrt(max(0.0, 1 - m[0] - m[5] + m[10])) / 2;
				if (m[1] + m[4] < 0) y = -y;
				if (m[2] + m[8] < 0) z = -z;
			}
			d.Rotate[0] = (float)x;	d.Rotate[1] = (float)y;	d.Rotate[2] = (float)z;	d.Rotate[3] = (float)w;
		}
		Append(attach, d);
	}
	int slots = root->Int("chrSlots");
	for (slot++; slot < slots; slot++)							// Voci vuote fino a CHR_HEADER.Unknown1
		attach.resize(attach.size() + sizeof(CHR_ATTACH_GROUP), 0);
	Align(attach, 16);

	///////////////////    MESH
	ChrMesh mesh1;
	map <int, ChrMesh> meshes2;
	vector <const MA_NODE*> mesh_nodes;
	for (const MA_NODE &n : scene.nodes)
		if (n.type == "transform" && n.Has("chrMesh"))
			mesh_nodes.push_back(&n);
	stable_sort(mesh_nodes.begin(), mesh_nodes.end(), [](const MA_NODE *a, const MA_NODE *b)
		{ return a->Int("chrMesh") != b->Int("chrMesh") ? a->Int("chrMesh") < b->Int("chrMesh") : a->Int("chrElement") < b->Int("chrElement"); });
	for (const MA_NODE *n : mesh_nodes)
	{
		int m = n->Int("chrMesh");
		ChrMesh &mesh = (m == 0) ? mesh1 : meshes2[m];
		mesh.id = AOD_NodeHash(n->Str("chrMeshId"));
		mesh.nVertices = max(mesh.nVertices, (unsigned int)n->Int("chrMeshVertices"));
		if (m > 0)
		{
			mesh.flags = n->Int("chrMeshFlags", 1);
			mesh.bone = n->Int("chrMeshBone", -1);
			mesh.anim = n->Int("chrMeshAnim", -1);
			map <string, int>::iterator a = attach_index.find(n->parent);
			if (a != attach_index.end())
			{
				mesh.local = true;
				mesh.anim = a->second;
			}
		}
		if (!ReadMayaMesh(scene, *n, bone_of_joint, mesh, name))
		{
			msg(msg::TGT::FILE_CONS, msg::TYP::ERR) << name << ": error reading mesh " << n->name << ".";
			return false;
		}
	}
	set <uint32_t> morph_meshes;							// Volti con un TMT (nodi con tmtMesh, CHR_MorphNode di TRAODLE)
	for (const MA_NODE &n : scene.nodes)
		if (n.Has("tmtMesh"))
			morph_meshes.insert(AOD_NodeHash(n.Str("tmtMesh")));
	for (auto &m : meshes2)
		m.second.list = morph_meshes.count(m.second.id) > 0;
	vector <int> empty = Ints(*root, "chrEmptyMeshes");		// MESH2 senza triangoli: indice, flags, ID, bone, animidx, vertici
	for (size_t e = 0; e + 5 < empty.size(); e += 6)
	{
		ChrMesh &mesh = meshes2[empty[e] + 1];
		mesh.flags = empty[e + 1];
		mesh.id = (uint32_t)empty[e + 2];
		mesh.bone = empty[e + 3];
		mesh.anim = empty[e + 4];
		if (empty[e + 5])
			msg(msg::TGT::FILE_CONS, msg::TYP::WARN) << name << ": rigid mesh " << empty[e] << " has " << empty[e + 5] << " vertices but no triangles. Written without vertices.";
	}
	auto Finish = [&](ChrMesh &mesh)
	{
		if (mesh.vertices.size() < mesh.nVertices)
			mesh.vertices.resize(mesh.nVertices);
		BuildTangents(mesh);
	};
	Finish(mesh1);

	// MESH1: solo i vertici usati dai triangoli, prima quelli di una sola bone (bone crescente, da HIP), poi quelli di due
	// bones (coppia crescente, bone minore come Bone1), come negli originali (regola dell'utente)
	{
		vector <bool> used(mesh1.vertices.size(), false);
		for (const Element &e : mesh1.elements)
			for (unsigned int v : e.faces)
				used[v] = true;
		vector <unsigned int> order;
		for (unsigned int v = 0; v < mesh1.vertices.size(); v++)
		{
			if (!used[v])
				continue;
			Vertex &x = mesh1.vertices[v];
			vector <pair <int, double>> w = x.weights;
			sort(w.begin(), w.end(), [](const pair <int, double> &a, const pair <int, double> &b) { return a.second > b.second; });
			x.b1 = x.b2 = w.empty() ? 0 : w[0].first;
			x.w1 = 1;
			if (w.size() > 1 && w[1].first != w[0].first && w[1].second / (w[0].second + w[1].second) >= 0.5 / 32767)
			{
				double total = w[0].second + w[1].second;
				x.b1 = min(w[0].first, w[1].first);
				x.b2 = max(w[0].first, w[1].first);
				x.w1 = (x.b1 == w[0].first ? w[0].second : w[1].second) / total;
			}
			order.push_back(v);
		}
		stable_sort(order.begin(), order.end(), [&](unsigned int a, unsigned int b)
		{
			const Vertex &x = mesh1.vertices[a], &y = mesh1.vertices[b];
			return make_tuple(x.b1 != x.b2, x.b1, x.b2) < make_tuple(y.b1 != y.b2, y.b1, y.b2);
		});
		vector <unsigned int> remap(mesh1.vertices.size(), 0);
		vector <Vertex> sorted;
		for (unsigned int v : order)
		{
			remap[v] = sorted.size();
			sorted.push_back(mesh1.vertices[v]);
		}
		mesh1.vertices = sorted;
		for (Element &e : mesh1.elements)
			for (unsigned int &v : e.faces)
				v = remap[v];
	}
	for (auto &m : meshes2)
		Finish(m.second);

	// Materiali e textures dai materiali di Maya assegnati (indici degli elementi aggiornati)
	vector <CHR_MATERIALS_LIST> materials;
	vector <ChrTexture> textures;
	if (!face)
	{
		vector <Element*> elements;
		for (Element &e : mesh1.elements)
			elements.push_back(&e);
		for (auto &m : meshes2)
			for (Element &e : m.second.elements)
				elements.push_back(&e);
		if (!BuildMaterials(scene, name, *root, elements, materials, textures))
			return false;
	}

	vector <char> meshdata;
	Append(meshdata, (uint32_t)0);
	Append(meshdata, mesh1.id);
	Append(meshdata, (uint32_t)mesh1.vertices.size());
	vector <M44> inverse(nBones);
	for (unsigned int b = 0; b < nBones; b++)
		inverse[b] = Inverse(global[b]);
	for (const Vertex &v : mesh1.vertices)
	{
		CHR_MESH1_VERTEX o;
		memset(&o, 0, sizeof(o));
		int b1 = v.b1, b2 = v.b2;
		double w1 = v.w1;
		o.Bone1 = (uint8_t)b1;
		o.Bone2 = (uint8_t)b2;
		o.Weight = Int16(w1 * 32767);
		V3 p1 = Point(inverse[b1], v.pos), p2 = Point(inverse[b2], v.pos);
		o.X1 = Int16(p1.x * 16);	o.Y1 = Int16(p1.y * 16);	o.Z1 = Int16(p1.z * 16);
		o.X2 = Int16(p2.x * 16);	o.Y2 = Int16(p2.y * 16);	o.Z2 = Int16(p2.z * 16);
		V3 n1 = Direction(inverse[b1], v.normal).Normalized(), n2 = Direction(inverse[b2], v.normal).Normalized();
		V3 t1 = Direction(inverse[b1], v.tangent).Normalized(), t2 = Direction(inverse[b2], v.tangent).Normalized();
		V3 c1 = Direction(inverse[b1], v.binormal).Normalized(), c2 = Direction(inverse[b2], v.binormal).Normalized();
		o.X1n = Int8(n1.x);	o.Y1n = Int8(n1.y);	o.Z1n = Int8(n1.z);
		o.X2n = Int8(n2.x);	o.Y2n = Int8(n2.y);	o.Z2n = Int8(n2.z);
		o.X1tg = Int8(t1.x);	o.Y1tg = Int8(t1.y);	o.Z1tg = Int8(t1.z);
		o.X1bn = Int8(c1.x);	o.Y1bn = Int8(c1.y);	o.Z1bn = Int8(c1.z);
		o.X2tg = Int8(t2.x);	o.Y2tg = Int8(t2.y);	o.Z2tg = Int8(t2.z);
		o.X2bn = Int8(c2.x);	o.Y2bn = Int8(c2.y);	o.Z2bn = Int8(c2.z);
		o.U = Int16(v.u * 32767);
		o.V = Int16(v.v * 32767);
		Append(meshdata, o);
	}
	WriteElements(meshdata, mesh1);
	Append(meshdata, (uint32_t)meshes2.size());
	bool face_found = false;
	for (auto &it : meshes2)
	{
		ChrMesh &mesh = it.second;
		if (!mesh.local && !mesh.elements.empty())				// Bone: influenza principale dello skinning
		{
			map <int, double> total;
			for (const Vertex &v : mesh.vertices)
				for (const pair <int, double> &w : v.weights)
					total[w.first] += w.second;
			if (!total.empty())
				mesh.bone = max_element(total.begin(), total.end(), [](const pair <const int, double> &a, const pair <const int, double> &b) { return a.second < b.second; })->first;
			if (total.size() > 1)
				msg(msg::TGT::FILE_CONS, msg::TYP::WARN) << name << ": rigid mesh " << it.first - 1 << " is skinned to " << total.size() << " joints. Only " << bone_name[mesh.bone] << " used.";
		}
		if (mesh.bone < 0 || (unsigned int)mesh.bone >= nBones)
		{
			msg(msg::TGT::FILE_CONS, msg::TYP::ERR) << name << ": rigid mesh " << it.first - 1 << " has no bone.";
			return false;
		}
		CHR_MESH2_HEADER h;
		h.Unknown1 = 0;
		h.Unknown2 = mesh.flags;
		h.ID = mesh.id;
		h.Bone_ref = mesh.bone;
		h.Unknown3 = mesh.anim;								// Nodo agganciato (mesh.local) o chrMeshAnim
		h.nVertices = mesh.vertices.size();
		Append(meshdata, h);
		const M44 identity;
		const M44 &inv = mesh.local ? identity : inverse[mesh.bone];
		if (face && mesh.id == face->id && !face_found)			// Volto richiesto dal writer del TMT
		{
			face_found = true;
			for (const Vertex &v : mesh.vertices)
			{
				V3 p = Point(inv, v.pos), n = Direction(inv, v.normal).Normalized();
				face->pos.insert(face->pos.end(), {(float)p.x, (float)p.y, (float)p.z});
				face->normal.insert(face->normal.end(), {(float)n.x, (float)n.y, (float)n.z});
				face->uv.insert(face->uv.end(), {(float)v.u, (float)v.v});
			}
			for (const Element &e : mesh.elements)
				face->faces.insert(face->faces.end(), e.faces.begin(), e.faces.end());
			memcpy(face->world_to_bone, inv.m, sizeof(face->world_to_bone));
			face->index = mesh.maya_index;
		}
		for (const Vertex &v : mesh.vertices)
		{
			CHR_MESH2_VERTEX o;
			V3 p = Point(inv, v.pos), n = Direction(inv, v.normal).Normalized(), t = Direction(inv, v.tangent).Normalized(), c = Direction(inv, v.binormal).Normalized();
			o.X = Int16(p.x * 16);	o.Y = Int16(p.y * 16);	o.Z = Int16(p.z * 16);
			o.Xn = Int8(n.x);	o.Yn = Int8(n.y);	o.Zn = Int8(n.z);
			o.Xtg = Int8(t.x);	o.Ytg = Int8(t.y);	o.Ztg = Int8(t.z);
			o.Xbn = Int8(c.x);	o.Ybn = Int8(c.y);	o.Zbn = Int8(c.z);
			o.U = Int16(v.u * 32767);
			o.V = Int16(v.v * 32767);
			Append(meshdata, o);
		}
		WriteElements(meshdata, mesh);
	}
	if (face)													// Writer del TMT: servono solo le mesh
		return face_found;

	///////////////////    MATERIALI E TEXTURES
	vector <char> texdata;
	Append(texdata, (uint32_t)materials.size());
	for (const CHR_MATERIALS_LIST &l : materials)
		Append(texdata, l);
	Append(texdata, (uint32_t)textures.size());
	for (const ChrTexture &t : textures)
	{
		Append(texdata, t.list);
		texdata.insert(texdata.end(), t.raw.begin(), t.raw.end());
	}

	///////////////////    FILE
	CHR_HEADER header;
	memset(&header, 0, sizeof(header));
	header.HeaderSize = sizeof(CHR_HEADER);
	header.SKELETON_PTR = attach.size();
	header.MESH1_PTR = header.SKELETON_PTR + nBones * sizeof(CHR_BONE);
	header.nBONES = nBones;
	header.Unknown1 = slots;
	header.Unknown2 = 1;
	data = attach;
	for (const CHR_BONE &b : bones)
		Append(data, b);
	Append(data, (uint32_t)meshdata.size());
	data.insert(data.end(), meshdata.begin(), meshdata.end());
	Align(data, 16);
	header.TEXTURE_PTR = data.size();
	data.insert(data.end(), texdata.begin(), texdata.end());
	Align(data, 2048);
	memcpy(data.data(), &header, sizeof(header));
	return true;
}


/*==================================================================================================================
	CONFRONTO DEI PERSONAGGI (equivalenza in gioco)
==================================================================================================================*/
namespace {

struct ChrFile {
	CHR_HEADER header;
	vector <pair <uint32_t, vector <pair <string, vector <float>>>>> groups;	// BoneHash -> nodi (nome + hash/flags + 44 float)
	vector <CHR_BONE> bones;
	vector <M44> global;
	CHR_MESH1_HEADER mesh1;
	vector <CHR_MESH1_VERTEX> v1;
	vector <multiset <array <unsigned int, 4>>> tris;		// Per mesh: (materiale, triangolo orientato)
	vector <CHR_MESH2_HEADER> h2;
	vector <vector <CHR_MESH2_VERTEX>> v2;
	vector <CHR_MATERIALS_LIST> materials;
	vector <CHR_TEXTURES_LIST> textures;
	vector <vector <char>> texraw;
};


bool Parse (const vector <char> &d, ChrFile &f)
{
	size_t o = 0;
	auto Get = [&](void *out, size_t n) { if (o + n > d.size()) throw 0; memcpy(out, &d[o], n); o += n; };
	auto U32 = [&]() { uint32_t v; Get(&v, 4); return v; };
	try
	{
		Get(&f.header, sizeof(f.header));
		o = f.header.HeaderSize;
		while (o + 8 <= f.header.SKELETON_PTR)
		{
			CHR_ATTACH_GROUP g;
			Get(&g, sizeof(g));
			if (g.nNodes == 0)
				continue;
			if (g.nNodes > 100)
				return false;
			f.groups.push_back(make_pair(g.BoneHash, vector <pair <string, vector <float>>>()));
			for (uint32_t n = 0; n < g.nNodes; n++)
			{
				size_t e = o;
				while (e < d.size() && d[e])
					e++;
				string name(&d[o], e - o);
				o = (e + 4) & ~(size_t)3;
				uint32_t hash = U32(), flags = U32();
				o = (o + 15) & ~(size_t)15;
				vector <float> values(44);
				Get(values.data(), 176);
				values.push_back((float)hash);
				values.push_back((float)flags);
				f.groups.back().second.push_back(make_pair(name, values));
			}
		}
		o = f.header.SKELETON_PTR;
		f.bones.resize(f.header.nBONES);
		for (CHR_BONE &b : f.bones)
			Get(&b, sizeof(b));
		vector <int> parent(f.bones.size(), -1), stack;
		f.global.resize(f.bones.size());
		for (unsigned int b = 0; b < f.bones.size(); b++)
		{
			if (b > 0)
			{
				uint32_t op = f.bones[b].Hierarchy & CHR_HIER_STACK_MASK;
				parent[b] = (op < 2) ? b - 1 : (stack.empty() ? 0 : stack.back());
				if (op == 1)
					stack.push_back(b - 1);
				if (op == 2 && !stack.empty())
					stack.pop_back();
			}
			f.global[b] = parent[b] < 0 ? FromFloats(f.bones[b].LocalMatrix) : Mul(FromFloats(f.bones[b].LocalMatrix), f.global[parent[b]]);
		}
		o = f.header.MESH1_PTR + 4;
		auto Elements = [&]()
		{
			uint32_t ni = U32();
			vector <uint16_t> strip(ni);
			if (ni)
				Get(strip.data(), 2 * ni);
			uint32_t ne = U32();
			multiset <array <unsigned int, 4>> t;
			for (uint32_t e = 0; e < ne; e++)
			{
				CHR_MESH_ELEMENT el;
				Get(&el, sizeof(el));
				for (int i = 0; i + 2 < el.nElement_Indices && el.Offset + i + 2 < (int)strip.size(); i += (el.Draw_mode == 4 ? 3 : 1))
				{
					unsigned int a = strip[el.Offset + i], b = strip[el.Offset + i + 1], c = strip[el.Offset + i + 2];
					if (a == b || b == c || a == c)
						continue;
					array <unsigned int, 3> x = {c, b, a};				// Faccia di Calculate_Faces
					if (el.Draw_mode == 5 && (el.Offset + i) % 2)
						x = {a, b, c};
					rotate(x.begin(), min_element(x.begin(), x.end()), x.end());
					t.insert({el.Material_Ref, x[0], x[1], x[2]});
				}
			}
			f.tris.push_back(t);
		};
		Get(&f.mesh1, sizeof(f.mesh1));
		f.v1.resize(f.mesh1.nVertices);
		for (CHR_MESH1_VERTEX &v : f.v1)
			Get(&v, sizeof(v));
		Elements();
		uint32_t n2 = U32();
		for (uint32_t m = 0; m < n2; m++)
		{
			CHR_MESH2_HEADER h;
			Get(&h, sizeof(h));
			f.h2.push_back(h);
			f.v2.push_back(vector <CHR_MESH2_VERTEX>(h.nVertices));
			for (CHR_MESH2_VERTEX &v : f.v2.back())
				Get(&v, sizeof(v));
			Elements();
		}
		o = f.header.TEXTURE_PTR;
		f.materials.resize(U32());
		for (CHR_MATERIALS_LIST &m : f.materials)
			Get(&m, sizeof(m));
		f.textures.resize(U32());
		for (CHR_TEXTURES_LIST &t : f.textures)
		{
			Get(&t, sizeof(t));
			f.texraw.push_back(vector <char>(t.RAWsize));
			Get(f.texraw.back().data(), t.RAWsize);
		}
	}
	catch (int)
	{
		return false;
	}
	return true;
}


V3 Blend (const ChrFile &f, double w, int b1, int b2, const V3 &a, const V3 &b, bool point)
{
	if (point)
		return Point(f.global[b1], a) * w + Point(f.global[b2], b) * (1 - w);
	return (Direction(f.global[b1], a) * w + Direction(f.global[b2], b) * (1 - w)).Normalized();
}

}		// namespace


/*------------------------------------------------------------------------------------------------------------------
Confronto: campi letti dal gioco con tolleranze di quantizzazione. Materiali per contenuto (record e textures degli slot)
attraverso i triangoli che li usano: materiali e textures non usati dell'originale non contano. Vertici MESH1 (riordinati: associati per contenuto, con
verifica dell'ordine per bones) confrontati in posa di bind (posizione
e normale fuse dalle due bones: le due posizioni originali non sono ricostruite, scelta dell'utente), stesse bones e
peso; triangoli come insiemi (materiale + faccia orientata); tangenti e binormali ignorate (ricalcolate dalle UV);
vertici originali senza bone valida (COP_A) e i triangoli che li usano esclusi; mipmap delle textures ARGB ricalcolate.
------------------------------------------------------------------------------------------------------------------*/
bool CHR_CompareCharacter (const string &filename, const vector <char> &original, const vector <char> &rebuilt)
{
	ChrFile a, b;
	if (!Parse(original, a) || !Parse(rebuilt, b))
	{
		msg(msg::TGT::FILE_CONS, msg::TYP::WARN) << filename << ": cannot parse " << (Parse(original, a) ? "rebuilt" : "original") << " file.";
		return false;
	}
	vector <string> errors;
	auto Error = [&](const string &e) { if (errors.size() < 10) errors.push_back(e); else if (errors.size() == 10) errors.push_back("..."); };
	auto Close = [](float x, float y, float tolerance) { return fabs(x - y) <= tolerance * max(1.0f, fabs(y)); };

	// Materiali per contenuto: la lista ricostruita contiene solo i materiali usati, in un altro ordine. Ogni materiale
	// diventa un identificatore comune ai due file (record + textures dei suoi slot: header e dati, delle ARGB solo il
	// primo livello perche' le mipmap sono ricalcolate); nei triangoli l'indice del materiale e' sostituito da questo.
	map <string, unsigned int> signatures;
	auto Signatures = [&](ChrFile &f)
	{
		auto TextureKey = [&](int t) -> string
		{
			if (t < 0 || (size_t)t >= f.textures.size())
				return "-";
			CHR_TEXTURES_LIST x = f.textures[t];
			size_t n = x.RAWsize;
			if (x.DXT == 21 && x.Mips > 1)
				n = (size_t)x.Xsize * x.Ysize * 4;
			x.RAWsize = 0;
			return string(reinterpret_cast<const char*>(&x), sizeof(x)) + string(f.texraw[t].data(), min(n, f.texraw[t].size()));
		};
		vector <unsigned int> id(f.materials.size());
		for (size_t m = 0; m < f.materials.size(); m++)
		{
			const CHR_MATERIALS_LIST &l = f.materials[m];
			string key = to_string(l.TextureMode) + " " + to_string(l.DoubleSided) + " " + to_string(l.Unknown1);
			for (int t : {l.DiffuseID, l.ShadowMapID, l.BumpSpecID, l.FurID})
				key += "|" + TextureKey(t);
			id[m] = signatures.emplace(key, (unsigned int)signatures.size()).first->second;
		}
		for (multiset <array <unsigned int, 4>> &tris : f.tris)
		{
			multiset <array <unsigned int, 4>> mapped;
			for (array <unsigned int, 4> t : tris)
			{
				t[0] = t[0] < id.size() ? id[t[0]] : 0xFFFFFFFF;
				mapped.insert(t);
			}
			tris = mapped;
		}
	};
	Signatures(a);
	Signatures(b);

	if (a.header.nBONES != b.header.nBONES || a.header.Unknown1 != b.header.Unknown1 || a.header.Unknown2 != b.header.Unknown2)
		Error("header");
	if (a.groups.size() != b.groups.size())
		Error("attached object groups " + to_string(a.groups.size()) + " / " + to_string(b.groups.size()));
	else
		for (size_t g = 0; g < a.groups.size(); g++)
		{
			if (a.groups[g].first != b.groups[g].first || a.groups[g].second.size() != b.groups[g].second.size())
			{
				Error("attached object group " + to_string(g));
				continue;
			}
			for (size_t n = 0; n < a.groups[g].second.size(); n++)
			{
				const vector <float> &x = a.groups[g].second[n].second, &y = b.groups[g].second[n].second;
				bool same = a.groups[g].second[n].first == b.groups[g].second[n].first && x[44] == y[44] && x[45] == y[45];
				for (int i = 0; i < 44; i++)
					if (!(i % 4 == 3 && (i < 16 || i > 35)))			// W dei vettori: 1 (o residui)
						same &= Close(x[i], y[i], 1e-4f);
				if (!same)
					Error("attached object " + a.groups[g].second[n].first);
			}
		}
	unsigned int nB = min(a.bones.size(), b.bones.size());
	for (unsigned int i = 0; i < nB; i++)
	{
		const CHR_BONE &x = a.bones[i], &y = b.bones[i];
		bool same = x.Hierarchy == y.Hierarchy && strncmp(x.Bone_name, y.Bone_name, sizeof(x.Bone_name)) == 0 && x.Bone_name_hashed == y.Bone_name_hashed;
		for (int k = 0; k < 16; k++)
			same &= Close(x.LocalMatrix[k], y.LocalMatrix[k], 1e-4f) && Close(x.InverseBindMatrix[k], y.InverseBindMatrix[k], 1e-3f);
		for (int k = 0; k < 4; k++)
			same &= Close(x.Vector[k], y.Vector[k], 1e-4f);
		same &= Close(x.Unknown3, y.Unknown3, 1e-4f);
		if (!same)
			Error(string("bone ") + x.Bone_name);
	}

	// MESH1
	unsigned int split = 0, unused = 0;
	double max_pos = 0;
	set <unsigned int> invalid;
	for (unsigned int i = 0; i < a.v1.size(); i++)
		if (a.v1[i].Bone1 >= a.bones.size() || a.v1[i].Bone2 >= a.bones.size())
			invalid.insert(i);
	auto Used = [&](size_t m)								// Vertici usati dai triangoli del gioco (esclusi quelli con vertici senza bone)
	{
		set <unsigned int> used;
		if (m < a.tris.size())
			for (const array <unsigned int, 4> &t : a.tris[m])
				if (m || (!invalid.count(t[1]) && !invalid.count(t[2]) && !invalid.count(t[3])))
					used.insert({t[1], t[2], t[3]});
		return used;
	};
	set <unsigned int> used1 = Used(0);
	// I vertici ricostruiti hanno un altro ordine: ogni vertice usato dell'originale viene associato ad un vertice
	// ricostruito con le stesse bones e peso, posizione in posa di bind entro 0.1, stessa normale e UV; i vertici
	// ricostruiti identici tranne tangenti e binormali sono equivalenti (canon). I triangoli si confrontano attraverso l'associazione.
	auto BonesOk = [](const CHR_MESH1_VERTEX &x, const CHR_MESH1_VERTEX &y)		// Stesse bones e peso (anche scambiate)
	{
		double wx = x.Bone1 == x.Bone2 ? 1 : x.Weight / 32767.0, wy = y.Bone1 == y.Bone2 ? 1 : y.Weight / 32767.0;
		if (x.Bone1 == x.Bone2 || wx > 0.9999 || wx < 0.0001)
		{
			int bx = (x.Bone1 == x.Bone2 || wx > 0.9999) ? x.Bone1 : x.Bone2;
			int by = (y.Bone1 == y.Bone2 || wy > 0.9999) ? y.Bone1 : (wy < 0.0001 ? y.Bone2 : -1);
			return bx == by;
		}
		return (x.Bone1 == y.Bone1 && x.Bone2 == y.Bone2 && fabs(wx - wy) < 3 / 32767.0) || (x.Bone1 == y.Bone2 && x.Bone2 == y.Bone1 && fabs(wx - (1 - wy)) < 3 / 32767.0);
	};
	auto World = [](const ChrFile &f, const CHR_MESH1_VERTEX &x, V3 &p, V3 &n)
	{
		double w = x.Bone1 == x.Bone2 ? 1 : x.Weight / 32767.0;
		p = Blend(f, w, x.Bone1, x.Bone2, V3(x.X1 / 16.0, x.Y1 / 16.0, x.Z1 / 16.0), V3(x.X2 / 16.0, x.Y2 / 16.0, x.Z2 / 16.0), true);
		n = Blend(f, w, x.Bone1, x.Bone2, V3(x.X1n, x.Y1n, x.Z1n), V3(x.X2n, x.Y2n, x.Z2n), false);
	};
	if (a.mesh1.ID != b.mesh1.ID)
		Error("MESH1 ID");
	else if (nB == a.bones.size() && nB == b.bones.size())
	{
		const double cell = 0.5;
		auto Cell = [&](const V3 &p) { return array <int, 3>{(int)floor(p.x / cell), (int)floor(p.y / cell), (int)floor(p.z / cell)}; };
		vector <unsigned int> canon(b.v1.size());
		map <string, unsigned int> first;
		map <array <int, 3>, vector <unsigned int>> grid;
		vector <V3> pb(b.v1.size()), nb(b.v1.size());
		bool order_ok = true;
		for (unsigned int j = 0; j < b.v1.size(); j++)
		{
			const CHR_MESH1_VERTEX &y = b.v1[j];
			CHR_MESH1_VERTEX key = y;								// Tangenti e binormali escluse (ricalcolate per elemento)
			key.X1tg = key.Y1tg = key.Z1tg = key.X1bn = key.Y1bn = key.Z1bn = key.X2tg = key.Y2tg = key.Z2tg = key.X2bn = key.Y2bn = key.Z2bn = 0;
			canon[j] = first.emplace(string(reinterpret_cast<const char*>(&key), sizeof(key)), j).first->second;
			if (y.Bone1 >= nB || y.Bone2 >= nB)
				continue;
			World(b, y, pb[j], nb[j]);
			grid[Cell(pb[j])].push_back(j);
			if (j > 0)											// Ordine: una bone (crescente), poi due bones (coppia crescente)
			{
				const CHR_MESH1_VERTEX &z = b.v1[j - 1];
				order_ok &= make_tuple(z.Bone1 != z.Bone2, z.Bone1, z.Bone2) <= make_tuple(y.Bone1 != y.Bone2, y.Bone1, y.Bone2) && y.Bone1 <= y.Bone2;
			}
		}
		if (!order_ok)
			Error("MESH1 vertex order (single-bone vertices by bone, then two-bone vertices by bone pair)");
		vector <int> match(a.v1.size(), -1);
		unsigned int unmatched = 0;
		for (unsigned int i = 0; i < a.v1.size(); i++)
		{
			const CHR_MESH1_VERTEX &x = a.v1[i];
			if (x.Bone1 >= nB || x.Bone2 >= nB)
				continue;
			if (!used1.count(i))
			{
				unused++;
				continue;
			}
			V3 px, nx;
			World(a, x, px, nx);
			if ((Point(a.global[x.Bone1], V3(x.X1 / 16.0, x.Y1 / 16.0, x.Z1 / 16.0)) - Point(a.global[x.Bone2], V3(x.X2 / 16.0, x.Y2 / 16.0, x.Z2 / 16.0))).Length() > 0.5)
				split++;
			array <int, 3> c = Cell(px);
			double best = 1e30;
			for (int dx = -1; dx <= 1; dx++)
				for (int dy = -1; dy <= 1; dy++)
					for (int dz = -1; dz <= 1; dz++)
					{
						auto g = grid.find({c[0] + dx, c[1] + dy, c[2] + dz});
						if (g == grid.end())
							continue;
						for (unsigned int j : g->second)
						{
							const CHR_MESH1_VERTEX &y = b.v1[j];
							double dist = (px - pb[j]).Length();
							if (dist > 0.1 || nx.Dot(nb[j]) < 0.99 || abs(x.U - y.U) > 1 || abs(x.V - y.V) > 1 || !BonesOk(x, y))
								continue;
							double score = dist + abs(x.U - y.U) + abs(x.V - y.V) + (1 - nx.Dot(nb[j]));
							if (score < best)
							{
								best = score;
								match[i] = canon[j];
								max_pos = max(max_pos, dist);
							}
						}
					}
			if (match[i] < 0)
			{
				unmatched++;
				stringstream e;
				e << "MESH1 vertex " << i << " (bones " << (int)x.Bone1 << "/" << (int)x.Bone2 << " w " << x.Weight << ", position " << px.x << " " << px.y << " " << px.z << "): no equivalent vertex";
				Error(e.str());
			}
		}
		if (!unmatched && a.tris.size() == b.tris.size() && !a.tris.empty())
		{
			multiset <array <unsigned int, 4>> ta, tb;
			auto Canonical = [](array <unsigned int, 4> t)
			{
				rotate(t.begin() + 1, min_element(t.begin() + 1, t.end()), t.end());
				return t;
			};
			for (const array <unsigned int, 4> &t : a.tris[0])
				if (!invalid.count(t[1]) && !invalid.count(t[2]) && !invalid.count(t[3]))
					ta.insert(Canonical({t[0], (unsigned int)match[t[1]], (unsigned int)match[t[2]], (unsigned int)match[t[3]]}));
			for (const array <unsigned int, 4> &t : b.tris[0])
				tb.insert(Canonical({t[0], canon[t[1]], canon[t[2]], canon[t[3]]}));
			if (ta != tb)
				Error("triangles of MESH1 (" + to_string(ta.size()) + " / " + to_string(tb.size()) + ")");
		}
	}
	if (a.tris.size() != b.tris.size())
		Error("number of meshes");
	else
		for (size_t m = 1; m < a.tris.size(); m++)
			if (a.tris[m] != b.tris[m])
				Error("triangles of mesh " + to_string(m) + " (" + to_string(a.tris[m].size()) + " / " + to_string(b.tris[m].size()) + ")");

	// MESH2
	for (size_t m = 0; m < a.h2.size() && m < b.h2.size(); m++)
	{
		const CHR_MESH2_HEADER &x = a.h2[m], &y = b.h2[m];
		if (memcmp(&x, &y, sizeof(x)) != 0)
		{
			stringstream e;
			e << "MESH2 " << m << " header (flags " << x.Unknown2 << "/" << y.Unknown2 << ", id " << hex << x.ID << "/" << y.ID << dec << ", bone " << x.Bone_ref << "/" << y.Bone_ref
				<< ", anim " << x.Unknown3 << "/" << y.Unknown3 << ", vertices " << x.nVertices << "/" << y.nVertices << ")";
			Error(e.str());
			continue;
		}
		set <unsigned int> used = Used(m + 1);
		for (size_t i = 0; i < a.v2[m].size(); i++)
		{
			if (!used.count(i))
				continue;
			const CHR_MESH2_VERTEX &p = a.v2[m][i], &q = b.v2[m][i];
			V3 np = V3(p.Xn, p.Yn, p.Zn).Normalized(), nq = V3(q.Xn, q.Yn, q.Zn).Normalized();
			if (abs(p.X - q.X) > 1 || abs(p.Y - q.Y) > 1 || abs(p.Z - q.Z) > 1 || np.Dot(nq) < 0.99 || abs(p.U - q.U) > 1 || abs(p.V - q.V) > 1)
			{
				Error("MESH2 " + to_string(m) + " vertex " + to_string(i));
				break;
			}
		}
	}

	// Materiali e textures: confrontati attraverso i triangoli (identificatori per contenuto, vedi sopra)
	if (a.materials.size() != b.materials.size() || a.textures.size() != b.textures.size())
		msg(msg::TGT::FILE, msg::TYP::LOG) << filename << ": " << a.materials.size() << " materials and " << a.textures.size() << " textures in the original, "
			<< b.materials.size() << " and " << b.textures.size() << " rebuilt (only the used ones).";

	msg(msg::TGT::FILE, msg::TYP::LOG) << filename << ": MESH1 max position difference " << max_pos << ", " << split << " vertices with two different original positions"
		<< (invalid.empty() ? "" : ", " + to_string(invalid.size()) + " original vertices without a valid bone ignored")
		<< (unused ? ", " + to_string(unused) + " vertices used only by those triangles ignored" : "") << ".";
	for (const string &e : errors)
		msg(msg::TGT::FILE_CONS, msg::TYP::WARN) << filename << ": different " << e << ".";
	return errors.empty();
}
