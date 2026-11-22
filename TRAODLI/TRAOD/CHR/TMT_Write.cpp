#include "stdafx.h"
#include <set>
#include <array>
#include "Classes.h"
#include "AOD_HashNames.h"
#include "MA/MA_Scene.h"
#include "TRAOD/CHR/TMT_Struct.h"
#include "TRAOD/CHR/CHR_Functions.h"


/*==================================================================================================================
	BLEND SHAPES DEL VOLTO (TMT, formato in TMT_Struct.h) dalle scene di TRAODLE.

	Sorgente del file <NOME>.TMT: il nodo con tmtName = <NOME> (CHR_MorphNode di TRAODLE: tmtId, tmtMesh, tmtTargets,
	tmtBase) e i nodi blendShape della mesh del volto (un elemento della MESH2 per mesh Maya):
		- Characters\<CHR>.MA: TMT applicato al personaggio (nodo <CHR>_TMT_<NOME>), target = blendShape della scena;
		- Animations\<NOME>\*.ma: TMT di un filmato (nodo <namespace>_TMT con tmtCharacter = <CHR>), target = blendShape di
		  Characters\<CHR>.MA sostituiti dalle "reference edits" della scena dell'animazione (.ipt / .ict).
	Vertici: quelli della MESH2 tmtMesh nell'ordine scritto da CHR_WriteCharacter (CHR_FACE), quindi TMT e CHR restano
	allineati anche se la mesh cambia. Base = posizione e normale della mesh (spazio della bone, non quantizzate) + le
	differenze di tmtBase (vertici del TMT originale diversi dalla MESH2). Target: offset del blend shape (punti .ipt dei
	componenti .ict, oppure mesh target collegata a .igt meno la mesh base), ruotati nello spazio della bone.
	Il gioco non legge le normali dei target e le UV (DrawChar_StreamVectors_Morph_Char in TRAOD_P4.exe: posizione =
	base + somma dei pesi per gli offset, normale della base, UV, tangenti e binormali dalla mesh del CHR): le normali dei
	target sono ricalcolate dalla geometria (differenza tra le normali della mesh deformata e della base, vertici
	coincidenti uniti), le UV sono quelle della mesh.
==================================================================================================================*/


