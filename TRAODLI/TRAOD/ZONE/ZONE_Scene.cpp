#include "stdafx.h"
#include <set>
#include <array>
#include <tuple>
#include "Classes.h"
#include "AOD_HashNames.h"
#include "MA/MA_Scene.h"
#include "MA/MA_Strip.h"
#include "TEXTURE/TEX_Functions.h"
#include "TRAOD/MAT/MAT_Functions.h"
#include "TRAOD/CHR/CHR_Functions.h"
#include "TRAOD/ZONE/ZONE_Struct.h"
#include "TRAOD/ZONE/ZONE_Functions.h"
#include "TRAOD/ZONE/ZONE_Scene.h"
#include "TRAOD/RMX/RMX_Functions.h"
#include "TRAOD/PRJ/PRJ_Project.h"


/*==================================================================================================================
	ZONE - FASE 2: STANZE, MATERIALI, OGGETTI E FAKES DALLA SCENA DI MAYA (Zones\<LIVELLO>_Z<nn>.MA)

	Stanze: ogni stanza della scena Rooms (RMX_IsRoom, hash da RMX_RoomLabel e posizione = centro del box da RMX_RoomBox,
	gli stessi valori usati dal writer dell'RMX) la cui geometria e' nella scena della zona: il gruppo il cui nome e' il nome della stanza o
	finisce con "_<nome>" (TRAODLE: <LIVELLO>_Z<nn>_ROOM_<i>_<nome>). Ogni mesh sotto il gruppo e' un elemento (un solo
	materiale per mesh). Vertici nello spazio della stanza: punto nel mondo (trasformazioni di Maya) meno la posizione della stanza (centro del box)
	(il gioco somma la posizione della stanza, mapBindMeshGeometryPC). Mesh che escono dal box della stanza di piu' di 1
	unita' contate e nel log (il gioco assegna i punti alle stanze con i box, mapGetRoomFromPoint; negli originali le cupole
	del cielo, presenti in ogni stanza, escono di decine di migliaia di unita').
	Vertici (40 bytes): posizione, UV dei set 0 e 1 (shadow map), normale (byte = 128 + 127 n), tangente e binormale
	(ricalcolate dalle UV del set 0), vertex color (set 0). Un vertice per combinazione di punto, UV, colore e normale.
	Elementi: un triangle strip per mesh (MA_StripTriangles, sempre strip come negli originali), lunghezza pari,
	intervallo dei vertici e bounding box misurati sui vertici.
	Materiali e textures: lista creata da zero con i soli materiali usati (TRAOD/MAT: tipo standard dalla rete di nodi,
	textures con una texture per immagine), uniti per contenuto con quelli degli oggetti. DoubleSided dalla mesh (.ds): un
	materiale usato da mesh a faccia singola e doppia viene sdoppiato. Codifica (CheckDoubleSided di TRAODLE: faccia
	singola solo con fusione 0 e DoubleSided 0): opaco a faccia singola fusione 0 / DoubleSided 0, opaco a doppia faccia
	1 / 1 (la codifica piu' usata negli originali), trasparenza 3 / 0, additiva 2 / 0, sottrattiva 0 / 1 (trasparenza e
	fusioni sono sempre a doppia faccia).
	Oggetti: ZONE_BuildObjects (ZONE_Objects.cpp). Se nessuna scena del livello contiene oggetti, blocchi originali con i
	materiali originali (record e textures copiati, uniti per contenuto) rimappati sulla nuova lista.
	Fakes: un gruppo con fakeIndex e objectSlot per Fake (TRAODLE: <LIVELLO>_Z<nn>_FAKE_<slot>), nell'ordine della scena:
	posizione e scala dal transform, UserPad = fakeIndex, MeshN = objectSlot, NodeFlags 8 con followCamera (altrimenti 4),
	hash da nodeHash, bounding box misurato sulle mesh del gruppo nel mondo (collisioni escluse). La rotazione non e'
	letta dal gioco (SYS_DRAW_CRP::CalculateFakes).
==================================================================================================================*/


