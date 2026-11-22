#include "stdafx.h"
#include <set>
#include <array>
#include <functional>
#include "Classes.h"
#include "Misc_Functions.h"
#include "AOD_HashNames.h"
#include "MA/MA_Scene.h"
#include "TRAOD/MAT/MAT_Functions.h"
#include "TRAOD/CHR/CHR_Functions.h"
#include "TRAOD/CLN/CLN_Struct.h"
#include "TRAOD/CLN/CLN_Functions.h"
#include "TRAOD/ZONE/ZONE_Struct.h"
#include "TRAOD/ZONE/ZONE_Functions.h"
#include "TRAOD/ZONE/ZONE_Scene.h"
#include "TRAOD/PRJ/PRJ_Project.h"


/*==================================================================================================================
	ZONE - OGGETTI (SLOT) DALLE SCENE DI MAYA

	Ogni slot e' un oggetto composto: una gerarchia di nodi (traslazione + rotazione XYZ relative al padre) con le mesh
	(ZONE_OBJECT_INFO + geometria PC), le collisioni (CLN) e le mesh senza geometria PC. Le scene delle zone contengono le
	istanze degli slot (gruppi radice con objectSlot: _OBJ_ e _OBJECT_ di RMX, _FAKE_, _ITEM_), ognuna con una copia della
	gerarchia: lo slot viene letto dalla prima istanza nella scena (le altre sono solo controllate). Gli slot sono numerati
	per livello (RMX e Fakes li indicano per numero in tutte le zone) e TRAODLE esporta ogni istanza in una sola zona:
	registro di livello, ogni zona scrive i suoi slot non vuoti nel file estratto piu' quelli della sua scena, presi dalla
	sua scena oppure da quella di un'altra zona (stessa struttura, geometria e info negli originali; differiscono solo i
	vertex color - illuminazione della zona - di 156 mesh e la faccia doppia di alcuni materiali).
	Mesh (attributi scritti da TRAODLE su elementi, collisioni e gruppi _EMPTY): meshIndex (gli elementi con lo stesso
	indice sotto lo stesso nodo formano una mesh; senza, ogni mesh di Maya e' una mesh), meshHash (Hash), slotMesh
	(posizione nella lista di comandi: il gioco accede alle mesh dello slot per posizione, mapGetMeshLocalTrans, e
	mapMeshGetNumNodes legge il loro numero), collisionMesh e collisionHash (meshIndex e Hash della collisione legata -> CollisionIndex),
	meshFlags, aliasHash (con ZONE_MESHFLAG_ALIAS, mapFindAliasMesh; altrimenti 1), nBroken, meshBox (mesh senza
	geometria PC, solo PS2: box delle info).
	Collisioni: mesh nel layer *_Objects_Collisions (o meshFlags con il bit 0), triangoli nello spazio del nodo con
	l'attributo del materiale della faccia (ColMat_<nome>, CLN_GetAttributeFromMaterial), ordinati per attributo, TLIST
	con un gruppo per attributo (come in tutti i 1629 originali); triangoli degeneri scartati.
	Scritto: info con bounding box dei vertici (copie: della mesh base; collisioni: dei triangoli), BaseIndex delle copie
	(mesh con lo stesso blocco PC di una mesh gia' scritta: il renderer PC disegna la mesh base, SYS_DRAW_CRP::AddMesh),
	pPCData/ZoneHash 0 (sovrascritto da mapPlatformBindZoneData), pad 0. Lista di comandi: bounding box dello slot =
	unione dei box delle info trasformati (11383 / 11383 originali), W del minimo = 1 se lo slot ha collisioni, W del
	massimo = collisioni << 16 | mesh; nodi in profondita' con mesh e figli ordinati per slotMesh (l'ordine originale),
	-4 solo per i nodi con .t / .r (gli altri sono nodi senza trasformazione). Le mesh fuori da ogni slot (Items
	_ITEM_MESH_) sono scritte dopo quelle degli slot.
==================================================================================================================*/