namespace {

typedef array <double, 3> P3;


vector <string> ListFiles (const string &pattern)				// Nomi dei file (senza cartella)
{
	vector <string> files;
	WIN32_FIND_DATAA fd;
	HANDLE h = FindFirstFileA(pattern.c_str(), &fd);
	if (h == INVALID_HANDLE_VALUE)
		return files;
	do
		if (!(fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY))
			files.push_back(fd.cFileName);
	while (FindNextFileA(h, &fd));
	FindClose(h);
	return files;
}


bool Contains (const string &path, const string &text)
{
	ifstream in(path, ios::binary);
	if (!in.is_open())
		return false;
	string data((istreambuf_iterator<char>(in)), istreambuf_iterator<char>());
	return data.find(text) != string::npos;
}


string NodeOf (const string &plug)
{
	return plug.substr(0, plug.find('.'));
}


vector <string> Words (const string &s)							// Parole di un valore (stringhe tra virgolette senza virgolette)
{
	vector <string> words;
	size_t i = 0;
	while (i < s.size())
	{
		while (i < s.size() && isspace((unsigned char)s[i]))
			i++;
		if (i >= s.size())
			break;
		string w;
		if (s[i] == '"')
		{
			for (i++; i < s.size() && s[i] != '"'; i++)
				w.push_back(s[i]);
			i++;
		}
		else
			while (i < s.size() && !isspace((unsigned char)s[i]))
				w.push_back(s[i++]);
		words.push_back(w);
	}
	return words;
}


// Valori di un setAttr senza "-type <tipo>" iniziale
vector <string> Values (vector <string> v)
{
	if (v.size() >= 2 && v[0] == "-type")
		v.erase(v.begin(), v.begin() + 2);
	return v;
}


// Offset di un target per vertice Maya: punti .ipt (N x y z w ...) dei componenti .ict (N "vtx[i]" "vtx[a:b]" ...)
map <int, P3> PointsOf (const vector <string> &ipt, const vector <string> &ict)
{
	map <int, P3> offsets;
	vector <int> vertices;
	for (size_t k = 1; k < ict.size(); k++)
	{
		const string &c = ict[k];
		size_t b = c.find("vtx[");
		if (b == string::npos)
			continue;
		const char *p = c.c_str() + b + 4;
		char *end;
		long first = strtol(p, &end, 10), last = first;
		if (*end == ':')
			last = strtol(end + 1, nullptr, 10);
		for (long v = first; v <= last; v++)
			vertices.push_back((int)v);
	}
	size_t n = ipt.empty() ? 0 : strtoul(ipt[0].c_str(), nullptr, 10);
	for (size_t i = 0; i < n && i < vertices.size() && 4 * i + 3 < ipt.size(); i++)
		offsets[vertices[i]] = P3{strtod(ipt[1 + 4 * i].c_str(), nullptr), strtod(ipt[2 + 4 * i].c_str(), nullptr), strtod(ipt[3 + 4 * i].c_str(), nullptr)};
	return offsets;
}


// Nodo blendShape che deforma la mesh di un transform: groupId collegato a <shape>.iog.og[k].gid e a <blendShape>.ip[k].gi
const MA_NODE *BlendShapeOf (const MA_SCENE &scene, const MA_NODE &transform)
{
	for (const MA_NODE *c : scene.Children(transform.name))
	{
		if (c->type != "mesh" || c->Str("io") == "yes")
			continue;
		string prefix = c->name + ".iog.og[";
		for (const pair <string, string> &g : scene.connections)
			if (g.second.compare(0, prefix.size(), prefix) == 0 && g.second.size() > 4 && g.second.compare(g.second.size() - 4, 4, ".gid") == 0)
				for (const pair <string, string> &b : scene.connections)
					if (b.first == NodeOf(g.first) + ".id")
					{
						const MA_NODE *n = scene.Find(NodeOf(b.second));
						if (n && n->type == "blendShape")
							return n;
					}
	}
	return nullptr;
}


// Offset del target t (vertici Maya): reference edits della scena dell'animazione, punti salvati nel nodo, oppure mesh
// target collegata (.igt) meno la mesh base (shape "Orig")
map <int, P3> TargetOf (const MA_SCENE &scene, const MA_NODE &transform, const MA_NODE &blend, unsigned int t, const map <string, vector <string>> *edits)
{
	string item = "it[0].itg[" + to_string(t) + "].iti[6000]";
	if (edits)
	{
		map <string, vector <string>>::const_iterator ipt = edits->find(item + ".ipt"), ict = edits->find(item + ".ict");
		if (ipt != edits->end() && ict != edits->end())
			return PointsOf(ipt->second, ict->second);
	}
	if (blend.Has(item + ".ipt") && blend.Has(item + ".ict"))
		return PointsOf(blend.attr.at(item + ".ipt"), blend.attr.at(item + ".ict"));
	map <int, P3> offsets;
	for (const pair <string, string> &c : scene.connections)
		if (c.second == blend.name + "." + item + ".igt")
		{
			const MA_NODE *target = scene.Find(NodeOf(c.first)), *orig = nullptr;
			for (const MA_NODE *s : scene.Children(transform.name))
				if (s->type == "mesh" && (!orig || s->Str("io") == "yes"))
					orig = s;
			if (!target || !orig)
				break;
			vector <float> a = target->Array("vt"), b = orig->Array("vt");
			for (size_t v = 0; 3 * v + 2 < a.size() && 3 * v + 2 < b.size(); v++)
				if (a[3 * v] != b[3 * v] || a[3 * v + 1] != b[3 * v + 1] || a[3 * v + 2] != b[3 * v + 2])
					offsets[(int)v] = P3{(double)a[3 * v] - b[3 * v], (double)a[3 * v + 1] - b[3 * v + 1], (double)a[3 * v + 2] - b[3 * v + 2]};
		}
	return offsets;
}


// Normali per vertice (facce di area unitaria sommate sui vertici coincidenti: le cuciture delle UV non spezzano la normale)
vector <P3> Normals (const vector <P3> &pos, const vector <unsigned int> &faces, const vector <int> &weld)
{
	vector <P3> sum(pos.size(), P3{0, 0, 0});
	for (size_t f = 0; f + 2 < faces.size(); f += 3)
	{
		const P3 &a = pos[faces[f]], &b = pos[faces[f + 1]], &c = pos[faces[f + 2]];
		P3 e1{b[0] - a[0], b[1] - a[1], b[2] - a[2]}, e2{c[0] - a[0], c[1] - a[1], c[2] - a[2]};
		P3 n{e1[1] * e2[2] - e1[2] * e2[1], e1[2] * e2[0] - e1[0] * e2[2], e1[0] * e2[1] - e1[1] * e2[0]};
		double l = sqrt(n[0] * n[0] + n[1] * n[1] + n[2] * n[2]);
		if (l == 0)
			continue;
		for (int k = 0; k < 3; k++)
			for (int i = 0; i < 3; i++)
				sum[weld[faces[f + k]]][i] += n[i] / l;
	}
	vector <P3> normals(pos.size());
	for (size_t v = 0; v < pos.size(); v++)
	{
		const P3 &s = sum[weld[v]];
		double l = sqrt(s[0] * s[0] + s[1] * s[1] + s[2] * s[2]);
		normals[v] = l > 0 ? P3{s[0] / l, s[1] / l, s[2] / l} : P3{0, 0, 0};
	}
	return normals;
}

}		// namespace