ZONE_M44 ZONE_Mul (const ZONE_M44 &a, const ZONE_M44 &b)
{
	ZONE_M44 r;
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


ZONE_M44 ZONE_Local (const MA_NODE &n)
{
	float t[3] = {0, 0, 0}, r[3] = {0, 0, 0}, s[3] = {1, 1, 1}, f[16];
	n.Vec3("t", t[0], t[1], t[2]);
	n.Vec3("r", r[0], r[1], r[2]);
	n.Vec3("s", s[0], s[1], s[2]);
	CHR_EulerMatrix(r[0], r[1], r[2], f);
	ZONE_M44 m;
	for (int i = 0; i < 16; i++)
		m.m[i] = f[i];
	for (int i = 0; i < 3; i++)
		for (int j = 0; j < 3; j++)
			m.m[4 * i + j] *= s[i];
	m.m[12] = t[0];	m.m[13] = t[1];	m.m[14] = t[2];
	return m;
}


ZONE_M44 ZONE_World (const MA_SCENE &scene, const string &node)
{
	const MA_NODE *n = scene.Find(node);
	if (!n)
		return ZONE_M44();
	return n->parent.empty() ? ZONE_Local(*n) : ZONE_Mul(ZONE_Local(*n), ZONE_World(scene, n->parent));
}


ZONE_M44 ZONE_Relative (const MA_SCENE &scene, const string &node, const string &ancestor)
{
	ZONE_M44 m;
	for (const MA_NODE *n = scene.Find(node); n && n->name != ancestor; n = n->parent.empty() ? nullptr : scene.Find(n->parent))
		m = ZONE_Mul(m, ZONE_Local(*n));
	return m;
}


string ZONE_NodeOf (const string &plug)
{
	return plug.substr(0, plug.find('.'));
}


bool ZONE_Inside (const MA_SCENE &scene, const MA_NODE &n, const string &group)
{
	for (string p = n.parent; !p.empty(); )
	{
		if (p == group)
			return true;
		const MA_NODE *pn = scene.Find(p);
		p = pn ? pn->parent : "";
	}
	return false;
}


bool ZONE_Link (const string &zone, string &path, string &group)
{
	const PRJ_PROJECT *project = PRJ_Level(TRAODLI_IO.folder_level, TRAODLI_IO.level);
	const PRJ_LINK *link = project && zone.size() > 1 ? project->Zone(atoi(zone.c_str() + 1)) : nullptr;
	if (!link || !link->Assigned())
		return false;
	path = TRAODLI_IO.folder_level + link->path;
	for (char &c : path)
		if (c == '/')
			c = '\\';
	group = link->group;
	return true;
}


bool ZONE_LoadScene (const string &zone, MA_SCENE &scene, string &path)
{
	string group;
	if (!ZONE_Link(zone, path, group))
		return false;
	if (!scene.Load(path))
	{
		msg(msg::TGT::FILE_CONS, msg::TYP::ERR) << "Zone " << zone << ": cannot read " << path << ".";
		return false;
	}
	const MA_NODE *g = scene.Find(group);
	if (!g)
	{
		msg(msg::TGT::FILE_CONS, msg::TYP::ERR) << "Zone " << zone << ": the group " << group << " is not in " << path << ".";
		return false;
	}
	set <string> keep, remove;													// Il gruppo, i suoi antenati e i discendenti restano
	keep.insert(g->name);
	for (string p = g->parent; !p.empty(); )
	{
		keep.insert(p);
		const MA_NODE *pn = scene.Find(p);
		p = pn ? pn->parent : "";
	}
	for (const MA_NODE &n : scene.nodes)
		if ((n.type == "transform" || !n.parent.empty()) && !keep.count(n.name) && !ZONE_Inside(scene, n, g->name))
			remove.insert(n.name);
	scene.Remove(remove);
	return true;
}


vector <string> ZONE_LinkedZones ()
{
	vector <string> zones;
	const PRJ_PROJECT *project = PRJ_Level(TRAODLI_IO.folder_level, TRAODLI_IO.level);
	if (!project)
		return zones;
	vector <int> ids;
	for (const PRJ_LINK &l : project->zones)
		if (l.Assigned())
			ids.push_back(l.id);
	sort(ids.begin(), ids.end());
	for (int id : ids)
	{
		char name[16];
		snprintf(name, sizeof(name), "Z%02d", id);
		zones.push_back(name);
	}
	return zones;
}


const MA_NODE *ZONE_MeshShape (const MA_SCENE &scene, const string &transform)
{
	const MA_NODE *shape = nullptr;
	for (const MA_NODE *c : scene.Children(transform))
		if (c->type == "mesh" && c->Str("io") != "yes")
			shape = c;
	return shape;
}


namespace {

uint8_t NormalByte (double v)											// 0 compare in qualche originale (normale nulla, esportata da TRAODLE come -1.008)
{
	return (uint8_t)max(0.0, min(255.0, floor(v * 127 + 128.5)));
}


void Encode (const double v[3], uint8_t out[3])
{
	for (int x = 0; x < 3; x++)
		out[x] = NormalByte(v[x]);
}


template <class T> void Append (vector <char> &d, const T &value)
{
	d.insert(d.end(), reinterpret_cast<const char*>(&value), reinterpret_cast<const char*>(&value) + sizeof(T));
}


// Materiali e textures originali (sezione TEXTURE_PTR .. MESH_PTR)
struct OriginalMaterials {
	vector <ZONE_MATERIALS_LIST> materials;
	vector <MAT_TEXTURE> textures;
};


bool ParseMaterials (const vector <char> &d, OriginalMaterials &out)
{
	ZONE_MATERIALS_HEADER h;
	if (d.size() < sizeof(h))
		return false;
	memcpy(&h, d.data(), sizeof(h));
	size_t o = sizeof(h);
	if (o + sizeof(ZONE_MATERIALS_LIST) * (size_t)h.nMaterials + sizeof(ZONE_TEXTURE_LIST) * (size_t)h.nTextures > d.size())
		return false;
	out.materials.resize(h.nMaterials);
	memcpy(out.materials.data(), &d[o], sizeof(ZONE_MATERIALS_LIST) * h.nMaterials);
	o += sizeof(ZONE_MATERIALS_LIST) * (size_t)h.nMaterials;
	size_t raw = o + sizeof(ZONE_TEXTURE_LIST) * (size_t)h.nTextures;
	for (uint32_t t = 0; t < h.nTextures; t++)
	{
		ZONE_TEXTURE_LIST tl;
		memcpy(&tl, &d[o + sizeof(tl) * t], sizeof(tl));
		if (raw + tl.RAWsize > d.size())
			return false;
		MAT_TEXTURE tex;
		tex.format = tl.DXT;
		tex.type = tl.ColourBumpShadow;
		tex.mips = tl.Mips;
		tex.width = tl.Xsize;
		tex.height = tl.Ysize;
		tex.raw.assign(d.begin() + raw, d.begin() + raw + tl.RAWsize);
		raw += tl.RAWsize;
		out.textures.push_back(tex);
	}
	return true;
}

}		// namespace


// Mesh di Maya -> elemento (vertici trasformati da w, meno origin)
bool ZONE_ReadMesh (const MA_SCENE &scene, const MA_NODE &transform, const ZONE_M44 &w, const double origin[3], ZONE_ELEMENT &el)
{
	const MA_NODE *shape = ZONE_MeshShape(scene, transform.name);
	if (!shape)
		return false;
	string ds = shape->Str("ds");
	el.double_sided = !(ds == "no" || ds == "0" || ds == "off");
	vector <float> vt = shape->Array("vt"), ed = shape->Array("ed"), uv0 = shape->Array("uvst[0].uvsp"), uv1 = shape->Array("uvst[1].uvsp");
	vector <float> nr = shape->Array("n"), cl = shape->Array("clst[0].clsp");
	vector <string> fc = shape->Tokens("fc");
	if (shape->attr.count("pt") || shape->Tokens("pt").size())
		msg(msg::TGT::FILE_CONS, msg::TYP::WARN) << transform.name << ": vertex tweaks (.pt) are not read: freeze the mesh in Maya.";
	unsigned int nV = vt.size() / 3;

	// Facce: vertici, UV dei due set, colori, normale per vertice di faccia
	struct FV { unsigned int v; int uv0 = -1, uv1 = -1, col = -1; double n[3]; bool has_n = false; };
	vector <vector <FV>> faces;
	unsigned int face_vertex = 0;
	for (size_t i = 0; i < fc.size();)
	{
		if (fc[i] != "f" || i + 1 >= fc.size())
		{
			i++;
			continue;
		}
		int count = atoi(fc[i + 1].c_str());
		vector <FV> poly(count);
		for (int k = 0; k < count && i + 2 + k < fc.size(); k++)
		{
			int e = atoi(fc[i + 2 + k].c_str());
			unsigned int edge = e >= 0 ? e : -e - 1;
			if (3 * edge + 1 >= ed.size())
				return false;
			poly[k].v = (unsigned int)(e >= 0 ? ed[3 * edge] : ed[3 * edge + 1]);
		}
		i += 2 + count;
		while (i < fc.size() && fc[i] != "f")
		{
			if ((fc[i] == "mu" || fc[i] == "mc") && i + 2 < fc.size())
			{
				int set = atoi(fc[i + 1].c_str()), m = atoi(fc[i + 2].c_str());
				for (int k = 0; k < m && k < count && i + 3 + k < fc.size(); k++)
				{
					int value = atoi(fc[i + 3 + k].c_str());
					if (fc[i] == "mc")
						poly[k].col = value;
					else if (set == 0)
						poly[k].uv0 = value;
					else if (set == 1)
						poly[k].uv1 = value;
				}
				i += 3 + m;
			}
			else
			{
				if (fc[i] == "h")
					msg(msg::TGT::FILE_CONS, msg::TYP::WARN) << transform.name << ": polygon holes are not supported.";
				i++;
			}
		}
		for (FV &f : poly)
		{
			if (3 * face_vertex + 2 < nr.size() && fabs(nr[3 * face_vertex]) < 1e10f)
			{
				f.n[0] = nr[3 * face_vertex];	f.n[1] = nr[3 * face_vertex + 1];	f.n[2] = nr[3 * face_vertex + 2];
				f.has_n = true;
			}
			face_vertex++;
		}
		faces.push_back(poly);
	}

	// Normali mancanti: media delle facce
	vector <array <double, 3>> vn(nV, array <double, 3>{0, 0, 0});
	for (const vector <FV> &poly : faces)
		for (size_t k = 1; k + 1 < poly.size(); k++)
		{
			unsigned int a = poly[0].v, b = poly[k].v, c = poly[k + 1].v;
			if (a >= nV || b >= nV || c >= nV)
				return false;
			double e1[3], e2[3];
			for (int x = 0; x < 3; x++)
			{
				e1[x] = vt[3 * b + x] - vt[3 * a + x];
				e2[x] = vt[3 * c + x] - vt[3 * a + x];
			}
			double n[3] = {e1[1] * e2[2] - e1[2] * e2[1], e1[2] * e2[0] - e1[0] * e2[2], e1[0] * e2[1] - e1[1] * e2[0]};
			for (unsigned int v : {a, b, c})
				for (int x = 0; x < 3; x++)
					vn[v][x] += n[x];
		}

	// Vertici del gioco: uno per combinazione di punto, UV, colore e normale
	map <tuple <unsigned int, int, int, int, int, int, int>, unsigned int> index;
	for (const vector <FV> &poly : faces)
	{
		vector <unsigned int> out;
		for (const FV &f : poly)
		{
			double n[3];
			for (int x = 0; x < 3; x++)
				n[x] = f.has_n ? f.n[x] : vn[f.v][x];
			double wn[3] = {n[0] * w.m[0] + n[1] * w.m[4] + n[2] * w.m[8], n[0] * w.m[1] + n[1] * w.m[5] + n[2] * w.m[9], n[0] * w.m[2] + n[1] * w.m[6] + n[2] * w.m[10]};
			double l = sqrt(wn[0] * wn[0] + wn[1] * wn[1] + wn[2] * wn[2]), l0 = sqrt(n[0] * n[0] + n[1] * n[1] + n[2] * n[2]);
			if (!f.has_n)
				l0 = 1;
			for (double &x : wn)										// Stessa lunghezza della normale di Maya (i byte originali)
				x = l > 0 ? x * l0 / l : 0;
			auto key = make_tuple(f.v, f.uv0, f.uv1, f.col, (int)NormalByte(wn[0]), (int)NormalByte(wn[1]), (int)NormalByte(wn[2]));
			auto it = index.find(key);
			if (it == index.end())
			{
				ZONE_VERTEX v;
				double p[3] = {vt[3 * f.v], vt[3 * f.v + 1], vt[3 * f.v + 2]};
				for (int x = 0; x < 3; x++)
					v.p[x] = (float)(p[0] * w.m[x] + p[1] * w.m[4 + x] + p[2] * w.m[8 + x] + w.m[12 + x] - origin[x]);
				v.uv1[0] = f.uv0 >= 0 && 2 * (size_t)f.uv0 + 1 < uv0.size() ? uv0[2 * f.uv0] : 0;
				v.uv1[1] = f.uv0 >= 0 && 2 * (size_t)f.uv0 + 1 < uv0.size() ? uv0[2 * f.uv0 + 1] : 0;
				v.uv2[0] = f.uv1 >= 0 && 2 * (size_t)f.uv1 + 1 < uv1.size() ? uv1[2 * f.uv1] : 0;
				v.uv2[1] = f.uv1 >= 0 && 2 * (size_t)f.uv1 + 1 < uv1.size() ? uv1[2 * f.uv1 + 1] : 0;
				for (int x = 0; x < 3; x++)
				{
					v.n[x] = wn[x];
					float c = f.col >= 0 && 4 * (size_t)f.col + 2 < cl.size() ? cl[4 * f.col + x] : 1.0f;	// Senza vertex color: bianco
					v.col[x] = (uint8_t)max(0.0f, min(255.0f, floorf(c * 255 + 0.5f)));
				}
				it = index.emplace(key, (unsigned int)el.vertices.size()).first;
				el.vertices.push_back(v);
			}
			out.push_back(it->second);
		}
		for (size_t k = 1; k + 1 < out.size(); k++)					// Poligoni triangolati a ventaglio
			if (out[0] != out[k] && out[k] != out[k + 1] && out[0] != out[k + 1])
				el.tris.insert(el.tris.end(), {out[0], out[k], out[k + 1]});
	}

	// Tangenti e binormali dalle UV del set 0
	for (size_t f = 0; f + 2 < el.tris.size(); f += 3)
	{
		ZONE_VERTEX *v[3] = {&el.vertices[el.tris[f]], &el.vertices[el.tris[f + 1]], &el.vertices[el.tris[f + 2]]};
		double e1[3], e2[3];
		for (int x = 0; x < 3; x++)
		{
			e1[x] = v[1]->p[x] - v[0]->p[x];
			e2[x] = v[2]->p[x] - v[0]->p[x];
		}
		double du1 = v[1]->uv1[0] - v[0]->uv1[0], dv1 = v[1]->uv1[1] - v[0]->uv1[1], du2 = v[2]->uv1[0] - v[0]->uv1[0], dv2 = v[2]->uv1[1] - v[0]->uv1[1];
		double r = du1 * dv2 - du2 * dv1;
		if (fabs(r) < 1e-12)
			continue;
		for (int k = 0; k < 3; k++)
			for (int x = 0; x < 3; x++)
			{
				v[k]->tg[x] += (e1[x] * dv2 - e2[x] * dv1) / r;
				v[k]->bn[x] += (e2[x] * du1 - e1[x] * du2) / r;
			}
	}

	// Materiale: shadingEngine della shape (uno solo, regola dell'utente)
	set <string> engines;
	for (size_t i : scene.ConnectionsFrom(shape->name))
	{
		const pair <string, string> &c = scene.connections[i];
		if (c.first.find(".iog") != string::npos && c.second.size() > 4 && c.second.compare(c.second.size() - 4, 4, ".dsm") == 0)
		{
			const MA_NODE *sg = scene.Find(ZONE_NodeOf(c.second));
			if (sg && sg->type == "shadingEngine")
				engines.insert(sg->name);
		}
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
	{
		el.material = sg;													// Senza shader: il nome dello shadingEngine
		for (size_t i : scene.ConnectionsTo(sg))
			if (scene.connections[i].second == sg + ".ss")
				el.material = ZONE_NodeOf(scene.connections[i].first);
	}
	return true;
}


/*------------------------------------------------------------------------------------------------------------------
Materiali di Maya degli elementi: uno per (materiale, faccia singola/doppia), con le textures della scena.
------------------------------------------------------------------------------------------------------------------*/
bool ZONE_ResolveMaterials (const MA_SCENE &scene, const string &folder, const string &prefix, const string &filename, const vector <ZONE_ELEMENT*> &elements, ZONE_MATDEFS &defs)
{
	map <pair <string, bool>, int> maya_index;
	MAT_TEXTURES textures(scene, folder, prefix, filename);
	struct Slot { size_t material; int slot; };
	vector <Slot> slots;
	size_t first = defs.records.size();
	for (ZONE_ELEMENT *el : elements)
	{
		auto key = make_pair(el->material, el->double_sided);
		auto found = maya_index.find(key);
		if (found != maya_index.end())
		{
			el->mat = found->second;
			continue;
		}
		ZONE_MATERIALS_LIST l;
		memset(&l, 0, sizeof(l));
		l.Unknown1 = 4;
		l.DiffuseID = l.ShadowMapID = l.BumpSpecID = l.FurID = -1;
		MAT_NETWORK net = MAT_ReadNetwork(scene, el->material);
		if (!net.supported)
			msg(msg::TGT::FILE_CONS, msg::TYP::WARN) << filename << ": material " << (el->material.empty() ? string("(none)") : el->material) << " not supported: written without textures.";
		int type = MAT_StandardType(net);
		if (type < 0)
		{
			msg(msg::TGT::FILE_CONS, msg::TYP::WARN) << filename << ": material " << el->material << " has a reflection map without a color map. Reflection ignored.";
			net.env = MAT_SOURCE();
			type = MAT_StandardType(net);
		}
		if (!net.glow.Empty())											// SelfIlluminating: diffuse + mappa di autoilluminazione (slot 3)
		{
			if (!net.bump.Empty() || !net.env.Empty() || !net.shadow.Empty())
				msg(msg::TGT::FILE_CONS, msg::TYP::WARN) << filename << ": material " << el->material << ": self illumination with bump, reflection or shadow map (not in the game): only the glow map is used.";
			type = 0x94;
			net.bump = net.env = net.shadow = MAT_SOURCE();
		}
		for (const string &i : net.ignored)
			msg(msg::TGT::FILE_CONS, msg::TYP::WARN) << filename << ": material " << el->material << ": connection " << i << " has no equivalent in standard materials. Ignored.";
		bool transparent = net.blend == MAT_BLEND::NORMAL && !net.opacity.Empty() && !net.diffuse.Empty() && !net.glass;
		int blend = 0, ds = 0;
		if (net.glass)														// Glass: fusione additiva, la piu' usata negli originali (68 / 107)
		{
			type = 0x9C;
			blend = 2;
			net.shadow = MAT_SOURCE();
		}
		else if (net.blend == MAT_BLEND::ADD)
			blend = 2;
		else if (net.blend == MAT_BLEND::SUBTRACT)
			ds = 1;
		else if (transparent)
			blend = 3;
		else if (el->double_sided)
			blend = ds = 1;
		if (!el->double_sided && (blend || ds))
			msg(msg::TGT::FILE_CONS, msg::TYP::WARN) << filename << ": material " << el->material << " is transparent or blended: always double sided in game.";
		l.TextureMode = (uint16_t)(type | blend);
		l.DoubleSided = (uint16_t)ds;
		size_t m = defs.records.size();
		if (!net.diffuse.Empty())
		{
			textures.Request(MAT_SOURCE{net.diffuse.node, MAT_CHANNEL::COLOR}, transparent ? net.opacity : MAT_SOURCE(), 2);
			slots.push_back({m, 0});
		}
		if (!net.shadow.Empty())
		{
			textures.Request(MAT_SOURCE{net.shadow.node, MAT_CHANNEL::COLOR}, MAT_SOURCE(), 1);
			slots.push_back({m, 1});
		}
		if (!net.glow.Empty())
		{
			textures.Request(MAT_SOURCE{net.glow.node, MAT_CHANNEL::COLOR}, net.glow, 4);
			slots.push_back({m, 2});
		}
		if (!net.bump.Empty() || !net.env.Empty())
		{
			textures.Request(MAT_SOURCE{net.bump.Empty() ? net.env.node : net.bump.node, MAT_CHANNEL::COLOR},
				net.env.Empty() ? MAT_SOURCE{net.bump.node, MAT_CHANNEL::ALPHA} : net.env, 4);
			slots.push_back({m, 2});
		}
		maya_index[key] = (int)m;
		el->mat = (int)m;
		defs.records.push_back(l);
	}
	vector <int> texture_index;
	bool ok = textures.Resolve(texture_index);
	size_t base = defs.textures.size();									// Textures della scena dopo quelle gia' presenti
	defs.textures.insert(defs.textures.end(), textures.textures.begin(), textures.textures.end());
	for (size_t s = 0; s < slots.size(); s++)
	{
		ZONE_MATERIALS_LIST &r = defs.records[slots[s].material];
		int32_t *slot[4] = {&r.DiffuseID, &r.ShadowMapID, &r.BumpSpecID, &r.FurID};
		*slot[slots[s].slot] = (int32_t)(base + texture_index[s]);
	}
	(void)first;
	return ok;
}


int ZONE_MATLIST::AddTexture (const MAT_TEXTURE &texture)
{
	string key = texture.Key();
	auto it = texture_keys.find(key);
	if (it != texture_keys.end())
		return it->second;
	textures.push_back(texture);
	return texture_keys[key] = (int)textures.size() - 1;
}


int ZONE_MATLIST::AddRecord (ZONE_MATERIALS_LIST record, const vector <MAT_TEXTURE> &source)
{
	for (int32_t *s : {&record.DiffuseID, &record.ShadowMapID, &record.BumpSpecID, &record.FurID})
		if (*s >= 0 && (size_t)*s < source.size())
			*s = AddTexture(source[*s]);
	string key(reinterpret_cast<const char*>(&record), sizeof(record));
	auto it = material_keys.find(key);
	if (it != material_keys.end())
		return it->second;
	materials.push_back(record);
	return material_keys[key] = (int)materials.size() - 1;
}


int ZONE_MATLIST::Add (const ZONE_MATDEFS &defs, int index)
{
	if (index < 0 || (size_t)index >= defs.records.size())
		return 0;
	return AddRecord(defs.records[index], defs.textures);
}


void ZONE_MATLIST::Write (vector <char> &out) const
{
	out.clear();
	ZONE_MATERIALS_HEADER mh;
	mh.nMaterials = (uint32_t)materials.size();
	mh.Unknown1 = 0;
	mh.nTextures = (uint32_t)textures.size();
	mh.Unknown2 = 0;
	Append(out, mh);
	for (const ZONE_MATERIALS_LIST &l : materials)
		Append(out, l);
	for (const MAT_TEXTURE &t : textures)
	{
		ZONE_TEXTURE_LIST tl;
		tl.DXT = t.format;
		tl.ColourBumpShadow = t.type;
		tl.Unknown1 = 1;
		tl.Unknown2 = 30;
		tl.Mips = t.mips;
		tl.Xsize = t.width;
		tl.Ysize = t.height;
		tl.RAWsize = (uint32_t)t.raw.size();
		tl.Unknown3 = tl.Unknown4 = 0;
		Append(out, tl);
	}
	for (const MAT_TEXTURE &t : textures)
		out.insert(out.end(), t.raw.begin(), t.raw.end());
}


/*------------------------------------------------------------------------------------------------------------------
Blocco della geometria PC di una stanza o di una mesh degli oggetti.
------------------------------------------------------------------------------------------------------------------*/
// Triangoli non degeneri di uno strip (indici consecutivi di cui due uguali non disegnano nulla)
static size_t StripTriangles (const uint16_t *s, size_t n)
{
	size_t count = 0;
	for (size_t i = 0; i + 2 < n; i++)
		count += s[i] != s[i + 1] && s[i + 1] != s[i + 2] && s[i] != s[i + 2];
	return count;
}


bool ZONE_BuildBlock (const vector <ZONE_ELEMENT> &elements, const vector <int> &materials, const string &name, vector <char> &block, float box[6])
{
	vector <char> vertices, strip, els;
	uint32_t nV = 0, nI = 0, nE = 0;
	size_t element_triangles = 0;									// Somma dei triangoli dei singoli elementi (controllo dell'unione fatta dal gioco)
	for (int x = 0; x < 3; x++)
	{
		box[x] = 1e30f;
		box[3 + x] = -1e30f;
	}
	for (size_t i = 0; i < elements.size(); i++)
	{
		const ZONE_ELEMENT &el = elements[i];
		uint32_t first = nV;
		if (nV + el.vertices.size() > 65536)
		{
			msg(msg::TGT::FILE_CONS, msg::TYP::ERR) << name << " has more than 65536 vertices.";
			return false;
		}
		float bmin[3] = {1e30f, 1e30f, 1e30f}, bmax[3] = {-1e30f, -1e30f, -1e30f};
		for (ZONE_VERTEX v : el.vertices)
		{
			double l = sqrt(v.n[0] * v.n[0] + v.n[1] * v.n[1] + v.n[2] * v.n[2]);
			double n[3] = {l > 0 ? v.n[0] / l : 0, l > 0 ? v.n[1] / l : 0, l > 0 ? v.n[2] / l : 1};
			for (double *t : {v.tg, v.bn})							// Ortogonali alla normale
			{
				double d = t[0] * n[0] + t[1] * n[1] + t[2] * n[2];
				for (int x = 0; x < 3; x++)
					t[x] -= n[x] * d;
				double tl = sqrt(t[0] * t[0] + t[1] * t[1] + t[2] * t[2]);
				for (int x = 0; x < 3; x++)
					t[x] = tl > 0 ? t[x] / tl : 0;
			}
			ZONE_MESH_VERTEX o;
			o.X = v.p[0];	o.Y = v.p[1];	o.Z = v.p[2];
			o.U1 = v.uv1[0];	o.V1 = v.uv1[1];
			o.U2 = v.uv2[0];	o.V2 = v.uv2[1];
			uint8_t b[3];
			Encode(v.n, b);		o.Xn = b[0];	o.Yn = b[1];	o.Zn = b[2];
			Encode(v.tg, b);	o.Xtg = b[0];	o.Ytg = b[1];	o.Ztg = b[2];
			Encode(v.bn, b);	o.Xbn = b[0];	o.Ybn = b[1];	o.Zbn = b[2];
			o.VC_red = v.col[0];	o.VC_green = v.col[1];	o.VC_blue = v.col[2];
			Append(vertices, o);
			for (int x = 0; x < 3; x++)
			{
				bmin[x] = min(bmin[x], v.p[x]);
				bmax[x] = max(bmax[x], v.p[x]);
			}
		}
		for (int x = 0; x < 3; x++)
		{
			box[x] = min(box[x], bmin[x]);
			box[3 + x] = max(box[3 + x], bmax[x]);
		}
		nV += (uint32_t)el.vertices.size();
		vector <unsigned int> tris = el.tris, s;
		for (unsigned int &t : tris)
			t += first;
		if (!MA_StripTriangles(tris, s))
		{
			msg(msg::TGT::FILE_CONS, msg::TYP::ERR) << "Triangle strip of a mesh of " << name << " failed.";
			return false;
		}
		if (s.size() % 2)											// Lunghezza pari: offset pari per l'elemento successivo
			s.push_back(s.back());
		// Il gioco unisce in una sola chiamata gli elementi adiacenti con gli stessi stati (SYS_DRAW_BATCH::Merge, TRAOD_P4.exe): come negli
		// originali ogni strip comincia con il primo indice ripetuto e finisce con l'ultimo ripetuto, cosi' il giunto tra due elementi ha solo
		// triangoli degeneri (senza, triangoli tra vertici lontani nel mezzo della stanza). Due indici in testa: la parita' dei triangoli resta
		if (!s.empty())
		{
			s.insert(s.begin(), 2, s.front());
			s.push_back(s.back());
			s.push_back(s.back());
		}
		{
			vector <uint16_t> check(s.begin(), s.end());
			element_triangles += StripTriangles(check.data(), check.size());
		}
		ZONE_MESH_ELEMENT e;
		e.nElement_Triangles = (uint32_t)s.size() - 2;
		e.nElement_Indices = (uint32_t)s.size();
		e.Offset = nI;
		e.Material_Ref = materials[i];
		e.Unknown1 = 0xFFFFFFFF;
		e.Vbuffer_min = first;
		e.Vbuffer_max = nV - 1;
		e.Draw_mode = 5;
		e.BB_Xmin = bmin[0];	e.BB_Ymin = bmin[1];	e.BB_Zmin = bmin[2];	e.Unknown2 = 0;
		e.BB_Xmax = bmax[0];	e.BB_Ymax = bmax[1];	e.BB_Zmax = bmax[2];	e.Unknown3 = 0;
		Append(els, e);
		for (unsigned int i2 : s)
			Append(strip, (uint16_t)i2);
		nI += (uint32_t)s.size();
		nE++;
	}
	{
		// Il gioco disegna in una sola chiamata gli elementi adiacenti con gli stessi stati: tutti gli strip di fila devono dare gli stessi
		// triangoli dei singoli elementi (nessun triangolo nel giunto)
		vector <uint16_t> all(strip.size() / 2);
		if (!all.empty())
			memcpy(all.data(), strip.data(), strip.size());
		size_t merged = StripTriangles(all.data(), all.size());
		if (merged != element_triangles)
			msg(msg::TGT::FILE_CONS, msg::TYP::ERR) << name << ": the elements joined in one strip have " << merged << " triangles instead of " << element_triangles << ".";
	}
	uint32_t h[13] = {0, 4, 0, nV, 0, nI, 0, nE, 0, 0, 0, 0, 0};
	h[0] = (uint32_t)(52 + vertices.size() + strip.size() + els.size());
	block.clear();
	for (uint32_t x : h)
		Append(block, x);
	block.insert(block.end(), vertices.begin(), vertices.end());
	block.insert(block.end(), strip.begin(), strip.end());
	block.insert(block.end(), els.begin(), els.end());
	if (box[0] > box[3])
		for (int x = 0; x < 6; x++)
			box[x] = 0;
	return true;
}


void ZONE_EmptyBlock (vector <char> &block)
{
	uint32_t h[13] = {52, 4, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0};
	block.clear();
	for (uint32_t x : h)
		Append(block, x);
}


int ZONE_FromScene (const string &filename, const vector <char> &orig_materials, const vector <char> &orig_meshes, const vector <bool> &orig_slots, ZONE_SCENE_RESULT &out)
{
	string zone = filename.substr(filename.find('.') + 1);
	string scene_path, group_unused;
	MA_SCENE scene, room_scene;
	if (!ZONE_Link(zone, scene_path, group_unused))								// Zona non associata nel PRJ: dati del file originale
		return 0;
	if (!ZONE_LoadScene(zone, scene, scene_path) || !room_scene.Load(TRAODLI_IO.folder_level + "Rooms\\" + TRAODLI_IO.level + ".MA"))
	{
		msg(msg::TGT::FILE_CONS, msg::TYP::ERR) << filename << ": cannot read the scene of the zone (" << scene_path << ") or the Rooms scene.";
		return -1;
	}
	string folder = scene_path.substr(0, scene_path.find_last_of('\\') + 1) + zone + "_Textures\\";

	// Stanze della zona: stanze della scena Rooms con un gruppo omonimo nella scena della zona
	struct Room { uint32_t id; double origin[3]; float bmin[3], bmax[3]; string group; };
	vector <Room> list;
	for (const MA_NODE &rn : room_scene.nodes)
	{
		if (!RMX_IsRoom(room_scene, rn))
			continue;
		string label = RMX_RoomLabel(rn), room_name = label.substr(0, label.find(" ("));
		float pos[3], bmin[3], bmax[3];
		if (!RMX_RoomBox(room_scene, rn, bmin, bmax, pos))
			return -1;
		for (const MA_NODE &n : scene.nodes)
			if (n.type == "transform" && !n.Has("objectSlot") && (n.name == room_name || (n.name.size() > room_name.size() + 1
				&& n.name.compare(n.name.size() - room_name.size() - 1, string::npos, "_" + room_name) == 0)))
			{
				Room r;
				r.id = AOD_NodeHash(label);
				for (int x = 0; x < 3; x++)
				{
					r.origin[x] = pos[x];
					r.bmin[x] = bmin[x];
					r.bmax[x] = bmax[x];
				}
				r.group = n.name;
				list.push_back(r);
				break;
			}
	}
	sort(list.begin(), list.end(), [&](const Room &a, const Room &b)			// Ordine della scena della zona
	{
		size_t x = 0, y = 0;
		for (size_t i = 0; i < scene.nodes.size(); i++)
		{
			if (scene.nodes[i].name == a.group) x = i;
			if (scene.nodes[i].name == b.group) y = i;
		}
		return x < y;
	});

	// Elementi di ogni stanza (mesh sotto il gruppo, ordine della scena)
	vector <vector <ZONE_ELEMENT>> room_elements(list.size());
	bool ok = true;
	unsigned int outside = 0, far_outside = 0;
	for (size_t r = 0; r < list.size(); r++)
	{
		for (const MA_NODE &n : scene.nodes)
		{
			if (n.type != "transform" || !ZONE_Inside(scene, n, list[r].group) || !ZONE_MeshShape(scene, n.name))
				continue;
			ZONE_ELEMENT el;
			if (!ZONE_ReadMesh(scene, n, ZONE_World(scene, n.name), list[r].origin, el))
			{
				msg(msg::TGT::FILE_CONS, msg::TYP::ERR) << filename << ": error reading mesh " << n.name << ".";
				ok = false;
				continue;
			}
			if (el.tris.empty())
				continue;
			float out = 0;													// Distanza massima dei vertici dal box della stanza
			for (const ZONE_VERTEX &v : el.vertices)
				for (int x = 0; x < 3; x++)
				{
					double w = v.p[x] + list[r].origin[x];
					out = (float)max((double)out, max(list[r].bmin[x] - w, w - list[r].bmax[x]));
				}
			if (out > 1)													// Il gioco assegna i punti alle stanze con i box
			{
				msg(msg::TGT::FILE, msg::TYP::LOG) << filename << ": " << n.name << " goes " << out << " units outside the bounding box of its room.";
				outside++;
				far_outside += out > 1000;
			}
			room_elements[r].push_back(el);
		}
	}
	if (!ok)
		return -1;
	if (outside)															// Negli originali: le cupole del cielo (decine di migliaia di unita') e poche altre mesh
		msg(msg::TGT::FILE_CONS, msg::TYP::LOG) << filename << ": " << outside << " room meshes go outside the bounding box of their room (" << far_outside
			<< " by more than 1000 units, e.g. sky domes; list in the log file).";

	// Materiali delle stanze
	ZONE_MATDEFS room_defs;
	vector <ZONE_ELEMENT*> all;
	for (vector <ZONE_ELEMENT> &elements : room_elements)
		for (ZONE_ELEMENT &el : elements)
			all.push_back(&el);
	if (!ZONE_ResolveMaterials(scene, folder, TRAODLI_IO.level + "_" + zone + "_", filename, all, room_defs))
		ok = false;
	ZONE_MATLIST materials;
	vector <vector <int>> room_materials(list.size());
	for (size_t r = 0; r < list.size(); r++)
		for (ZONE_ELEMENT &el : room_elements[r])
			room_materials[r].push_back(materials.Add(room_defs, el.mat));

	// Oggetti: dalle scene del livello, altrimenti la geometria PC originale con i materiali originali rimappati
	ZONE_OBJECTS objects;
	int built = ZONE_BuildObjects(filename, zone, scene, orig_slots, materials, objects);
	if (built < 0)
		return -1;
	vector <char> object_blocks;
	if (built == 0 && orig_meshes.empty())										// Zona costruita da zero (nessun file originale): senza oggetti
	{
		Append(object_blocks, (uint32_t)0);
		out.objects = true;
		out.slots.clear();
		out.infos.clear();
		out.collisions.clear();
	}
	else if (built == 0)
	{
		OriginalMaterials original;
		if (!ParseMaterials(orig_materials, original))
		{
			msg(msg::TGT::FILE_CONS, msg::TYP::ERR) << filename << ": cannot read the original materials.";
			return -1;
		}
		size_t o = 0;
		uint32_t count = 0, size = 0;
		memcpy(&count, &orig_meshes[o], 4);
		o += 4;
		for (uint32_t r = 0; r < count; r++)
		{
			memcpy(&size, &orig_meshes[o + 4], 4);
			o += 4 + (size_t)size;
		}
		object_blocks.assign(orig_meshes.begin() + o, orig_meshes.end());
		map <int32_t, int> object_material;
		memcpy(&count, &object_blocks[0], 4);
		size_t q = 4;
		for (uint32_t i = 0; i < count; i++)
		{
			uint32_t h[13];
			memcpy(h, &object_blocks[q], sizeof(h));
			size_t elements = q + 52 + 40 * (size_t)h[3] + 2 * (size_t)h[5];
			for (uint32_t e = 0; e < h[7]; e++)
			{
				int32_t ref;
				memcpy(&ref, &object_blocks[elements + 64 * e + 12], 4);
				if (!object_material.count(ref) && ref >= 0 && (size_t)ref < original.materials.size())
					object_material[ref] = materials.AddRecord(original.materials[ref], original.textures);
				int32_t mapped = object_material.count(ref) ? object_material[ref] : ref;
				memcpy(&object_blocks[elements + 64 * e + 12], &mapped, 4);
			}
			q += h[0];
		}
	}
	else
	{
		Append(object_blocks, (uint32_t)objects.blocks.size());
		for (const vector <char> &b : objects.blocks)
			object_blocks.insert(object_blocks.end(), b.begin(), b.end());
		out.objects = true;
		out.slots.swap(objects.slots);
		out.infos.swap(objects.infos);
		out.collisions.swap(objects.collisions);
	}

	// Sezione materiali e textures
	materials.Write(out.materials);

	// Geometria PC: stanze da Maya, poi gli oggetti
	out.meshes.clear();
	out.rooms.clear();
	Append(out.meshes, (uint32_t)list.size());
	for (size_t r = 0; r < list.size(); r++)
	{
		vector <char> block;
		float box[6];
		if (!ZONE_BuildBlock(room_elements[r], room_materials[r], filename + ": room " + list[r].group, block, box))
			return -1;
		Append(out.meshes, list[r].id);
		out.meshes.insert(out.meshes.end(), block.begin(), block.end());
		out.rooms.push_back(list[r].id);
	}
	out.meshes.insert(out.meshes.end(), object_blocks.begin(), object_blocks.end());

	// Fakes: righe "fake" del progetto di questa zona (posizione, scala, indice, slot): la mesh e' quella dello slot, scritta con gli oggetti (ZONE_BuildObjects)
	out.fakes.clear();
	if (const PRJ_PROJECT *prj = PRJ_Level(TRAODLI_IO.folder_level, TRAODLI_IO.level))
		for (const PRJ_FAKE &fk : prj->fakes)
		{
			if (fk.zone != atoi(zone.c_str() + 1))
				continue;
			if (fk.slot < 0 || fk.slot >= (int)out.slots.size() || out.slots[fk.slot].size() < 32)
			{
				msg(msg::TGT::FILE_CONS, msg::TYP::WARN) << filename << ": fake " << fk.index << " uses slot " << fk.slot << ", which has no mesh in the project. Skipped.";
				continue;
			}
			ZONE_FAKES_ELEMENT f;
			memset(&f, 0, sizeof(f));
			f.Xpos = fk.pos[0];	f.Ypos = fk.pos[1];	f.Zpos = fk.pos[2];
			f.Wpos = 1;
			f.Xscal = fk.scale[0];	f.Yscal = fk.scale[1];	f.Zscal = fk.scale[2];
			f.Unknown1 = (uint32_t)fk.index;
			f.Unknown4 = AOD_NodeHash(fk.hash.empty() ? "fake_" + to_string(fk.index) : fk.hash);
			f.Unknown5 = 10;													// NodeType
			f.Static_FollowCam = fk.follow ? 8 : 4;								// NodeFlags: il gioco legge solo il bit 8
			f.Fake_List_Index = (uint16_t)fk.slot;
			// Bounding box nel mondo: quello dello slot (inizio della lista di comandi: minimo e massimo con W) per scala e posizione (non letto dal gioco PC)
			float box[8];
			memcpy(box, out.slots[fk.slot].data(), sizeof(box));
			float lo[3], hi[3];
			for (int x = 0; x < 3; x++)
			{
				float a = box[x] * fk.scale[x] + fk.pos[x], b = box[4 + x] * fk.scale[x] + fk.pos[x];
				lo[x] = min(a, b);
				hi[x] = max(a, b);
			}
			f.BB_Xmin = lo[0];	f.BB_Ymin = lo[1];	f.BB_Zmin = lo[2];
			f.BB_Xmax = hi[0];	f.BB_Ymax = hi[1];	f.BB_Zmax = hi[2];
			out.fakes.push_back(f);
		}

	msg(msg::TGT::FILE_CONS, msg::TYP::LOG) << filename << ": " << list.size() << " rooms, " << (built > 0 ? to_string(out.infos.size()) + " object meshes, " : string())
		<< materials.Materials() << " materials / " << materials.Textures() << " textures and " << out.fakes.size() << " fakes rebuilt from " << scene_path << ".";
	return ok ? 1 : -1;
}