namespace {

struct ObjMesh {
	enum Kind { VISIBLE, COLLISION, EMPTY } kind = VISIBLE;
	string name;
	int key = -1;									// meshIndex (-1 = nessuno)
	int order = 0;									// slotMesh (o ordine della scena dopo quelle con slotMesh)
	int collision_key = -1;							// collisionMesh
	uint32_t collision_hash = 0;					// collisionHash (0 = non indicato)
	int node = 0;									// Nodo dello slot
	uint32_t hash = 0, flags = 0, alias = 1, broken = 0;
	vector <ZONE_ELEMENT> elements;					// VISIBLE (el.mat: materiali della zona di origine)
	vector <CLN_TRIANGLE> tris;						// COLLISION
	float box[6] = {0, 0, 0, 0, 0, 0};				// EMPTY: box delle info; COLLISION: box dei triangoli
};


struct SlotNode {
	int parent = -1;
	bool has_transform = false;
	float t[3] = {0, 0, 0}, r[3] = {0, 0, 0};
};


struct SlotDef {
	string root;
	vector <SlotNode> nodes;
	vector <ObjMesh> meshes;
};


struct ZoneDefs {									// Oggetti della scena di una zona
	bool loaded = false, objects = false;
	ZONE_MATDEFS defs;
	map <int, SlotDef> slots;
	vector <ObjMesh> orphans;						// Mesh fuori da ogni slot
	map <int, uint32_t> key_hash;					// meshIndex -> Hash (collisioni legate scritte da un'altra scena)
};


map <string, ZoneDefs> registry;					// Cartella del livello + zona -> oggetti della sua scena


template <class T> void Append (vector <char> &d, const T &value)
{
	d.insert(d.end(), reinterpret_cast<const char*>(&value), reinterpret_cast<const char*>(&value) + sizeof(T));
}


// Collisione: triangoli della mesh nello spazio w con l'attributo del materiale di ogni faccia
bool ReadCollision (const MA_SCENE &scene, const MA_NODE &transform, const ZONE_M44 &w, vector <CLN_TRIANGLE> &out, unsigned int &degenerate)
{
	const MA_NODE *shape = ZONE_MeshShape(scene, transform.name);
	if (!shape)
		return false;
	vector <float> vt = shape->Array("vt"), ed = shape->Array("ed");
	vector <string> fc = shape->Tokens("fc");
	unsigned int nV = vt.size() / 3;
	vector <vector <unsigned int>> faces;
	for (size_t i = 0; i < fc.size();)
	{
		if (fc[i] != "f" || i + 1 >= fc.size())
		{
			i++;
			continue;
		}
		int count = atoi(fc[i + 1].c_str());
		vector <unsigned int> poly;
		for (int k = 0; k < count && i + 2 + k < fc.size(); k++)
		{
			int e = atoi(fc[i + 2 + k].c_str());
			unsigned int edge = e >= 0 ? e : -e - 1;
			if (3 * edge + 1 >= ed.size())
				return false;
			poly.push_back((unsigned int)(e >= 0 ? ed[3 * edge] : ed[3 * edge + 1]));
		}
		faces.push_back(poly);
		i += 2 + count;
	}

	// Materiale di ogni faccia: shadingEngine della shape intera o dei gruppi di componenti (.iog.og[k] + .iog[0].og[k].gcl)
	auto Shader = [&](const string &sg)
	{
		for (size_t i : scene.ConnectionsTo(sg))
			if (scene.connections[i].second == sg + ".ss")
				return ZONE_NodeOf(scene.connections[i].first);
		return sg;
	};
	vector <string> face_material(faces.size());
	for (size_t i : scene.ConnectionsFrom(shape->name))
	{
		const pair <string, string> &c = scene.connections[i];
		if (c.second.size() < 4 || c.second.compare(c.second.size() - 4, 4, ".dsm") != 0)
			continue;
		string material = Shader(ZONE_NodeOf(c.second));
		size_t og = c.first.find(".og[");
		if (og == string::npos)
		{
			for (string &m : face_material)
				m = material;
			continue;
		}
		int group = atoi(c.first.c_str() + og + 4);
		auto it = shape->attr.find("iog[0].og[" + to_string(group) + "].gcl");
		if (it == shape->attr.end())
			continue;
		for (const string &component : it->second)
		{
			if (component.compare(0, 2, "f[") != 0)
				continue;
			unsigned int a = (unsigned int)atoi(component.c_str() + 2), b = a;
			size_t colon = component.find(':');
			if (colon != string::npos)
				b = (unsigned int)atoi(component.c_str() + colon + 1);
			for (unsigned int f = a; f <= b && f < faces.size(); f++)
				face_material[f] = material;
		}
	}

	map <string, uint32_t> attributes;
	for (size_t f = 0; f < faces.size(); f++)
	{
		auto it = attributes.find(face_material[f]);
		if (it == attributes.end())
			it = attributes.emplace(face_material[f], CLN_GetAttributeFromMaterial(toUpper(face_material[f]))).first;
		const vector <unsigned int> &poly = faces[f];
		for (size_t k = 1; k + 1 < poly.size(); k++)
		{
			float p[3][3];
			unsigned int v[3] = {poly[0], poly[k], poly[k + 1]};
			for (int j = 0; j < 3; j++)
			{
				if (v[j] >= nV)
					return false;
				for (int x = 0; x < 3; x++)
					p[j][x] = (float)(vt[3 * v[j]] * w.m[x] + vt[3 * v[j] + 1] * w.m[4 + x] + vt[3 * v[j] + 2] * w.m[8 + x] + w.m[12 + x]);
			}
			if (CLN_IsDegenerate(p[0], p[1], p[2]))
			{
				degenerate++;
				continue;
			}
			double e1[3], e2[3];
			for (int x = 0; x < 3; x++)
			{
				e1[x] = p[1][x] - p[0][x];
				e2[x] = p[2][x] - p[0][x];
			}
			double n[3] = {e1[1] * e2[2] - e1[2] * e2[1], e1[2] * e2[0] - e1[0] * e2[2], e1[0] * e2[1] - e1[1] * e2[0]};
			double l = sqrt(n[0] * n[0] + n[1] * n[1] + n[2] * n[2]);
			for (double &x : n)
				x /= l;
			CLN_TRIANGLE t;
			t.vecX = (float)n[0];	t.vecY = (float)n[1];	t.vecZ = (float)n[2];
			t.ConstValue = (float)((-n[0] * p[0][0] - n[1] * p[0][1] - n[2] * p[0][2]) / 1024);
			double ax = fabs(n[0]), ay = fabs(n[1]), az = fabs(n[2]);
			int a, b;														// Coordinate salvate (l'asse mancante e' quello della normale maggiore)
			if (ax >= ay && ax >= az)	{ t.MissingAxis = 1; a = 1; b = 2; }
			else if (ay >= az)			{ t.MissingAxis = 2; a = 0; b = 2; }
			else						{ t.MissingAxis = 3; a = 0; b = 1; }
			t.v1a = p[0][a] / 1024;	t.v2a = p[1][a] / 1024;	t.v3a = p[2][a] / 1024;
			t.v1b = p[0][b] / 1024;	t.v2b = p[1][b] / 1024;	t.v3b = p[2][b] / 1024;
			t.attribute = it->second;
			out.push_back(t);
		}
	}
	return true;
}


// Attributi della mesh dal nodo di Maya (TRAODLE) o predefiniti
void MeshAttributes (const MA_NODE &n, ObjMesh &mesh, int sequence)
{
	mesh.name = n.name;
	mesh.key = n.Has("meshIndex") ? n.Int("meshIndex") : -1;
	mesh.order = n.Has("slotMesh") ? n.Int("slotMesh") : 1000000 + sequence;
	mesh.collision_key = n.Has("collisionMesh") ? n.Int("collisionMesh") : -1;
	mesh.collision_hash = n.Has("collisionHash") ? AOD_LabelHash(n.Str("collisionHash"), true) : 0;
	mesh.hash = n.Has("meshHash") ? AOD_LabelHash(n.Str("meshHash"), true) : AOD_Hash(n.name, true);
	mesh.flags = (uint32_t)n.Int("meshFlags", 0);
	if (mesh.kind == ObjMesh::COLLISION)
		mesh.flags |= ZONE_MESHFLAG_COLLISION;
	else
		mesh.flags &= ~(uint32_t)ZONE_MESHFLAG_COLLISION;
	mesh.alias = 1;
	if ((mesh.flags & ZONE_MESHFLAG_ALIAS) && n.Has("aliasHash"))
	{
		string alias = n.Str("aliasHash");
		bool hex = alias.size() == 8 && alias.find_first_not_of("0123456789abcdefABCDEF") == string::npos;
		mesh.alias = hex ? (uint32_t)strtoul(alias.c_str(), nullptr, 16) : AOD_Hash(alias, true);
	}
	mesh.broken = (uint32_t)n.Int("nBroken", 0);
	if (mesh.kind == ObjMesh::EMPTY)
	{
		vector <float> box = n.Floats("meshBox");
		for (size_t x = 0; x < 6 && x < box.size(); x++)
			mesh.box[x] = box[x];
	}
}


// Slot dall'istanza con gruppo radice root: nodi (gruppi senza mesh) e mesh nello spazio del loro nodo
bool ReadSlot (const MA_SCENE &scene, const MA_NODE &root, const vector <const MA_NODE*> &members, const set <string> &collision_meshes, const string &filename, SlotDef &def)
{
	def.root = root.name;
	def.nodes.assign(1, SlotNode());
	map <string, int> node_of;
	node_of[root.name] = 0;
	auto Owner = [&](const MA_NODE &n)
	{
		for (const MA_NODE *p = scene.Find(n.parent); p; p = p->parent.empty() ? nullptr : scene.Find(p->parent))
		{
			auto it = node_of.find(p->name);
			if (it != node_of.end())
				return it->second;
		}
		return 0;
	};
	vector <string> node_names(1, root.name);
	map <pair <int, int>, int> mesh_of;											// (nodo, meshIndex) -> mesh
	bool ok = true;
	unsigned int degenerate = 0;
	for (const MA_NODE *n : members)
	{
		const MA_NODE *shape = ZONE_MeshShape(scene, n->name);
		if (!shape && !n->Has("meshBox"))										// Nodo della gerarchia
		{
			SlotNode node;
			node.parent = Owner(*n);
			node.has_transform = n->Has("t") || n->Has("r");
			n->Vec3("t", node.t[0], node.t[1], node.t[2]);
			n->Vec3("r", node.r[0], node.r[1], node.r[2]);
			float s[3] = {1, 1, 1};
			if (n->Vec3("s", s[0], s[1], s[2]) && (s[0] != 1 || s[1] != 1 || s[2] != 1))
				msg(msg::TGT::FILE_CONS, msg::TYP::WARN) << filename << ": " << n->name << " is scaled: object nodes have only translation and rotation, scale ignored (freeze it in Maya).";
			node_of[n->name] = (int)def.nodes.size();
			node_names.push_back(n->name);
			def.nodes.push_back(node);
			continue;
		}
		int owner = Owner(*n);
		ObjMesh::Kind kind = !shape ? ObjMesh::EMPTY : (collision_meshes.count(n->name) || (n->Int("meshFlags", 0) & ZONE_MESHFLAG_COLLISION)) ? ObjMesh::COLLISION : ObjMesh::VISIBLE;
		int key = n->Has("meshIndex") ? n->Int("meshIndex") : -1 - (int)def.meshes.size();
		auto it = mesh_of.find(make_pair(owner, key));
		if (it == mesh_of.end())
		{
			ObjMesh mesh;
			mesh.kind = kind;
			mesh.node = owner;
			MeshAttributes(*n, mesh, (int)def.meshes.size());
			it = mesh_of.emplace(make_pair(owner, key), (int)def.meshes.size()).first;
			def.meshes.push_back(mesh);
		}
		ObjMesh &mesh = def.meshes[it->second];
		ZONE_M44 w = ZONE_Relative(scene, n->name, root.name.empty() ? n->parent : node_names[owner]);	// Fuori dagli slot: spazio del gruppo
		if (mesh.kind == ObjMesh::VISIBLE && kind == ObjMesh::VISIBLE)
		{
			ZONE_ELEMENT el;
			double origin[3] = {0, 0, 0};
			if (!ZONE_ReadMesh(scene, *n, w, origin, el))
			{
				msg(msg::TGT::FILE_CONS, msg::TYP::ERR) << filename << ": error reading mesh " << n->name << ".";
				ok = false;
			}
			else if (!el.tris.empty())
				mesh.elements.push_back(el);
		}
		else if (mesh.kind == ObjMesh::COLLISION && kind == ObjMesh::COLLISION)
		{
			if (!ReadCollision(scene, *n, w, mesh.tris, degenerate))
			{
				msg(msg::TGT::FILE_CONS, msg::TYP::ERR) << filename << ": error reading collision mesh " << n->name << ".";
				ok = false;
			}
		}
		else if (kind != ObjMesh::EMPTY)
			msg(msg::TGT::FILE_CONS, msg::TYP::WARN) << filename << ": " << n->name << " has the meshIndex of a mesh of another type. Ignored.";
	}
	for (ObjMesh &mesh : def.meshes)
		if (mesh.kind == ObjMesh::COLLISION)
		{
			stable_sort(mesh.tris.begin(), mesh.tris.end(), [](const CLN_TRIANGLE &a, const CLN_TRIANGLE &b) { return a.attribute < b.attribute; });
			if (mesh.tris.size() > 65535)
			{
				msg(msg::TGT::FILE_CONS, msg::TYP::ERR) << filename << ": collision " << mesh.name << " has more than 65535 triangles.";
				ok = false;
			}
		}
	if (degenerate)
		msg(msg::TGT::FILE, msg::TYP::LOG) << filename << ": " << root.name << ": " << degenerate << " degenerate collision triangles not exported.";
	return ok;
}


// Firma di un'istanza per il controllo delle copie dello stesso slot nella scena: numero di nodi, mesh e vertici
string SlotSignature (const SlotDef &def)
{
	size_t vertices = 0, tris = 0;
	for (const ObjMesh &m : def.meshes)
	{
		for (const ZONE_ELEMENT &el : m.elements)
			vertices += el.vertices.size();
		tris += m.tris.size();
	}
	return to_string(def.meshes.size()) + " meshes, " + to_string(vertices) + " vertices, " + to_string(tris) + " collision triangles";
}


// Oggetti della scena di una zona: slot (prima istanza di ognuno) e mesh fuori dagli slot
bool ReadZone (const MA_SCENE &scene, const string &zone, const string &filename, ZoneDefs &z)
{
	z.loaded = true;
	set <string> collision_meshes;
	for (const pair <string, string> &c : scene.connections)
	{
		string layer = ZONE_NodeOf(c.first);
		if (c.first.size() > 3 && c.first.compare(c.first.size() - 3, 3, ".di") == 0 && layer.size() >= 18
			&& ZONE_IsObjectCollisionLayer(layer))
			collision_meshes.insert(ZONE_NodeOf(c.second));
	}
	// Slot di un gruppo: i gruppi della libreria (<LIVELLO>_Z<nn>_OBJECT_<slot>[_<nome>], un gruppo per slot) non hanno attributi, lo slot e' nella
	// riga "slot" del progetto (anche se il gruppo e' stato rinominato) o, per i gruppi delle altre zone che il progetto non elenca, nel nome;
	// gli Items e i Fakes hanno l'attributo objectSlot
	map <string, int> project_slots;
	if (const PRJ_PROJECT *prj = PRJ_Level(TRAODLI_IO.folder_level, TRAODLI_IO.level))
		for (const PRJ_SLOT &s : prj->slots)
			if (!s.group.empty())
				project_slots[s.group] = s.id;
	auto SlotOf = [&](const MA_NODE &p)
	{
		if (p.Has("objectSlot"))
			return p.Int("objectSlot");
		auto it = project_slots.find(p.name);
		if (it != project_slots.end())
			return it->second;
		for (const char *tag : {"_OBJECT_", "_FAKE_"})
		{
			size_t at = p.name.find(tag), len = strlen(tag);
			if (at != string::npos && at + len < p.name.size() && isdigit((unsigned char)p.name[at + len]))
				return atoi(p.name.c_str() + at + len);
		}
		return -1;
	};
	// Radice (gruppo con uno slot) di ogni transform: il gruppo piu' esterno (i nodi interni dei gruppi della libreria hanno il nome del gruppo come prefisso)
	map <string, string> root_of;
	auto Root = [&](const MA_NODE &n)
	{
		auto it = root_of.find(n.name);
		if (it != root_of.end())
			return it->second;
		string root;
		for (const MA_NODE *p = &n; p; p = p->parent.empty() ? nullptr : scene.Find(p->parent))
		{
			auto known = root_of.find(p->name);
			if (known != root_of.end() && p != &n)
			{
				if (!known->second.empty())
					root = known->second;
				break;
			}
			if (SlotOf(*p) >= 0)
				root = p->name;
		}
		root_of[n.name] = root;
		return root;
	};
	map <string, vector <const MA_NODE*>> members;							// Radice -> transform discendenti (ordine della scena)
	vector <const MA_NODE*> roots, orphans;
	for (const MA_NODE &n : scene.nodes)
	{
		if (n.type != "transform")
			continue;
		string root = Root(n);
		if (root == n.name)
			roots.push_back(&n);
		else if (!root.empty())
			members[root].push_back(&n);
		else if (n.Has("meshIndex"))
			orphans.push_back(&n);
		z.objects |= n.Has("meshIndex");
	}
	if (!z.objects)
		return true;

	bool ok = true;
	map <int, string> signature;
	for (const MA_NODE *root : roots)
	{
		int slot = SlotOf(*root);
		SlotDef def;
		if (!ReadSlot(scene, *root, members[root->name], collision_meshes, filename, def))
			ok = false;
		string sig = SlotSignature(def);
		if (z.slots.count(slot))
		{
			if (sig != signature[slot])
				msg(msg::TGT::FILE_CONS, msg::TYP::WARN) << filename << ": " << root->name << " differs from " << z.slots[slot].root << " (" << sig << " / " << signature[slot]
					<< "): object slot " << slot << " is read from the first instance in the scene.";
			continue;
		}
		signature[slot] = sig;
		z.slots[slot] = def;
	}
	if (!orphans.empty())													// Mesh fuori dagli slot (Items _ITEM_MESH_)
	{
		SlotDef def;
		MA_NODE dummy;
		if (!ReadSlot(scene, dummy, orphans, collision_meshes, filename, def))
			ok = false;
		z.orphans = def.meshes;
		sort(z.orphans.begin(), z.orphans.end(), [](const ObjMesh &a, const ObjMesh &b) { return a.key < b.key; });
	}

	for (auto &sl : z.slots)
		for (const ObjMesh &m : sl.second.meshes)
			if (m.key >= 0)
				z.key_hash[m.key] = m.hash;
	for (const ObjMesh &m : z.orphans)
		if (m.key >= 0)
			z.key_hash[m.key] = m.hash;

	// Materiali di tutti gli elementi
	vector <ZONE_ELEMENT*> elements;
	for (auto &s : z.slots)
		for (ObjMesh &m : s.second.meshes)
			for (ZONE_ELEMENT &el : m.elements)
				elements.push_back(&el);
	for (ObjMesh &m : z.orphans)
		for (ZONE_ELEMENT &el : m.elements)
			elements.push_back(&el);
	string scene_path, group_unused;
	ZONE_Link(zone, scene_path, group_unused);
	string folder = scene_path.substr(0, scene_path.find_last_of('\\') + 1) + zone + "_Textures\\";			// Accanto alla scena della zona
	if (!ZONE_ResolveMaterials(scene, folder, TRAODLI_IO.level + "_" + zone + "_", filename, elements, z.defs))
		ok = false;
	return ok;
}


// Zone del livello associate a una scena nel progetto (righe "zone" del PRJ), in ordine di ID
vector <string> LevelZones ()
{
	return ZONE_LinkedZones();
}


// Oggetti della zona (scena gia' letta, oppure letta qui)
ZoneDefs &Zone (const string &zone, const MA_SCENE *scene, bool &ok)
{
	ZoneDefs &z = registry[TRAODLI_IO.folder_level + zone];
	if (z.loaded)
		return z;
	string filename = TRAODLI_IO.level + "." + zone;
	if (scene)
		ok &= ReadZone(*scene, zone, filename, z);
	else
	{
		MA_SCENE other;
		string path;
		if (!ZONE_LoadScene(zone, other, path))
		{
			msg(msg::TGT::FILE_CONS, msg::TYP::ERR) << "Cannot read the scene of zone " << zone << " (" << path << ").";
			z.loaded = true;
			ok = false;
			return z;
		}
		ok &= ReadZone(other, zone, filename, z);
	}
	return z;
}


void Rotation (const float t[3], const float r[3], ZONE_M44 &m)				// Trasformazione di un nodo (R XYZ * T)
{
	float f[16];
	CHR_EulerMatrix(r[0], r[1], r[2], f);
	for (int i = 0; i < 16; i++)
		m.m[i] = f[i];
	m.m[12] = t[0];	m.m[13] = t[1];	m.m[14] = t[2];
}


/*------------------------------------------------------------------------------------------------------------------
Scrittura di uno slot nella zona: mesh (info, geometria PC, collisioni) aggiunte a out, lista di comandi.
------------------------------------------------------------------------------------------------------------------*/
class ZoneWriter {
public:
	ZoneWriter (const string &filename, ZONE_MATLIST &list, ZONE_OBJECTS &out) : filename(filename), list(list), out(out) {}