bool TMT_Write (const string &filename, vector <char> &data)
{
	string name = filename.substr(0, filename.find('.'));
	string tag = "\".tmtName\" -type \"string\" \"" + name + "\";";

	// Sorgente: scena del personaggio, altrimenti scena di un'animazione del filmato <NOME>
	MA_SCENE chr_scene, anim_scene;
	string chrname;
	const MA_NODE *tmt = nullptr;
	map <string, map <string, vector <string>>> edits;			// Reference edits: blendShape (senza namespace) -> attributo -> valori
	string folder = TRAODLI_IO.folder_level + "Characters\\";
	for (const string &f : ListFiles(folder + "*.MA"))
	{
		if (!Contains(folder + f, tag) || !chr_scene.Load(folder + f))
			continue;
		for (const MA_NODE &n : chr_scene.nodes)
			if (n.Str("tmtName") == name && n.Has("tmtMesh"))
				tmt = &n;
		if (tmt)
		{
			chrname = f.substr(0, f.rfind('.'));
			break;
		}
	}
	if (!tmt)
	{
		string anim_folder = TRAODLI_IO.folder_level + "Animations\\" + name + "\\";
		for (const string &f : ListFiles(anim_folder + "*.ma"))
		{
			if (!Contains(anim_folder + f, tag) || !anim_scene.Load(anim_folder + f))
				continue;
			for (const MA_NODE &n : anim_scene.nodes)
				if (n.Str("tmtName") == name && n.Has("tmtMesh"))
					tmt = &n;
			if (tmt)
				break;
		}
		if (!tmt)
		{
			msg(msg::TGT::FILE_CONS, msg::TYP::WARN) << filename << ": no scene with tmtName " << name << " (Characters\\*.MA, Animations\\" << name << "\\*.ma).";
			return false;
		}
		chrname = tmt->Str("tmtCharacter");
		if (!chr_scene.Load(folder + chrname + ".MA"))
		{
			msg(msg::TGT::FILE_CONS, msg::TYP::WARN) << filename << ": " << folder << chrname << ".MA not found.";
			return false;
		}
		for (const MA_NODE &n : anim_scene.nodes)				// "2 <ns:nodo> <attributo> <valore>" (setAttr nel riferimento)
		{
			if (n.type != "reference" || !n.Has("ed"))
				continue;
			const vector <string> &e = n.attr.at("ed");
			for (size_t k = 0; k + 3 < e.size(); k++)
				if (e[k] == "2" && e[k + 1].find(':') != string::npos && e[k + 2].compare(0, 6, "it[0].") == 0)
				{
					string node = e[k + 1].substr(e[k + 1].rfind(':') + 1);
					edits[node][e[k + 2]] = Values(Words(e[k + 3]));
					k += 3;
				}
		}
	}
	uint32_t id = AOD_NodeHash(tmt->Str("tmtId")), base_id = AOD_NodeHash(tmt->Str("tmtMesh"));
	unsigned int nT = (unsigned int)tmt->Int("tmtTargets", 7);
	vector <float> fix = tmt->Floats("tmtBase");

	// Mesh del volto come nel CHR
	CHR_FACE face;
	face.id = base_id;
	vector <char> unused;
	if (!CHR_WriteCharacter(chr_scene, chrname, unused, &face))
	{
		msg(msg::TGT::FILE_CONS, msg::TYP::WARN) << filename << ": the meshes of " << chrname << ".MA cannot be built (see the errors above).";
		return false;
	}
	if (face.pos.empty())
	{
		msg(msg::TGT::FILE_CONS, msg::TYP::WARN) << filename << ": face mesh " << tmt->Str("tmtMesh") << " not found in " << chrname << ".MA.";
		return false;
	}
	unsigned int nV = face.pos.size() / 3;
	vector <P3> base(nV), normal(nV);
	for (unsigned int v = 0; v < nV; v++)
		for (int i = 0; i < 3; i++)
		{
			base[v][i] = face.pos[3 * v + i];
			normal[v][i] = face.normal[3 * v + i];
		}
	for (size_t k = 0; k + 6 < fix.size(); k += 7)				// Vertici base del TMT diversi dalla MESH2
	{
		unsigned int v = (unsigned int)fix[k];
		if (v >= nV)
			continue;
		for (int i = 0; i < 3; i++)
		{
			base[v][i] += fix[k + 1 + i];
			normal[v][i] += fix[k + 4 + i];
		}
	}

	// Offset dei target nello spazio della bone (vertici condivisi tra elementi: il primo elemento che li sposta)
	const double *m = face.world_to_bone;
	vector <vector <P3>> offset(nT, vector <P3>(nV, P3{0, 0, 0}));
	vector <vector <bool>> found(nT, vector <bool>(nV, false));
	unsigned int blendshapes = 0;
	for (const pair <const string, vector <int>> &e : face.index)
	{
		const MA_NODE *transform = chr_scene.Find(e.first);
		const MA_NODE *blend = transform ? BlendShapeOf(chr_scene, *transform) : nullptr;
		if (!blend)
			continue;
		blendshapes++;
		map <string, map <string, vector <string>>>::const_iterator ed = edits.find(blend->name);
		for (unsigned int t = 0; t < nT; t++)
			for (const pair <const int, P3> &o : TargetOf(chr_scene, *transform, *blend, t, ed != edits.end() ? &ed->second : nullptr))
			{
				if (o.first < 0 || (size_t)o.first >= e.second.size() || e.second[o.first] < 0 || (unsigned int)e.second[o.first] >= nV || found[t][e.second[o.first]])
					continue;
				int v = e.second[o.first];
				const P3 &d = o.second;
				offset[t][v] = P3{d[0] * m[0] + d[1] * m[4] + d[2] * m[8], d[0] * m[1] + d[1] * m[5] + d[2] * m[9], d[0] * m[2] + d[1] * m[6] + d[2] * m[10]};
				found[t][v] = true;
			}
	}
	if (!blendshapes)
		msg(msg::TGT::FILE_CONS, msg::TYP::WARN) << filename << ": no blendShape on the face mesh of " << chrname << ".MA. Targets written as zero.";

	// Normali dei target: differenza tra le normali calcolate della mesh deformata e della base (stesso verso delle normali)
	map <array <long long, 3>, int> first;
	vector <int> weld(nV);
	for (unsigned int v = 0; v < nV; v++)
		weld[v] = first.emplace(array <long long, 3>{llround(base[v][0] * 1000), llround(base[v][1] * 1000), llround(base[v][2] * 1000)}, (int)v).first->second;
	vector <P3> base_normals = Normals(base, face.faces, weld);
	double dot = 0;
	for (unsigned int v = 0; v < nV; v++)
		dot += base_normals[v][0] * normal[v][0] + base_normals[v][1] * normal[v][1] + base_normals[v][2] * normal[v][2];
	double sign = dot < 0 ? -1 : 1;

	// File: header, per ogni vertice base + target, padding a 2048
	TMT_HEADER h;
	h.Magic = TMT_MAGIC;
	h.Size = sizeof(TMT_HEADER) + nV * (1 + nT) * sizeof(TMT_VERTEX);
	h.Id = id;
	h.BaseId = base_id;
	h.nTargets = nT;
	h.nVertices = nV;
	h.VERTICES_PTR = sizeof(TMT_HEADER) - 8;
	h.pad = 0;
	vector <TMT_VERTEX> records((size_t)nV * (1 + nT));
	for (unsigned int v = 0; v < nV; v++)
	{
		TMT_VERTEX &r = records[(size_t)v * (1 + nT)];
		r.X = (float)base[v][0];	r.Y = (float)base[v][1];	r.Z = (float)base[v][2];
		r.Xn = (float)normal[v][0];	r.Yn = (float)normal[v][1];	r.Zn = (float)normal[v][2];
		r.U = face.uv[2 * v];		r.V = face.uv[2 * v + 1];
	}
	for (unsigned int t = 0; t < nT; t++)
	{
		vector <P3> moved(nV);
		for (unsigned int v = 0; v < nV; v++)
			for (int i = 0; i < 3; i++)
				moved[v][i] = base[v][i] + offset[t][v][i];
		vector <P3> moved_normals = Normals(moved, face.faces, weld);
		for (unsigned int v = 0; v < nV; v++)
		{
			TMT_VERTEX &r = records[(size_t)v * (1 + nT) + 1 + t];
			float d[3];
			for (int i = 0; i < 3; i++)
			{
				d[i] = (float)(sign * (moved_normals[v][i] - base_normals[v][i]));
				if (fabsf(d[i]) < 1e-6f)
					d[i] = 0;
			}
			r.X = (float)offset[t][v][0];	r.Y = (float)offset[t][v][1];	r.Z = (float)offset[t][v][2];
			r.Xn = d[0];	r.Yn = d[1];	r.Zn = d[2];
			r.U = face.uv[2 * v];			r.V = face.uv[2 * v + 1];
		}
	}
	data.assign(reinterpret_cast<const char*>(&h), reinterpret_cast<const char*>(&h) + sizeof(h));
	data.insert(data.end(), reinterpret_cast<const char*>(records.data()), reinterpret_cast<const char*>(records.data()) + records.size() * sizeof(TMT_VERTEX));
	data.resize((data.size() + 2047) / 2048 * 2048, 0);
	return true;
}