	// Mesh -> indice nella zona
	int WriteMesh (const ObjMesh &mesh, const ZONE_MATDEFS &defs, const string &where)
	{
		ZONE_OBJECT_INFO info;
		memset(&info, 0, sizeof(info));
		info.Hash = mesh.hash;
		info.Flags = mesh.flags;
		info.BaseIndex = 0xFFFFFFFF;
		info.ParentHash = mesh.alias;
		info.CollisionIndex = 0xFFFFFFFF;
		info.Unknown2 = mesh.broken;
		vector <char> block, collision;
		float box[6];
		memcpy(box, mesh.box, sizeof(box));
		if (mesh.kind == ObjMesh::VISIBLE)
		{
			vector <int> materials;
			for (const ZONE_ELEMENT &el : mesh.elements)
				materials.push_back(list.Add(defs, el.mat));
			if (!ZONE_BuildBlock(mesh.elements, materials, filename + ": " + where, block, box))
				ok = false;
			string key(block.begin(), block.end());
			auto base = bases.find(key);
			if (base != bases.end())										// Copia di una mesh gia' scritta
			{
				info.BaseIndex = (uint32_t)base->second;
				memcpy(box, boxes[base->second].data(), sizeof(box));
				ZONE_EmptyBlock(block);
			}
			else
				bases[key] = (int)out.infos.size();
		}
		else
		{
			ZONE_EmptyBlock(block);
			if (mesh.kind == ObjMesh::COLLISION && !mesh.tris.empty())
			{
				float lo[3] = {1e30f, 1e30f, 1e30f}, hi[3] = {-1e30f, -1e30f, -1e30f};
				for (const CLN_TRIANGLE &t : mesh.tris)						// Box dei triangoli (coordinate / 1024)
				{
					const float a[3] = {t.v1a, t.v2a, t.v3a}, b[3] = {t.v1b, t.v2b, t.v3b};
					int ia = t.MissingAxis == 1 ? 1 : 0, ib = t.MissingAxis == 3 ? 1 : 2, im = t.MissingAxis - 1;
					const float n[3] = {t.vecX, t.vecY, t.vecZ};
					for (int k = 0; k < 3; k++)
					{
						float p[3];
						p[ia] = a[k];
						p[ib] = b[k];
						p[im] = -(t.ConstValue + n[ia] * a[k] + n[ib] * b[k]) / n[im];
						for (int x = 0; x < 3; x++)
						{
							lo[x] = min(lo[x], p[x]);
							hi[x] = max(hi[x], p[x]);
						}
					}
				}
				ZONE_OBJECT_COLLISION node;
				memset(&node, 0, sizeof(node));
				node.Xmin = lo[0];	node.Ymin = lo[1];	node.Zmin = lo[2];
				node.Xmax = hi[0];	node.Ymax = hi[1];	node.Zmax = hi[2];
				node.nTriangles = (uint32_t)mesh.tris.size();
				Append(collision, node);
				for (const CLN_TRIANGLE &t : mesh.tris)
					Append(collision, t);
				for (size_t i = 0; i < mesh.tris.size(); )						// TLIST: un gruppo per attributo
				{
					size_t j = i;
					while (j < mesh.tris.size() && mesh.tris[j].attribute == mesh.tris[i].attribute)
						j++;
					Append(collision, mesh.tris[i].attribute);
					Append(collision, (uint16_t)0);
					Append(collision, (uint16_t)(j - i));
					for (size_t k = i; k < j; k++)
						Append(collision, (uint16_t)k);
					i = j;
				}
				for (int x = 0; x < 3; x++)
				{
					box[x] = lo[x] * 1024;
					box[3 + x] = hi[x] * 1024;
				}
			}
		}
		info.Xmin = box[0];	info.Ymin = box[1];	info.Zmin = box[2];
		info.Xmax = box[3];	info.Ymax = box[4];	info.Zmax = box[5];
		out.infos.push_back(info);
		out.collisions.push_back(collision);
		out.blocks.push_back(block);
		boxes.push_back({box[0], box[1], box[2], box[3], box[4], box[5]});
		return (int)out.infos.size() - 1;
	}

	// Slot -> lista di comandi
	void WriteSlot (int slot, const SlotDef &def, const ZoneDefs &source, vector <char> &list_out)
	{
		const ZONE_MATDEFS &defs = source.defs;
		size_t nodes = def.nodes.size();
		vector <vector <int>> children(nodes), meshes(nodes);
		for (size_t n = 1; n < nodes; n++)
			children[def.nodes[n].parent].push_back((int)n);
		for (size_t m = 0; m < def.meshes.size(); m++)
			meshes[def.meshes[m].node].push_back((int)m);
		vector <int> first(nodes, INT_MAX);								// Ordine minimo delle mesh del sottoalbero (nodi in ordine inverso: figli dopo i padri)
		for (size_t n = nodes; n-- > 0; )
		{
			for (int m : meshes[n])
				first[n] = min(first[n], def.meshes[m].order);
			if (n > 0)
				first[def.nodes[n].parent] = min(first[def.nodes[n].parent], first[n]);
		}

		vector <char> commands;
		vector <int> zone_index(def.meshes.size(), -1);
		float lo[3] = {1e30f, 1e30f, 1e30f}, hi[3] = {-1e30f, -1e30f, -1e30f};
		unsigned int count = 0, collisions = 0;
		function <void (int, const ZONE_M44&)> Emit = [&](int n, const ZONE_M44 &matrix)
		{
			vector <pair <int, int>> items;								// (ordine, mesh >= 0 / -1 - figlio)
			for (int m : meshes[n])
				items.push_back(make_pair(def.meshes[m].order, m));
			for (int c : children[n])
				if (first[c] != INT_MAX)
					items.push_back(make_pair(first[c], -1 - c));
			stable_sort(items.begin(), items.end(), [](const pair <int, int> &a, const pair <int, int> &b) { return a.first < b.first; });
			for (const pair <int, int> &item : items)
			{
				if (item.second >= 0)
				{
					const ObjMesh &mesh = def.meshes[item.second];
					int index = WriteMesh(mesh, defs, def.root + " " + mesh.name);
					zone_index[item.second] = index;
					Append(commands, (int32_t)index);
					for (int k = 0; k < 3; k++)
						Append(commands, 0.0f);
					const ZONE_OBJECT_INFO &info = out.infos[index];
					for (int k = 0; k < 8; k++)							// Box della mesh nello spazio dello slot
					{
						double p[3] = {k & 1 ? info.Xmax : info.Xmin, k & 2 ? info.Ymax : info.Ymin, k & 4 ? info.Zmax : info.Zmin};
						for (int x = 0; x < 3; x++)
						{
							float q = (float)(p[0] * matrix.m[x] + p[1] * matrix.m[4 + x] + p[2] * matrix.m[8 + x] + matrix.m[12 + x]);
							lo[x] = min(lo[x], q);
							hi[x] = max(hi[x], q);
						}
					}
					count++;
					collisions += mesh.kind == ObjMesh::COLLISION;
				}
				else
				{
					const SlotNode &child = def.nodes[-1 - item.second];
					ZONE_M44 local;
					Rotation(child.t, child.r, local);
					Append(commands, (int32_t)-2);
					if (child.has_transform)
					{
						Append(commands, (int32_t)-4);
						for (float v : child.t)
							Append(commands, v);
						for (float v : child.r)
							Append(commands, v);
					}
					Emit(-1 - item.second, ZONE_Mul(local, matrix));
					Append(commands, (int32_t)-3);
				}
			}
		};
		Emit(0, ZONE_M44());
		Append(commands, (int32_t)-1);

		// Collisioni legate (CollisionIndex): meshIndex della collisione nella stessa scena, anche in un altro slot (es. le
		// porte degli slot 55-63 di PARIS1C usano la collisione dello slot 54), risolte alla fine (Links)
		for (size_t m = 0; m < def.meshes.size(); m++)
		{
			const ObjMesh &mesh = def.meshes[m];
			if (zone_index[m] < 0)
				continue;
			if (mesh.key >= 0)
				keys[make_pair(&defs, mesh.key)] = zone_index[m];
			if (mesh.kind == ObjMesh::COLLISION)
				written_collisions.emplace(mesh.hash, make_pair(slot, zone_index[m]));
			if (mesh.collision_key >= 0)
				links.push_back(Link{zone_index[m], &defs, mesh.collision_key, mesh.collision_hash ? mesh.collision_hash : Hash(source, mesh.collision_key), mesh.name, slot});
		}

		// Bounding box dello slot (W: collisioni presenti; collisioni << 16 | mesh)
		if (!count)
			for (int x = 0; x < 3; x++)
				lo[x] = hi[x] = 0;
		list_out.clear();
		for (float v : lo)
			Append(list_out, v);
		Append(list_out, (uint32_t)(collisions ? 1 : 0));
		for (float v : hi)
			Append(list_out, v);
		Append(list_out, (uint32_t)(collisions << 16 | count));
		list_out.insert(list_out.end(), commands.begin(), commands.end());
	}