/*------------------------------------------------------------------------------------------------------------------
Confronto: header, posizioni e normali della base e offset delle posizioni dei target (gli unici dati letti dal gioco,
vedi sopra). Tolleranze: base entro 0.04 (quantizzazione della MESH2 da cui proviene la mesh Maya, 1/32), normali entro
0.025 per componente, offset entro 0.001 (testo a 9 cifre ruotato nello spazio del mondo e ritorno).
------------------------------------------------------------------------------------------------------------------*/
bool TMT_Compare (const string &filename, const vector <char> &original, const vector <char> &rebuilt)
{
	if (original.size() < sizeof(TMT_HEADER) || rebuilt.size() < sizeof(TMT_HEADER))
		return false;
	TMT_HEADER a, b;
	memcpy(&a, original.data(), sizeof(a));
	memcpy(&b, rebuilt.data(), sizeof(b));
	if (a.Magic != b.Magic || a.Size != b.Size || a.Id != b.Id || a.BaseId != b.BaseId || a.nTargets != b.nTargets || a.nVertices != b.nVertices || a.VERTICES_PTR != b.VERTICES_PTR)
	{
		msg(msg::TGT::FILE_CONS, msg::TYP::WARN) << filename << ": different header (Id " << hex << uppercase << a.Id << "/" << b.Id << ", BaseId " << a.BaseId << "/" << b.BaseId << dec
			<< ", targets " << a.nTargets << "/" << b.nTargets << ", vertices " << a.nVertices << "/" << b.nVertices << ").";
		return false;
	}
	size_t n = (size_t)a.nVertices * (1 + a.nTargets);
	if (8 + a.VERTICES_PTR + n * sizeof(TMT_VERTEX) > original.size() || 8 + b.VERTICES_PTR + n * sizeof(TMT_VERTEX) > rebuilt.size())
		return false;
	const TMT_VERTEX *x = reinterpret_cast<const TMT_VERTEX*>(original.data() + 8 + a.VERTICES_PTR);
	const TMT_VERTEX *y = reinterpret_cast<const TMT_VERTEX*>(rebuilt.data() + 8 + b.VERTICES_PTR);
	float max_pos = 0, max_normal = 0, max_offset = 0;
	unsigned int bad = 0;
	for (size_t k = 0; k < n; k++)
	{
		bool is_base = k % (1 + a.nTargets) == 0;
		float dp = max(fabsf(x[k].X - y[k].X), max(fabsf(x[k].Y - y[k].Y), fabsf(x[k].Z - y[k].Z)));
		if (is_base)
		{
			float dn = max(fabsf(x[k].Xn - y[k].Xn), max(fabsf(x[k].Yn - y[k].Yn), fabsf(x[k].Zn - y[k].Zn)));
			max_pos = max(max_pos, dp);
			max_normal = max(max_normal, dn);
			if (dp > 0.04f || dn > 0.025f)
				bad++;
		}
		else
		{
			max_offset = max(max_offset, dp);
			if (dp > 0.001f)
				bad++;
		}
	}
	msg(msg::TGT::FILE, msg::TYP::LOG) << filename << ": max difference base position " << max_pos << ", base normal " << max_normal << ", target offset " << max_offset << ".";
	if (bad)
		msg(msg::TGT::FILE_CONS, msg::TYP::WARN) << filename << ": " << bad << " vertex records differ (max base position " << max_pos << ", base normal " << max_normal << ", target offset " << max_offset << ").";
	return bad == 0;
}