	// Mesh fuori dagli slot (registrate per i collegamenti alle collisioni)
	void WriteOutside (const ObjMesh &mesh, const ZoneDefs &source)
	{
		int index = WriteMesh(mesh, source.defs, mesh.name);
		if (mesh.key >= 0)
			keys[make_pair(&source.defs, mesh.key)] = index;
		if (mesh.kind == ObjMesh::COLLISION)
			written_collisions.emplace(mesh.hash, make_pair(-1, index));
		if (mesh.collision_key >= 0)
			links.push_back(Link{index, &source.defs, mesh.collision_key, mesh.collision_hash ? mesh.collision_hash : Hash(source, mesh.collision_key), mesh.name, -1});
	}

	// CollisionIndex: collisione con il meshIndex indicato scritta dalla stessa scena, altrimenti una collisione con lo
	// stesso Hash scritta in questa zona, dello stesso slot se c'e' (negli originali le copie di uno slot nelle diverse zone
	// sono legate a copie diverse della stessa collisione, es. PRAGUE4 slot 70: slot 30 in Z00, slot 70 in Z02)
	void Links ()
	{
		for (const Link &l : links)
		{
			auto it = keys.find(make_pair(l.defs, l.key));
			int target = it != keys.end() ? it->second : -1;
			if (target < 0 && l.hash)
			{
				auto range = written_collisions.equal_range(l.hash);
				for (auto c = range.first; c != range.second; ++c)
					if (target < 0 || c->second.first == l.slot)
						target = c->second.second;
			}
			if (target >= 0)
				out.infos[l.mesh].CollisionIndex = (uint32_t)target;
			else
				msg(msg::TGT::FILE_CONS, msg::TYP::WARN) << filename << ": " << l.name << ": collision mesh " << l.key << " is not written in this zone. Link ignored.";
		}
	}

	bool ok = true;

private:
	struct Link { int mesh; const ZONE_MATDEFS *defs; int key; uint32_t hash; string name; int slot; };
	static uint32_t Hash (const ZoneDefs &source, int key)
	{
		auto it = source.key_hash.find(key);
		return it == source.key_hash.end() ? 0 : it->second;
	}
	multimap <uint32_t, pair <int, int>> written_collisions;				// Hash -> (slot, mesh della zona) delle collisioni scritte
	string filename;
	ZONE_MATLIST &list;
	ZONE_OBJECTS &out;
	map <string, int> bases;										// Blocco PC -> mesh base
	vector <array <float, 6>> boxes;
	map <pair <const ZONE_MATDEFS*, int>, int> keys;				// (scena di origine, meshIndex) -> mesh della zona
	vector <Link> links;
};

}		// namespace


// Slot usati dai nodi RMX_OBJECT della scena Rooms: tutti (se uno manca nelle scene delle zone la mesh dell'oggetto interattivo andrebbe persa) e quelli
// delle stanze di ogni zona (attributo zones del gruppo della stanza): una zona contiene la geometria degli oggetti che stanno nelle sue stanze
struct RoomsSlots {
	set <int> all;
	map <int, set <int>> by_zone;
};

static const RoomsSlots &RoomsObjectSlots ()
{
	static RoomsSlots slots;
	static string loaded;
	string path = TRAODLI_IO.folder_level + "Rooms\\" + TRAODLI_IO.level + ".MA";
	if (loaded != path)
	{
		loaded = path;
		slots = RoomsSlots();
		MA_SCENE rooms;
		if (rooms.Load(path))
			for (const MA_NODE &n : rooms.nodes)
				if (n.Int("rmxType", -1) == 0 && n.Has("objectSlot"))
				{
					int slot = n.Int("objectSlot");
					slots.all.insert(slot);
					const MA_NODE *room = n.parent.empty() ? nullptr : rooms.Find(n.parent);
					if (room)
					{
						istringstream in(room->Str("zones"));
						int z;
						while (in >> z)
							slots.by_zone[z].insert(slot);
					}
				}
	}
	return slots;
}


// Zona (come "Z00") la cui scena e' quella del link "slot" del progetto, "" se non c'e' (o non e' la scena di una zona)
static string SlotLinkZone (int slot, const vector <string> &zones)
{
	const PRJ_PROJECT *prj = PRJ_Level(TRAODLI_IO.folder_level, TRAODLI_IO.level);
	if (!prj)
		return "";
	for (const PRJ_SLOT &s : prj->slots)
	{
		if (s.id != slot || s.path.empty() || s.group.empty())
			continue;
		string want = TRAODLI_IO.folder_level + s.path;
		for (char &c : want)
			if (c == '/')
				c = '\\';
		for (const string &z : zones)
		{
			string path, group;
			if (ZONE_Link(z, path, group) && _stricmp(path.c_str(), want.c_str()) == 0)
				return z;
		}
	}
	return "";
}


int ZONE_BuildObjects (const string &filename, const string &zone, const MA_SCENE &scene, const vector <bool> &original_slots, ZONE_MATLIST &list, ZONE_OBJECTS &out)
{
	bool ok = true;
	ZoneDefs &own = Zone(zone, &scene, ok);
	const PRJ_PROJECT *prj = PRJ_Level(TRAODLI_IO.folder_level, TRAODLI_IO.level);
	if (!own.objects && !(prj && !prj->slots.empty()))
	{
		bool any = false;													// Scena esportata da una versione di TRAODLE senza gli attributi delle mesh
		for (bool s : original_slots)
			any |= s;
		if (any)
			msg(msg::TGT::FILE_CONS, msg::TYP::WARN) << filename << ": the zone scene has no object mesh attributes (meshIndex): original objects kept. Export the level again with TRAODLE to rebuild them.";
		return 0;
	}
	vector <string> zones = LevelZones();
	static const set <int> none;
	auto in_zone = RoomsObjectSlots().by_zone.find(atoi(zone.c_str() + 1));
	set <int> zone_slots = in_zone == RoomsObjectSlots().by_zone.end() ? none : in_zone->second;		// Oggetti nelle stanze di questa zona (regola: in una zona entra solo cio' che il progetto usa)
	if (prj)
		for (const PRJ_FAKE &f : prj->fakes)								// e i Fake di questa zona (righe "fake" del progetto)
			if (f.zone == atoi(zone.c_str() + 1))
				zone_slots.insert(f.slot);
	// Numero di slot: uguale in tutte le zone (l'indice dell'oggetto e' unico per il livello; uno slot puo' essere vuoto ma ci deve essere). Con i dati
	// del progetto: il piu' alto tra gli slot del PRJ, quelli dei Fake e quelli degli oggetti RMX; senza (vecchi progetti): file originale e scena
	size_t nSlots = 0;
	bool prj_slots = prj && !prj->slots.empty();
	if (prj_slots)
	{
		for (const PRJ_SLOT &s : prj->slots)
			if (s.id >= 0)
				nSlots = max(nSlots, (size_t)s.id + 1);
		for (const PRJ_FAKE &f : prj->fakes)
			if (f.slot >= 0)
				nSlots = max(nSlots, (size_t)f.slot + 1);
		if (!RoomsObjectSlots().all.empty())
			nSlots = max(nSlots, (size_t)*RoomsObjectSlots().all.rbegin() + 1);
	}
	else
	{
		nSlots = original_slots.size();
		if (!own.slots.empty())
			nSlots = max(nSlots, (size_t)own.slots.rbegin()->first + 1);
		if (!zone_slots.empty())
			nSlots = max(nSlots, (size_t)*zone_slots.rbegin() + 1);
	}
	out = ZONE_OBJECTS();
	out.slots.resize(nSlots);
	ZoneWriter writer(filename, list, out);
	unsigned int from_other = 0, missing = 0, dropped = 0;
	for (size_t s = 0; s < nSlots; s++)
	{
		bool needed = zone_slots.count((int)s) != 0;
		if (!needed)
			continue;
		const SlotDef *def = nullptr;
		const ZoneDefs *source = nullptr;
		string link_zone = SlotLinkZone((int)s, zones);							// La geometria (e le texture) dello slot e' quella indicata dal progetto, anche se la scena di questa zona ne ha una copia
		if (!link_zone.empty())
		{
			ZoneDefs &linked = link_zone == zone ? own : Zone(link_zone, nullptr, ok);
			auto it = linked.slots.find((int)s);
			if (it != linked.slots.end())
			{
				def = &it->second;
				source = &linked;
				from_other += link_zone != zone;
			}
		}
		if (!def && own.slots.count((int)s))									// Slot senza link nel progetto: la scena di questa zona
		{
			def = &own.slots[(int)s];
			source = &own;
		}
		if (!def)
			for (const string &z : zones)
			{
				if (z == zone)
					continue;
				ZoneDefs &other = Zone(z, nullptr, ok);
				auto it = other.slots.find((int)s);
				if (it != other.slots.end())
				{
					def = &it->second;
					source = &other;
					from_other++;
					break;
				}
			}
		if (!def)
		{
			if (RoomsObjectSlots().all.count((int)s))						// Slot di un oggetto interattivo: la mesh manca davvero
			{
				missing++;
				msg(msg::TGT::FILE_CONS, msg::TYP::WARN) << filename << ": object slot " << s << " is not in any zone scene of the level: written empty.";
			}
			else
				dropped++;												// Oggetti statici PS2: non sono piu' esportati da TRAODLE, il gioco PC non li disegna
			continue;
		}
		writer.WriteSlot((int)s, *def, *source, out.slots[s]);
	}
	writer.Links();
	ok &= writer.ok;
	unsigned int copies = 0;
	for (const ZONE_OBJECT_INFO &info : out.infos)
		copies += info.BaseIndex != 0xFFFFFFFF;
	msg(msg::TGT::FILE_CONS, msg::TYP::LOG) << filename << ": objects rebuilt: " << out.infos.size() << " meshes (" << copies << " copies) in "
		<< count_if(out.slots.begin(), out.slots.end(), [](const vector <char> &l) { return !l.empty(); }) << " object slots ("
		<< from_other << " from the scenes of other zones). Only what the project uses is written: the objects in the rooms of the zone and its fakes.";
	if (dropped)
		msg(msg::TGT::FILE_CONS, msg::TYP::LOG) << filename << ": " << dropped << " original object slots are in no scene (static objects, no longer exported): written empty.";
	(void)missing;
	return ok ? 1 : -1;
}
