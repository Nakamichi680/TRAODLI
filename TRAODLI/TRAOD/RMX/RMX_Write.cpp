#include "stdafx.h"
#include <cstddef>
#include "Classes.h"
#include "Misc_Functions.h"
#include "AOD_HashNames.h"
#include "MA/MA_Scene.h"
#include "TRAOD/RMX/RMX_Struct.h"
#include "TRAOD/RMX/RMX_Functions.h"
#include "TRAOD/EVX/EVX_Messages.h"
#include "TRAOD/EVX/EVX_Functions.h"
#include "TRAOD/ZONE/ZONE_Scene.h"
#include <cmath>
#include <set>
#include <fstream>


static void RMX_Get3 (const MA_NODE &n, const string &attr, float v[3], float def);


/*------------------------------------------------------------------------------------------------------------------
Ricostruzione del file RMX dalla scena Rooms\<LIVELLO>.MA di TRAODLE. Ogni nodo RMX della scena ha l'attributo rmxType
(RMX_NODE_TYPE, 4 = portale, 12 = stanza) e nodeHash ("nome (0x<hash>)" o "0x<hash>"): posizione, rotazione e scala
vengono dalla trasformazione del nodo Maya (scritte da TRAODLE con il testo esatto), gli altri campi dagli attributi.
I campi del runtime e [GARBAGE] vengono scritti a zero.
Layout (gli offset sono puntatori, l'ordine fisico non conta per il gioco e varia negli originali): file = header +
offset delle stanze, allineato a 16; stanza = RMX_ROOM, nodi nell'ordine delle liste (oggetti, luci, personaggi,
trigger, waypoint, acqua, emitter, oggetti statici, audio), maschera delle stanze e maschera dei Fakes (allineata a 16),
portali, ZoneList allineata a 16; file allineato a 2048 bytes.
Stanze: box = minimo e massimo dei vertici della mesh <stanza>_Bounding_Box (modificabile in Maya), posizione = centro del
box (nessun attributo roomPosition: l'originale ne differisce al piu' di 0.005, arrotondamenti del tool originale). Il
gioco cerca la stanza di un punto nei box in ordine (mapGetRoomFromPoint: la prima non flip che lo contiene), quindi i box
non devono sovrapporsi (tutti gli originali tranne PARIS1, tranne le stanze flip). Stanze nuove (gruppo con la mesh
_Bounding_Box, senza roomIndex): in coda, nell'ordine della scena; hash dal nome del gruppo; senza visibleRooms vedono e
sono viste da tutte le stanze (come quasi tutte le stanze degli originali), Fakes visibili come da una qualunque stanza,
zone = scene delle zone con il gruppo della stanza.
Portali: le mesh dei portali nella stanza (rmxType 4: tutti i portali dell'RMX esportati da TRAODLE; oppure quad con
_PORTAL_ nel nome; destRoom, altrimenti la stanza il cui box contiene il centro del quad; portalAxis, altrimenti dalla
faccia del box). TRAODLI non crea portali: sono tutti nella scena (li crea il Level Editor, anche con Auto-generate portals, che usa
RMX_AutoPortal). Ordine: per stanza di destinazione.
------------------------------------------------------------------------------------------------------------------*/


static const int RMX_LIST_ORDER[] = {0, 1, 2, 3, 5, 7, 8, 10, 11};

static size_t RMX_Align16 (size_t x) { return (x + 15) / 16 * 16; }


class RMX_BUILD_ROOM {
public:
	const MA_NODE *node = nullptr;
	vector <vector <char>> lists[14];					// Nodi di ogni lista, nell'ordine della scena
	vector <const MA_NODE*> quads;						// Mesh dei portali disegnati
	vector <RMX_PORTAL> portals;
	float bmin[3], bmax[3], pos[3];
	bool flip = false;
	bool added = false;									// Stanza nuova (senza roomIndex)
};


bool RMX_IsRoom (const MA_SCENE &scene, const MA_NODE &n)
{
	if (n.type != "transform")
		return false;
	if (n.Has("rmxType"))
		return n.Int("rmxType") == RMX_NODE_ROOM;
	for (const MA_NODE *c : scene.Children(n.name))
		if (c->type == "transform" && c->name.size() > 13 && c->name.compare(c->name.size() - 13, 13, "_Bounding_Box") == 0)
			return true;
	return false;
}


string RMX_RoomLabel (const MA_NODE &room)
{
	if (room.Has("roomHash"))
		return room.Str("roomHash");
	size_t r = room.name.find("_ROOM_"), u = r == string::npos ? r : room.name.find('_', r + 6);
	return u == string::npos ? room.name : room.name.substr(u + 1);
}


bool RMX_RoomBox (const MA_SCENE &scene, const MA_NODE &room, float bmin[3], float bmax[3], float pos[3])
{
	const MA_NODE *box = nullptr;
	for (const MA_NODE *c : scene.Children(room.name))
		if (c->type == "transform" && c->name.size() > 13 && c->name.compare(c->name.size() - 13, 13, "_Bounding_Box") == 0)
			box = c;
	const MA_NODE *shape = box ? ZONE_MeshShape(scene, box->name) : nullptr;
	if (shape)
	{
		vector <float> vt = shape->Array("vt"), pt = shape->Array("pt");
		if (vt.size() < 3)
		{
			msg(msg::TGT::FILE_CONS, msg::TYP::ERR) << box->name << ": no vertices (delete the construction history in Maya).";
			return false;
		}
		if (!pt.empty() && pt.size() != vt.size())
			msg(msg::TGT::FILE_CONS, msg::TYP::WARN) << box->name << ": partial vertex tweaks (.pt) ignored: freeze the mesh in Maya.";
		ZONE_M44 w = ZONE_World(scene, box->name);
		for (size_t v = 0; v + 2 < vt.size(); v += 3)
		{
			double p[3];
			for (int i = 0; i < 3; i++)
				p[i] = (double)vt[v + i] + (pt.size() == vt.size() ? pt[v + i] : 0);
			for (int i = 0; i < 3; i++)
			{
				float x = (float)(p[0] * w.m[i] + p[1] * w.m[4 + i] + p[2] * w.m[8 + i] + w.m[12 + i]);
				bmin[i] = v == 0 || x < bmin[i] ? x : bmin[i];
				bmax[i] = v == 0 || x > bmax[i] ? x : bmax[i];
			}
		}
	}
	else if (room.Has("bbMin"))											// Scene di TRAODLE precedenti
	{
		RMX_Get3(room, "bbMin", bmin, 0);
		RMX_Get3(room, "bbMax", bmax, 0);
	}
	else
	{
		msg(msg::TGT::FILE_CONS, msg::TYP::ERR) << room.name << ": bounding box mesh " << room.name << "_Bounding_Box not found.";
		return false;
	}
	for (int i = 0; i < 3; i++)
		pos[i] = 0.5f * (bmin[i] + bmax[i]);
	return true;
}


static vector <string> RMX_Split (const string &text, const string &separator)
{
	vector <string> parts;
	size_t start = 0;
	while (start <= text.size())
	{
		size_t end = text.find(separator, start);
		if (end == string::npos)
			end = text.size();
		string part = text.substr(start, end - start);
		while (!part.empty() && isspace((unsigned char)part.back()))
			part.pop_back();
		while (!part.empty() && isspace((unsigned char)part[0]))
			part.erase(0, 1);
		if (!part.empty())
			parts.push_back(part);
		start = end + separator.size();
	}
	return parts;
}


// Valore del messaggio dal nome NM_* o da "MESSAGE_<n>" (anche valori fuori tabella, es. 0x8000004C negli originali)
static bool RMX_MessageID (const string &name, uint32_t &id)
{
	for (unsigned int i = 0; i < EVX_nMessages; i++)
		if (name == EVX_Messages[i].name)
		{
			id = i;
			return true;
		}
	if (name.compare(0, 8, "MESSAGE_") != 0 || name.size() < 9 || !isdigit((unsigned char)name[8]))
		return false;
	id = (uint32_t)strtoul(name.c_str() + 8, nullptr, 10);
	return true;
}


// Messaggi ricevuti dal nodo: "NM_X => <gruppo di eventi>; ..." (gruppo = etichetta con l'hash, "event <n>" o indice)
static bool RMX_Messages (const string &text, const vector <uint32_t> &groups, vector <RMX_MSG> &out, const string &where)
{
	for (const string &item : RMX_Split(text, ";"))
	{
		size_t arrow = item.find("=>");
		if (arrow == string::npos)
		{
			msg(msg::TGT::FILE_CONS, msg::TYP::ERR) << where << ": invalid message \"" << item << "\".";
			return false;
		}
		string name = item.substr(0, arrow), group = item.substr(arrow + 2);
		while (!name.empty() && isspace((unsigned char)name.back()))
			name.pop_back();
		while (!group.empty() && isspace((unsigned char)group[0]))
			group.erase(0, 1);
		RMX_MSG m;
		if (!RMX_MessageID(name, m.MsgID))
		{
			msg(msg::TGT::FILE_CONS, msg::TYP::ERR) << where << ": unknown message " << name << ".";
			return false;
		}
		if (group.compare(0, 6, "event ") == 0)					// Indice fuori dal file EVX (valori anomali negli originali)
			m.Param = (uint32_t)strtoul(group.c_str() + 6, nullptr, 10);
		else
		{
			uint32_t hash = AOD_LabelHash(group, true);
			auto it = find(groups.begin(), groups.end(), hash);
			if (it == groups.end())
			{
				msg(msg::TGT::FILE_CONS, msg::TYP::ERR) << where << ": event group " << group << " not found in the EVENTS file.";
				return false;
			}
			m.Param = (uint32_t)(it - groups.begin());
		}
		out.push_back(m);
	}
	return true;
}


static uint32_t RMX_TriggerFlags (const string &text)
{
	static const pair <const char*, uint32_t> names[] = {{"PLAYER", RMX_TRIGFLAG_PLAYER}, {"CHARACTERS", RMX_TRIGFLAG_CHARACTERS},
		{"ONESHOT", RMX_TRIGFLAG_ONESHOT}, {"TRACKED", RMX_TRIGFLAG_TRACKED}, {"BOUND", RMX_TRIGFLAG_BOUND}, {"ACTION", RMX_TRIGFLAG_ACTION},
		{"FACING", RMX_TRIGFLAG_FACING}, {"CAMERA", RMX_TRIGFLAG_CAMERA}, {"ACTUATOR", RMX_TRIGFLAG_ACTUATOR}, {"REPEAT", RMX_TRIGFLAG_REPEAT},
		{"NOACTION", RMX_TRIGFLAG_NOACTION}, {"BONE", RMX_TRIGFLAG_BONE}};
	uint32_t flags = 0;
	stringstream ss(text);
	string w;
	while (ss >> w)
	{
		bool known = false;
		for (const auto &n : names)
			if (w == n.first)
			{
				flags |= n.second;
				known = true;
			}
		if (!known)
			flags |= (uint32_t)strtoul(w.c_str(), nullptr, 0);
	}
	return flags;
}


static void RMX_Get3 (const MA_NODE &n, const string &attr, float v[3], float def)
{
	vector <float> f = n.Floats(attr);
	for (int i = 0; i < 3; i++)
		v[i] = i < (int)f.size() ? f[i] : def;
}


// Header comune (posizione/rotazione/scala dalla trasformazione del nodo Maya, salvo diversa indicazione)
static void RMX_Header (RMX_NODE_HEADER &h, uint32_t type, uint32_t hash, uint32_t flags, const float pos[3], const float rot[3], const float scl[3])
{
	memset(&h, 0, sizeof(h));
	h.Xpos = pos[0];	h.Ypos = pos[1];	h.Zpos = pos[2];	h.Wpos = 1;
	h.Xrot = rot[0];	h.Yrot = rot[1];	h.Zrot = rot[2];
	h.Xscal = scl[0];	h.Yscal = scl[1];	h.Zscal = scl[2];
	h.Hash = hash;
	h.Type = type;
	h.Flags = flags;
}


/*------------------------------------------------------------------------------------------------------------------
Nodo RMX (dati di un elemento di una lista) dal nodo Maya. OUTPUT: data (dimensione arrotondata come negli originali)
------------------------------------------------------------------------------------------------------------------*/
static const map <uint32_t, vector <uint32_t>> *RMX_WaypointLinks = nullptr;		// Collegamenti dei waypoint completati nei due versi (RMX_CompleteWaypointLinks)


// Il gioco completa da solo i collegamenti a senso unico (mapPathFinder::BindScriptFile) ma senza il costo dell'arco inverso: i waypoint si
// scrivono sempre con i collegamenti in entrambe le direzioni (hash del waypoint -> hash dei collegati; solo tra waypoint esistenti)
static map <uint32_t, vector <uint32_t>> RMX_CompleteWaypointLinks (const MA_SCENE &scene)
{
	map <uint32_t, vector <uint32_t>> links;
	for (const MA_NODE &n : scene.nodes)
		if (n.Int("rmxType", -1) == RMX_NODE_WAYPOINT)
		{
			vector <uint32_t> &l = links[AOD_NodeHash(n.Str("nodeHash"))];
			for (const string &s : RMX_Split(n.Str("links"), ";"))
				l.push_back(AOD_NodeHash(s));
		}
	map <uint32_t, vector <uint32_t>> done = links;
	unsigned int added = 0;
	for (const auto &w : links)
		for (uint32_t target : w.second)
		{
			auto it = done.find(target);
			if (it != done.end() && target != w.first && find(it->second.begin(), it->second.end(), w.first) == it->second.end())
			{
				it->second.push_back(w.first);
				added++;
			}
		}
	if (added)
		msg(msg::TGT::FILE_CONS, msg::TYP::LOG) << added << " one-way waypoint links completed in both directions.";
	for (const auto &w : done)
		if (w.second.size() > 14)
			msg(msg::TGT::FILE_CONS, msg::TYP::WARN) << "Waypoint 0x" << hex << w.first << dec << " has " << w.second.size() << " links (the file format allows 14).";
	return done;
}


static bool RMX_BuildNode (const MA_SCENE &scene, const MA_NODE &n, int type, const vector <uint32_t> &groups, vector <char> &data)
{
	float pos[3], rot[3], scl[3];
	if (!n.Vec3("t", pos[0], pos[1], pos[2]))
		pos[0] = pos[1] = pos[2] = 0;
	if (!n.Vec3("r", rot[0], rot[1], rot[2]))
		rot[0] = rot[1] = rot[2] = 0;
	if (!n.Vec3("s", scl[0], scl[1], scl[2]))
		scl[0] = scl[1] = scl[2] = 1;
	uint32_t hash = AOD_NodeHash(n.Str("nodeHash"));
	vector <RMX_MSG> messages;
	if (n.Has("messages") && !RMX_Messages(n.Str("messages"), groups, messages, n.name))
		return false;
	auto Tail = [&](size_t offset) { if (!messages.empty()) memcpy(&data[offset], messages.data(), messages.size() * sizeof(RMX_MSG)); };

	switch (type)
	{
	case RMX_NODE_OBJ:
	{
		data.assign(RMX_Align16(sizeof(RMX_OBJECT) + 8 * messages.size()), 0);
		RMX_OBJECT &o = *reinterpret_cast<RMX_OBJECT*>(data.data());
		RMX_Header(o.Node, type, hash, 0, pos, rot, scl);
		o.LinkedHash = AOD_NodeHash(n.Str("script"));
		o.ObjFlags = (uint32_t)n.Int("objFlags");
		o.ZoneSlot = (uint16_t)n.Int("objectSlot");
		o.ObjectIndex = (uint16_t)n.Int("objectIndex");
		o.nMessages = messages.size();
		o.absDBKey = (uint16_t)n.Int("dbKey");
		o.nElements = (uint32_t)n.Int("nElements");
		vector <string> dirs = RMX_Split(n.Str("lightDirections"), ";"), colors = RMX_Split(n.Str("lightColors"), ";");
		float *dir[3] = {o.Light1_dir, o.Light2_dir, o.Light3_dir}, *col[3] = {o.Light1_RGBA, o.Light2_RGBA, o.Light3_RGBA};
		for (int l = 0; l < 3; l++)
		{
			stringstream ds(l < (int)dirs.size() ? dirs[l] : ""), cs(l < (int)colors.size() ? colors[l] : "");
			string w;
			for (int i = 0; i < 4 && ds >> w; i++)
				dir[l][i] = strtof(w.c_str(), nullptr);
			for (int i = 0; i < 4 && cs >> w; i++)
				col[l][i] = strtof(w.c_str(), nullptr);
		}
		stringstream as(n.Str("ambient"));
		string w;
		for (int i = 0; i < 4 && as >> w; i++)
			o.Ambient_RGBA[i] = (uint32_t)strtoul(w.c_str(), nullptr, 0);
		Tail(sizeof(RMX_OBJECT));
		break;
	}
	case RMX_NODE_LIGHT:
	{
		data.assign(sizeof(RMX_LIGHT), 0);
		float one[3] = {1, 1, 1};
		RMX_Header(*reinterpret_cast<RMX_NODE_HEADER*>(data.data()), type, hash, 4, pos, rot, one);
		RMX_LIGHT &l = *reinterpret_cast<RMX_LIGHT*>(data.data());
		float color[3], radius[3];
		RMX_Get3(n, "lightColor", color, 0);
		RMX_Get3(n, "lightRadius", radius, 0);
		l.R = color[0];	l.G = color[1];	l.B = color[2];
		l.intRadius = radius[0];
		l.extRadius = radius[1];
		break;
	}
	case RMX_NODE_CHARLOC:
	{
		data.assign(sizeof(RMX_CHARLOC), 0);
		RMX_CHARLOC &c = *reinterpret_cast<RMX_CHARLOC*>(data.data());
		RMX_Header(c.Node, type, hash, 1, pos, rot, scl);
		c.CharHash = AOD_NodeHash(n.Str("script"));
		c.ActorID = (uint32_t)n.Int("actorID");
		c.Flags1 = (uint32_t)n.Int("charW");
		c.Flags2 = (uint32_t)n.Int("charH");
		c.CharFlags = (uint32_t)n.Int("charFlags");
		c.Weight = n.Float("weight", 50);
		c.LinkedObject = AOD_NodeHash(n.Str("dropTarget"));
		break;
	}
	case RMX_NODE_TRIGGER:
	{
		vector <RMX_TRIGGER_ACTION> actions;
		for (const string &item : RMX_Split(n.Str("actions"), ";"))
		{
			size_t arrow = item.find("->");
			if (arrow == string::npos)
			{
				msg(msg::TGT::FILE_CONS, msg::TYP::ERR) << n.name << ": invalid action \"" << item << "\".";
				return false;
			}
			string name = item.substr(0, arrow), target = item.substr(arrow + 2), param;
			while (!name.empty() && isspace((unsigned char)name.back()))
				name.pop_back();
			size_t bracket = target.find('[');
			if (bracket != string::npos)
			{
				param = target.substr(bracket + 1, target.rfind(']') - bracket - 1);
				target.erase(bracket);
			}
			RMX_TRIGGER_ACTION a;
			if (!RMX_MessageID(name, a.MsgID))
			{
				msg(msg::TGT::FILE_CONS, msg::TYP::ERR) << n.name << ": unknown message " << name << ".";
				return false;
			}
			a.TargetHash = AOD_NodeHash(target);
			a.Param = param.find("0x") != string::npos ? AOD_NodeHash(param) : (uint32_t)strtoul(param.c_str(), nullptr, 10);
			actions.push_back(a);
		}
		data.assign(RMX_Align16(sizeof(RMX_TRIGGER) + 12 * actions.size() + 8 * messages.size()), 0);
		RMX_TRIGGER &t = *reinterpret_cast<RMX_TRIGGER*>(data.data());
		float half[3];
		RMX_Get3(n, "nodeScale", half, 1);
		RMX_Header(t.Node, type, hash, n.Int("inactive") ? 0 : 1, pos, rot, half);
		t.LinkedHash = AOD_NodeHash(n.Str("script"));
		for (int i = 0; i < 3; i++)
		{
			t.BoxMin[i] = -half[i];
			t.BoxMax[i] = half[i];
		}
		if (n.Has("boxMin"))									// Box diverso da -/+ scala
		{
			RMX_Get3(n, "boxMin", t.BoxMin, 0);
			RMX_Get3(n, "boxMax", t.BoxMax, 0);
		}
		float minor = n.Float("minorAxis");
		memcpy(&t.MinorAxis, &minor, 4);
		t.TriggerFlags = RMX_TriggerFlags(n.Str("triggerFlags"));
		t.nActions = actions.size();
		t.BindNodeHash = AOD_NodeHash(n.Str("boundNode"));
		t.ActuatorHash = AOD_NodeHash(n.Str("actuator"));
		t.BindShapeHash = AOD_NodeHash(n.Str("boundBone"));
		t.nConditions = messages.size();
		t.SecondaryID = (uint32_t)n.Int("secondaryID");
		if (!actions.empty())
			memcpy(&data[sizeof(RMX_TRIGGER)], actions.data(), actions.size() * sizeof(RMX_TRIGGER_ACTION));
		Tail(sizeof(RMX_TRIGGER) + 12 * actions.size());
		break;
	}
	case RMX_NODE_WAYPOINT:
	{
		vector <uint32_t> links;
		auto complete = RMX_WaypointLinks ? RMX_WaypointLinks->find(hash) : map <uint32_t, vector <uint32_t>>::const_iterator();
		if (RMX_WaypointLinks && complete != RMX_WaypointLinks->end())
			links = complete->second;
		else
			for (const string &s : RMX_Split(n.Str("links"), ";"))
				links.push_back(AOD_NodeHash(s));
		data.assign(RMX_Align16(sizeof(RMX_WAYPOINT) + 4 * (links.size() + 1)), 0);
		float zero[3] = {0, 0, 0};
		RMX_Header(*reinterpret_cast<RMX_NODE_HEADER*>(data.data()), type, hash, 0, pos, zero, zero);
		RMX_WAYPOINT &w = *reinterpret_cast<RMX_WAYPOINT*>(data.data());
		w.Node.Wpos = 1;
		w.nLinks = links.size();
		for (size_t k = 0; k < links.size(); k++)
		{
			memcpy(&data[sizeof(RMX_WAYPOINT) + 4 * k], &links[k], 4);
		}
		break;
	}
	case RMX_NODE_WATER:
	{
		data.assign(sizeof(RMX_WATER) + 16 * messages.size(), 0);
		RMX_WATER &w = *reinterpret_cast<RMX_WATER*>(data.data());
		const MA_NODE *shape = scene.Find(n.name + "Shape");
		float c[3] = {0, 0, 0}, h[3] = {0, 0, 0}, r[3];										// Posizione (Xpos..) e semi-dimensioni (Xscal..) del nodo: centro e meta' del box
		RMX_Get3(n, "nodeRotate", r, 0);
		float bt[3] = {0, 0, 0}, bs[3] = {1, 1, 1};											// Trasformazione del _BOX (spostamento / scala fatti nell'editor o in Maya): applicata ai vertici
		n.Vec3("t", bt[0], bt[1], bt[2]);
		n.Vec3("s", bs[0], bs[1], bs[2]);
		bool boxmoved = bt[0] != 0 || bt[1] != 0 || bt[2] != 0 || bs[0] != 1 || bs[1] != 1 || bs[2] != 1;
		vector <float> vt = shape ? shape->Array("vt") : vector <float> ();
		if (boxmoved)
			for (size_t i = 0; i + 2 < vt.size(); i += 3)
				for (int k = 0; k < 3; k++)
					vt[i + k] = vt[i + k] * bs[k] + bt[k];
		if (vt.size() >= 3)
		{
			float mn[3] = {vt[0], vt[1], vt[2]}, mx[3] = {vt[0], vt[1], vt[2]};
			for (size_t i = 0; i + 2 < vt.size(); i += 3)
				for (int k = 0; k < 3; k++)
				{
					mn[k] = min(mn[k], vt[i + k]);
					mx[k] = max(mx[k], vt[i + k]);
				}
			w.Xmin = mn[0];	w.Xmax = mx[0];	w.Ymin = mn[1];	w.Ymax = mx[1];	w.Zmin = mn[2];	w.Zmax = mx[2];
			for (int k = 0; k < 3; k++)
			{
				c[k] = 0.5f * (mn[k] + mx[k]);
				h[k] = 0.5f * (mx[k] - mn[k]);
			}
		}
		else
			msg(msg::TGT::FILE_CONS, msg::TYP::WARN) << n.name << ": water box mesh not found.";
		RMX_Header(*reinterpret_cast<RMX_NODE_HEADER*>(data.data()), type, hash, 0, c, r, h);
		stringstream colors(n.Str("waterColors"));
		string pc, ps2;
		colors >> pc >> ps2;
		w.ARGB_PC = (uint32_t)strtoul(pc.c_str(), nullptr, 0);
		w.ARGB_PS2 = (uint32_t)strtoul(ps2.c_str(), nullptr, 0);
		w.Unknown5 = (uint16_t)n.Int("waterType");
		w.Water_roughness = (uint16_t)n.Int("viscosity");
		w.Waterpatch_size = strtof(n.Str("blockSize", "1").c_str(), nullptr);
		w.Unknown7 = (uint32_t)(n.Int("waterFlags") & 0xFFFF) | ((uint32_t)n.Int("waterValidate") << 16);
		w.Unknown9 = (uint32_t)(n.Int("shade") & 0xFF) | (uint32_t)(n.Int("highlight") & 0xFF) << 8 | (uint32_t)(n.Int("envlight") & 0xFF) << 16 | (uint32_t)(n.Int("perturbType") & 0xFF) << 24;
		w.nMessages = messages.size();
		for (size_t m = 0; m < messages.size(); m++)
			memcpy(&data[sizeof(RMX_WATER) + 16 * m], &messages[m], sizeof(RMX_MSG));
		break;
	}
	case RMX_NODE_EMITTER:
	{
		data.assign(RMX_Align16(sizeof(RMX_EMITTER) + 8 * messages.size()), 0);
		RMX_EMITTER &e = *reinterpret_cast<RMX_EMITTER*>(data.data());
		float half[3];
		RMX_Get3(n, "nodeScale", half, 1);
		bool line = n.Has("effectShape") ? n.Str("effectShape") == "LINE" : n.Has("lineEnd");	// Un emitter BOX puo' avere un lineEnd rimasto da un'altra forma
		if (line)
			RMX_Get3(n, "nodeRotate", rot, 0);					// Le linee non hanno la rotazione sul gruppo
		RMX_Header(e.Node, type, hash, n.Int("inactive") ? 0 : 1, pos, rot, half);
		e.LinkedHash = AOD_NodeHash(n.Str("script"));
		if (line)
		{
			float end[3];
			RMX_Get3(n, "lineEnd", end, 0);
			for (int i = 0; i < 3; i++)
			{
				e.BoxMin[i] = pos[i];
				e.BoxMax[i] = end[i];
			}
		}
		else
			for (int i = 0; i < 3; i++)
			{
				e.BoxMin[i] = pos[i] - half[i];
				e.BoxMax[i] = pos[i] + half[i];
			}
		e.R = (uint8_t)n.Int("colorR");	e.G = (uint8_t)n.Int("colorG");	e.B = (uint8_t)n.Int("colorB");	e.A = (uint8_t)n.Int("colorA");
		e.Color2[0] = (uint8_t)n.Int("color2R");	e.Color2[1] = (uint8_t)n.Int("color2G");
		e.Color2[2] = (uint8_t)n.Int("color2B");	e.Color2[3] = (uint8_t)n.Int("color2A");
		e.EffectHash = AOD_LabelHash(n.Str("effectTemplate"), true);
		e.Scale = n.Float("effectScale", 1);
		e.Rate = n.Float("effectRate", 1);
		e.nMessages = messages.size();
		e.LinkedObject = AOD_NodeHash(n.Str("boundNode"));
		Tail(sizeof(RMX_EMITTER));
		break;
	}
	case RMX_NODE_PS2_ROOM_OBJ:
	{
		data.assign(sizeof(RMX_PS2_ROOM_OBJ), 0);
		RMX_Header(*reinterpret_cast<RMX_NODE_HEADER*>(data.data()), type, hash, (uint32_t)n.Int("nodeFlags", 4), pos, rot, scl);
		RMX_PS2_ROOM_OBJ &o = *reinterpret_cast<RMX_PS2_ROOM_OBJ*>(data.data());
		float mn[3], mx[3];
		RMX_Get3(n, "bbMin", mn, 0);
		RMX_Get3(n, "bbMax", mx, 0);
		o.BB_Xmin = mn[0];	o.BB_Ymin = mn[1];	o.BB_Zmin = mn[2];
		o.BB_Xmax = mx[0];	o.BB_Ymax = mx[1];	o.BB_Zmax = mx[2];
		o.ZoneSlot = (uint16_t)n.Int("objectSlot");
		break;
	}
	case RMX_NODE_AUDIO_LOCATOR:
	{
		data.assign(sizeof(RMX_AUDIO_LOCATOR), 0);
		float zero[3] = {0, 0, 0};
		RMX_Header(*reinterpret_cast<RMX_NODE_HEADER*>(data.data()), type, hash, (uint32_t)n.Int("nodeFlags"), pos, zero, scl);
		RMX_AUDIO_LOCATOR &a = *reinterpret_cast<RMX_AUDIO_LOCATOR*>(data.data());
		a.AudioTrack = (uint32_t)n.Int("audioTrack");
		a.Unknown8 = (uint32_t)n.Int("audioFlags");
		break;
	}
	default:
		msg(msg::TGT::FILE_CONS, msg::TYP::ERR) << n.name << ": unsupported rmxType " << type << ".";
		return false;
	}
	return true;
}


/*------------------------------------------------------------------------------------------------------------------
<LIVELLO>.RMX dalla scena Rooms\<LIVELLO>.MA.
------------------------------------------------------------------------------------------------------------------*/
bool RMX_Write (const string &filename, vector <char> &data)
{
	string level = filename.substr(0, filename.find('.'));
	string path = TRAODLI_IO.folder_level + "Rooms\\" + level + ".MA";
	MA_SCENE scene;
	if (!scene.Load(path))
	{
		msg(msg::TGT::FILE_CONS, msg::TYP::WARN) << filename << ": " << path << " not found.";
		return false;
	}
	const MA_NODE *header_node = scene.Find(level + "_RMX");
	if (!header_node)
	{
		msg(msg::TGT::FILE_CONS, msg::TYP::WARN) << filename << ": " << level << "_RMX not found in " << path << " (old TRAODLE export).";
		return false;
	}
	vector <uint32_t> groups;
	EVX_GroupHashes(level, groups);

	// Stanze: indice = attributo roomIndex; le stanze nuove (gruppo con la mesh _Bounding_Box senza roomIndex) in coda,
	// nell'ordine della scena
	map <string, int> room_of_node;
	vector <RMX_BUILD_ROOM> rooms;
	vector <const MA_NODE*> added;
	for (const MA_NODE &n : scene.nodes)
		if (RMX_IsRoom(scene, n))
		{
			if (!n.Has("roomIndex"))
			{
				added.push_back(&n);
				continue;
			}
			int index = n.Int("roomIndex", -1);
			if (index < 0 || index > 100000)
			{
				msg(msg::TGT::FILE_CONS, msg::TYP::ERR) << n.name << ": invalid roomIndex.";
				return false;
			}
			if ((int)rooms.size() <= index)
				rooms.resize(index + 1);
			rooms[index].node = &n;
			room_of_node[n.name] = index;
		}
	for (size_t r = 0; r < rooms.size(); r++)
		if (!rooms[r].node)
		{
			msg(msg::TGT::FILE_CONS, msg::TYP::ERR) << filename << ": room " << r << " missing in the scene.";
			return false;
		}
	for (const MA_NODE *n : added)
	{
		room_of_node[n->name] = (int)rooms.size();
		rooms.emplace_back();
		rooms.back().node = n;
		rooms.back().added = true;
		msg(msg::TGT::FILE_CONS, msg::TYP::LOG) << filename << ": new room " << rooms.size() - 1 << " (" << n->name << ").";
	}
	for (RMX_BUILD_ROOM &br : rooms)
	{
		if (!RMX_RoomBox(scene, *br.node, br.bmin, br.bmax, br.pos))
			return false;
		br.flip = br.node->Int("isFlipRoom") != 0;
	}
	for (size_t a = 0; a < rooms.size(); a++)							// Box sovrapposti: il gioco sceglie la prima stanza
		for (size_t b = a + 1; b < rooms.size(); b++)
		{
			bool overlap = !rooms[a].flip && !rooms[b].flip;
			for (int i = 0; i < 3 && overlap; i++)
				overlap = min(rooms[a].bmax[i], rooms[b].bmax[i]) - max(rooms[a].bmin[i], rooms[b].bmin[i]) > 0.1f;
			if (overlap)
				msg(msg::TGT::FILE_CONS, msg::TYP::WARN) << filename << ": the bounding boxes of rooms " << a << " and " << b << " overlap (the game puts the common volume in room " << a << ").";
		}

	const map <uint32_t, vector <uint32_t>> waypoint_links = RMX_CompleteWaypointLinks(scene);
	RMX_WaypointLinks = &waypoint_links;
	// Nodi e portali, nell'ordine della scena
	unsigned int ps2_skipped = 0;
for (const MA_NODE &n : scene.nodes)
	{
		int type = n.Int("rmxType", -1);
		if (type < 0 && n.type == "transform" && n.name.find("_PORTAL_") != string::npos && ZONE_MeshShape(scene, n.name))
			type = RMX_NODE_PORTAL;										// Portale disegnato a mano
		if (type < 0 || type == RMX_NODE_ROOM)
			continue;
		if (type == RMX_NODE_PS2_ROOM_OBJ)								// Oggetti statici PS2: il gioco PC non li disegna (le mesh sono gia' nella geometria delle stanze), non si scrivono piu'
		{
			ps2_skipped++;
			continue;
		}
		auto room = room_of_node.find(n.parent);
		if (room == room_of_node.end())
		{
			msg(msg::TGT::FILE_CONS, msg::TYP::WARN) << n.name << ": not inside a room group, skipped.";
			continue;
		}
		RMX_BUILD_ROOM &br = rooms[room->second];
		if (type == RMX_NODE_PORTAL)
		{
			br.quads.push_back(&n);
			continue;
		}
		if (type > 13)
			continue;
		vector <char> node;
		if (!RMX_BuildNode(scene, n, type, groups, node))
		{
			RMX_WaypointLinks = nullptr;
			return false;
		}
		br.lists[type].push_back(node);
	}
	if (ps2_skipped)
		msg(msg::TGT::FILE_CONS, msg::TYP::LOG) << filename << ": " << ps2_skipped << " PS2 static object nodes of the scene are not written (the PC game does not draw them).";
	RMX_WaypointLinks = nullptr;
	uint32_t nRooms = rooms.size(), mask_words = (nRooms + 31) / 32;

	// Portali: per stanza di destinazione, i quad disegnati oppure quello automatico
	for (uint32_t r = 0; r < nRooms; r++)
	{
		RMX_BUILD_ROOM &br = rooms[r];
		map <uint32_t, vector <RMX_PORTAL>> drawn;
		for (const MA_NODE *q : br.quads)
		{
			RMX_PORTAL p;
			memset(&p, 0, sizeof(p));
			p.Unknown1 = 3;
			p.Unknown2 = 1;
			const MA_NODE *shape = ZONE_MeshShape(scene, q->name);
			vector <float> vt = shape ? shape->Array("vt") : vector <float> ();
			if (vt.size() != 12)
			{
				msg(msg::TGT::FILE_CONS, msg::TYP::ERR) << q->name << ": the portal must be a quad with 4 vertices (delete the construction history in Maya).";
				return false;
			}
			ZONE_M44 w = ZONE_World(scene, q->name);
			float *v[4] = {&p.v0_X, &p.v1_X, &p.v2_X, &p.v3_X}, lo[3], hi[3];
			for (int k = 0; k < 4; k++)
				for (int c = 0; c < 3; c++)
				{
					v[k][c] = (float)(vt[3 * k] * w.m[c] + vt[3 * k + 1] * w.m[4 + c] + vt[3 * k + 2] * w.m[8 + c] + w.m[12 + c]);
					lo[c] = k == 0 || v[k][c] < lo[c] ? v[k][c] : lo[c];
					hi[c] = k == 0 || v[k][c] > hi[c] ? v[k][c] : hi[c];
				}
			if (q->Has("destRoom"))
				p.DestRoom = (uint32_t)q->Int("destRoom");
			else															// La stanza (non flip) il cui box contiene il centro del quad
			{
				vector <uint32_t> found;
				for (uint32_t d = 0; d < nRooms; d++)
				{
					bool inside = d != r && !rooms[d].flip;
					for (int c = 0; c < 3 && inside; c++)
						inside = 0.5f * (lo[c] + hi[c]) >= rooms[d].bmin[c] - 0.1f && 0.5f * (lo[c] + hi[c]) <= rooms[d].bmax[c] + 0.1f;
					if (inside)
						found.push_back(d);
				}
				if (found.size() != 1)
				{
					msg(msg::TGT::FILE_CONS, msg::TYP::ERR) << q->name << ": " << (found.empty() ? "no room" : "more than one room") << " on the other side of the portal (set the destRoom attribute).";
					return false;
				}
				p.DestRoom = found[0];
			}
			if (q->Has("portalAxis"))
				p.Unknown4 = (uint32_t)q->Int("portalAxis");
			else															// Faccia del box della stanza su cui giace il quad
			{
				int f = hi[0] - lo[0] < 0.01f ? 0 : hi[1] - lo[1] < 0.01f ? 1 : hi[2] - lo[2] < 0.01f ? 2 : -1;
				if (f < 0)
				{
					msg(msg::TGT::FILE_CONS, msg::TYP::ERR) << q->name << ": the portal must lie on a face of the room bounding box (axis aligned).";
					return false;
				}
				p.Unknown4 = 2 * f + (fabs(lo[f] - br.bmax[f]) <= fabs(lo[f] - br.bmin[f]) ? 0 : 1);
			}
			drawn[p.DestRoom].push_back(p);
		}
		for (uint32_t d = 0; d < nRooms; d++)									// Solo i portali della scena: l'editor li crea (Auto-generate portals), TRAODLI non ne aggiunge
			if (drawn.count(d))
				br.portals.insert(br.portals.end(), drawn[d].begin(), drawn[d].end());
		for (auto &d : drawn)												// Destinazioni fuori dalle stanze (-1 = specchio, SYS_DRAW_CRP::AddMirror)
			if (d.first >= nRooms)
				br.portals.insert(br.portals.end(), d.second.begin(), d.second.end());
		if (br.portals.size() > 15)
			msg(msg::TGT::FILE_CONS, msg::TYP::WARN) << filename << ": room " << r << " has " << br.portals.size() << " portals (at most 15 in the originals).";
	}

	// Maschere di visibilita': visibleRooms; una stanza nuova senza visibleRooms vede ed e' vista da tutte le stanze
	vector <vector <uint32_t>> room_masks(nRooms, vector <uint32_t> (mask_words, 0));
	for (uint32_t r = 0; r < nRooms; r++)
	{
		bool all = rooms[r].added && !rooms[r].node->Has("visibleRooms");
		room_masks[r][r >> 5] |= 1u << (r & 31);
		for (const string &v : RMX_Split(rooms[r].node->Str("visibleRooms"), " "))
		{
			uint32_t o = (uint32_t)atoi(v.c_str());
			if (o < nRooms)
				room_masks[r][o >> 5] |= 1u << (o & 31);
		}
		for (uint32_t o = 0; o < nRooms; o++)
			if (all || (rooms[o].added && !rooms[o].node->Has("visibleRooms")))
				room_masks[r][o >> 5] |= 1u << (o & 31);
	}

	// Maschera dei Fakes: lunghezza comune a tutto il livello; stanze nuove senza fakeVisibility: i Fakes visibili da
	// una qualunque stanza
	vector <vector <uint32_t>> fake_masks(nRooms);
	size_t fake_words = 0;
	for (uint32_t r = 0; r < nRooms; r++)
	{
		for (const string &f : RMX_Split(rooms[r].node->Str("fakeVisibility"), " "))
			fake_masks[r].push_back((uint32_t)strtoul(f.c_str(), nullptr, 16));
		fake_words = max(fake_words, fake_masks[r].size());
	}
	vector <uint32_t> any_fake(fake_words, 0);
	for (uint32_t r = 0; r < nRooms; r++)
		for (size_t f = 0; f < fake_masks[r].size(); f++)
			any_fake[f] |= fake_masks[r][f];
	for (uint32_t r = 0; r < nRooms; r++)
	{
		if (rooms[r].added && !rooms[r].node->Has("fakeVisibility"))
			fake_masks[r] = any_fake;
		fake_masks[r].resize(fake_words, 0);
	}

	// ZoneList: zones; stanze nuove senza zones: le zone la cui scena contiene il gruppo della stanza (nessuna se nessuna
	// stanza del livello ha la ZoneList, es. PARIS1B con una sola zona)
	vector <vector <uint32_t>> zone_lists(nRooms);
	map <int, set <string>> zone_groups;
	bool level_zones = false;
	for (uint32_t r = 0; r < nRooms; r++)
		level_zones = level_zones || (!rooms[r].added && !RMX_Split(rooms[r].node->Str("zones"), " ").empty());
	for (uint32_t r = 0; r < nRooms; r++)
	{
		for (const string &z : RMX_Split(rooms[r].node->Str("zones"), " "))
			zone_lists[r].push_back((uint32_t)atoi(z.c_str()));
		if (!rooms[r].added || rooms[r].node->Has("zones") || !level_zones)
			continue;
		if (zone_groups.empty())											// Nomi dei transform di ogni scena delle zone
			for (const string &zone : ZONE_LinkedZones())					// Zone associate nel PRJ: i transform dentro il loro gruppo
			{
				MA_SCENE zone_scene;
				string zone_path;
				set <string> &names = zone_groups[atoi(zone.c_str() + 1)];
				if (!ZONE_LoadScene(zone, zone_scene, zone_path))
					continue;
				for (const MA_NODE &n : zone_scene.nodes)
					if (n.type == "transform")
						names.insert(n.name);
			}
		string room_name = RMX_RoomLabel(*rooms[r].node);
		room_name = room_name.substr(0, room_name.find(" ("));
		for (const auto &zg : zone_groups)
			for (const string &g : zg.second)
				if (g == room_name || (g.size() > room_name.size() + 1 && g.compare(g.size() - room_name.size() - 1, string::npos, "_" + room_name) == 0))
				{
					zone_lists[r].push_back((uint32_t)zg.first);
					break;
				}
		if (zone_lists[r].empty())
			msg(msg::TGT::FILE_CONS, msg::TYP::WARN) << filename << ": new room " << rooms[r].node->name << " is in no zone scene.";
	}

	// File
	RMX_HEADER header;
	header.Version = 3.6f;
	header.DefaultZone = (uint32_t)header_node->Int("defaultZone");
	header.DefaultReverb = (uint32_t)header_node->Int("defaultReverb");
	header.null = 0;
	header.nRooms = nRooms;
	data.assign(RMX_Align16(sizeof(RMX_HEADER) + 4 * nRooms), 0);
	memcpy(data.data(), &header, sizeof(header));
	const size_t first_room = data.size();							// Inizio della prima stanza (base dei pRef)
	map <string, pair <uint32_t, uint32_t>> shared;				// Tipo + hash + posizione -> pRef e stanza della prima copia
	for (uint32_t r = 0; r < nRooms; r++)
	{
		const MA_NODE &rn = *rooms[r].node;
		size_t room_start = data.size();
		uint32_t start32 = (uint32_t)room_start;
		memcpy(&data[sizeof(RMX_HEADER) + 4 * r], &start32, 4);
		vector <char> room(sizeof(RMX_ROOM), 0);
		RMX_ROOM rh;
		memset(&rh, 0, sizeof(rh));
		rh.Room_ID = rh.Room_ID2 = AOD_NodeHash(RMX_RoomLabel(rn));
		rh.Unknown26 = RMX_NODE_ROOM;
		const float *p = rooms[r].pos, *mn = rooms[r].bmin, *mx = rooms[r].bmax;
		rh.Room_Xt = p[0];	rh.Room_Yt = p[1];	rh.Room_Zt = p[2];
		rh.BB_Xmin = mn[0];	rh.BB_Ymin = mn[1];	rh.BB_Zmin = mn[2];
		rh.BB_Xmax = mx[0];	rh.BB_Ymax = mx[1];	rh.BB_Zmax = mx[2];
		rh.Indoor = (uint32_t)rn.Int("indoor");
		rh.ReverbID = (uint16_t)rn.Int("reverb", (int)header.DefaultReverb);
		if (rn.Int("isFlipRoom") != 0)							// Il gioco non legge il riverbero delle flip room (la stanza corrente non e' mai una flip): quello della stanza originale
			for (uint32_t b = 0; b < nRooms; b++)
				if (!rooms[b].flip)
					for (const string &fr : RMX_Split(rooms[b].node->Str("flipRooms"), " "))
						if (!fr.empty() && atoi(fr.c_str()) == (int)r)
							rh.ReverbID = (uint16_t)rooms[b].node->Int("reverb", (int)header.DefaultReverb);
		rh.Collision_set = (uint8_t)rn.Int("collisionSet");
		bool flip_room = rn.Int("isFlipRoom") != 0;
		rh.bIsFlipRoom = flip_room ? 1 : 0;
		vector <string> flips = RMX_Split(rn.Str("flipRooms"), " ");
		for (int f = 0; f < 4; f++)									// Stanze flip: tutti 0; altre: indici, poi -1
			rh.iFlipRooms[f] = flip_room ? 0 : f < (int)flips.size() ? atoi(flips[f].c_str()) : -1;
		rh.nFlipRooms = flip_room ? 0 : (uint32_t)flips.size();

		// Nodi: liste concatenate con offset relativi alla stanza
		uint32_t *lists = &rh.NL_OBJ_First;
		for (int t : RMX_LIST_ORDER)
		{
			uint32_t prev = 0;
			for (vector <char> &node : rooms[r].lists[t])
			{
				uint32_t offset = (uint32_t)room.size();
				RMX_NODE_HEADER *h = reinterpret_cast<RMX_NODE_HEADER*>(node.data());
				h->BegPrev = prev;
				h->BegNext = 0;
				if (prev)
					reinterpret_cast<RMX_NODE_HEADER*>(&room[prev])->BegNext = offset;
				else
					lists[2 * t] = offset;
				lists[2 * t + 1] = offset;
				// pRef di istanze, acqua ed emitter: offset dall'inizio della prima stanza del nodo "principale". TRAOD_P4.exe
				// (mapBindMapNode) gli somma l'indirizzo della prima stanza e lo usa come puntatore (es. fxInitFXNode): 0 lo
				// fa puntare all'header della prima stanza e il gioco va in crash. Un nodo presente in piu' stanze (stesso
				// tipo, hash e posizione) punta alla sua prima copia in una stanza precedente, gli altri (anche i doppioni
				// nella stessa stanza) a se stessi: verificato su tutti gli RMX (2565 copie, 10585 altri nodi)
				uint32_t self = (uint32_t)(room_start - first_room) + offset;
				if (t == RMX_NODE_PS2_ROOM_OBJ || t == RMX_NODE_EMITTER || t == RMX_NODE_WATER)
				{
					string key = to_string(t) + string(&node[offsetof(RMX_NODE_HEADER, Hash)], 4) + string(&node[offsetof(RMX_NODE_HEADER, Xpos)], 12);
					auto it = shared.emplace(key, make_pair(self, r)).first;
					if (it->second.second != r)
						self = it->second.first;
				}
				if (t == RMX_NODE_PS2_ROOM_OBJ)
					memcpy(&node[offsetof(RMX_PS2_ROOM_OBJ, Unknown7)], &self, 4);
				else if (t == RMX_NODE_EMITTER)
					memcpy(&node[offsetof(RMX_EMITTER, Unknown3)], &self, 4);
				else if (t == RMX_NODE_WATER)
					memcpy(&node[offsetof(RMX_WATER, Unknown8)], &self, 4);
				room.insert(room.end(), node.begin(), node.end());
				prev = offset;
			}
		}

		// Maschere di visibilita' (non nelle stanze flip)
		if (!flip_room)
		{
			const vector <uint32_t> &mask = room_masks[r], &fakes = fake_masks[r];
			rh.Offset32 = (uint32_t)room.size();
			room.insert(room.end(), reinterpret_cast<const char*>(mask.data()), reinterpret_cast<const char*>(mask.data()) + 4 * mask.size());
			rh.Offset33 = (uint32_t)room.size();
			room.insert(room.end(), reinterpret_cast<const char*>(fakes.data()), reinterpret_cast<const char*>(fakes.data()) + 4 * fakes.size());
			room.resize(RMX_Align16(room.size()), 0);
		}

		// Portali e ZoneList
		if (!rooms[r].portals.empty())
		{
			rh.P15_Portal_First = (uint32_t)room.size();
			rh.nPortals = rooms[r].portals.size();
			room.insert(room.end(), reinterpret_cast<char*>(rooms[r].portals.data()), reinterpret_cast<char*>(rooms[r].portals.data()) + sizeof(RMX_PORTAL) * rooms[r].portals.size());
		}
		const vector <uint32_t> &zones = zone_lists[r];
		if (!zones.empty())
		{
			rh.Offset28 = (uint32_t)room.size();
			rh.Offset29 = zones.size();
			room.insert(room.end(), reinterpret_cast<const char*>(zones.data()), reinterpret_cast<const char*>(zones.data()) + 4 * zones.size());
		}
		room.resize(RMX_Align16(room.size()), 0);
		memcpy(room.data(), &rh, sizeof(rh));
		data.insert(data.end(), room.begin(), room.end());
	}
	data.resize((data.size() + 2047) / 2048 * 2048, 0);
	return true;
}


/*------------------------------------------------------------------------------------------------------------------
Confronto strutturale: header, poi per ogni stanza i campi della stanza (senza gli offset), le maschere (la maschera dei
Fakes senza gli zeri finali), i portali, la ZoneList e i nodi di ogni lista nell'ordine delle liste, con i soli campi
significativi (senza BegPrev/BegNext, i campi [GARBAGE] e il padding). L'ordine fisico dei blocchi non conta.
------------------------------------------------------------------------------------------------------------------*/
class RMX_CANON_ROOM {
public:
	vector <char> header;
	vector <uint32_t> room_mask, fake_mask, zones;
	vector <vector <char>> portals, lists[14];
};


struct WP_REF {										// Waypoint di un file: posizione nella lista della stanza, hash e collegamenti
	size_t room, item;
	uint32_t hash;
	set <uint32_t> links;
};


static bool RMX_Canonical (const vector <char> &d, vector <uint32_t> &header, vector <RMX_CANON_ROOM> &rooms)
{
	vector <WP_REF> waypoints;
	auto U = [&](size_t o) { uint32_t v = 0; if (o + 4 <= d.size()) memcpy(&v, &d[o], 4); return v; };
	if (d.size() < sizeof(RMX_HEADER))
		return false;
	uint32_t nRooms = U(16);
	header = {U(0), U(4), U(8), nRooms};
	if (sizeof(RMX_HEADER) + 4 * (size_t)nRooms > d.size())
		return false;
	size_t first = nRooms ? U(sizeof(RMX_HEADER)) : 0;				// Base dei pRef: prima stanza
	map <string, pair <uint32_t, uint32_t>> shared;
	for (uint32_t r = 0; r < nRooms; r++)
	{
		size_t ro = U(sizeof(RMX_HEADER) + 4 * r);
		if (ro + sizeof(RMX_ROOM) > d.size())
			return false;
		RMX_ROOM rh;
		memcpy(&rh, &d[ro], sizeof(rh));
		RMX_CANON_ROOM cr;
		RMX_ROOM clean = rh;
		float *centre = &clean.Room_Xt, *lo = &clean.BB_Xmin, *hi = &clean.BB_Xmax;		// Posizione = centro del box: l'originale ne differisce per arrotondamento (fino a 0.005)
		for (int i = 0; i < 3; i++)
			if (fabsf(centre[i] - 0.5f * (lo[i] + hi[i])) <= 0.01f)
				centre[i] = 0.5f * (lo[i] + hi[i]);
		memset(&clean.NL_OBJ_First, 0, 4 * 28);
		clean.P15_Portal_First = clean.Offset28 = clean.Offset32 = clean.Offset33 = 0;
		cr.header.assign(reinterpret_cast<char*>(&clean), reinterpret_cast<char*>(&clean) + sizeof(clean));
		uint32_t mask_words = (nRooms + 31) / 32;
		if (rh.Offset32)
			for (uint32_t w = 0; w < mask_words; w++)
				cr.room_mask.push_back(U(ro + rh.Offset32 + 4 * w));
		if (rh.Offset33)
		{
			uint32_t end = 0;										// Fine: primo blocco successivo della stanza
			const uint32_t *lists = &rh.NL_OBJ_First;
			vector <uint32_t> next = {rh.P15_Portal_First, rh.Offset28};
			for (int i = 0; i < 28; i += 2)
				next.push_back(lists[i]);
			for (uint32_t n : next)
				if (n >= rh.Offset33 && (end == 0 || n < end))
					end = n;
			if (end == 0)
				end = (uint32_t)(r + 1 < nRooms ? U(sizeof(RMX_HEADER) + 4 * (r + 1)) - ro : RMX_Align16(rh.Offset33));
			for (uint32_t o = rh.Offset33; o + 4 <= end && o < rh.Offset33 + 1024; o += 4)
				cr.fake_mask.push_back(U(ro + o));
			while (!cr.fake_mask.empty() && cr.fake_mask.back() == 0)
				cr.fake_mask.pop_back();
		}
		for (uint32_t p = 0; p < rh.nPortals && rh.P15_Portal_First; p++)
		{
			RMX_PORTAL portal;
			memcpy(&portal, &d[ro + rh.P15_Portal_First + sizeof(RMX_PORTAL) * p], sizeof(portal));
			memset(&portal.null1, 0, sizeof(portal.null1));
			memset(portal.null2, 0, sizeof(portal.null2));
			portal.Unknown5 = portal.Unknown6 = portal.Unknown7 = portal.Unknown8 = 0;
			cr.portals.push_back(vector <char> (reinterpret_cast<char*>(&portal), reinterpret_cast<char*>(&portal) + sizeof(portal)));
		}
		sort(cr.portals.begin(), cr.portals.end());					// Ordine libero (il gioco li scorre tutti), vario negli originali
		for (uint32_t z = 0; z < rh.Offset29 && rh.Offset28; z++)
			cr.zones.push_back(U(ro + rh.Offset28 + 4 * z));
		const uint32_t *lists = &rh.NL_OBJ_First;
		for (int t = 0; t < 14; t++)
		{
			uint32_t n = lists[2 * t];
			for (unsigned int guard = 0; n && guard < 100000; guard++)
			{
				size_t o = ro + n;
				size_t len;												// Lunghezza dei dati significativi
				switch (t)
				{
				case 0:		len = sizeof(RMX_OBJECT) + 8 * U(o + offsetof(RMX_OBJECT, nMessages));	break;
				case 3:		len = sizeof(RMX_TRIGGER) + 12 * U(o + offsetof(RMX_TRIGGER, nActions)) + 8 * U(o + offsetof(RMX_TRIGGER, nConditions));	break;
				case 7:		len = sizeof(RMX_WATER) + 16 * U(o + offsetof(RMX_WATER, nMessages));	break;
				case 8:		len = sizeof(RMX_EMITTER) + 8 * U(o + offsetof(RMX_EMITTER, nMessages));	break;
				case 2:		len = sizeof(RMX_CHARLOC);	break;
				case 5:		len = sizeof(RMX_WAYPOINT) + 4 * U(o + offsetof(RMX_WAYPOINT, nLinks));	break;
				case 11:	len = sizeof(RMX_AUDIO_LOCATOR);	break;
				default:	len = sizeof(RMX_LIGHT);	break;			// Luci e oggetti statici: 144 bytes
				}
				if (o + len > d.size())
					return false;
				vector <char> blob(d.begin() + o, d.begin() + o + len);
				memset(blob.data(), 0, 8);								// BegPrev, BegNext
				if (t == 5)												// Waypoint: solo posizione, hash, tipo e collegamenti
				{
					vector <char> w(blob.begin() + offsetof(RMX_NODE_HEADER, Xpos), blob.begin() + offsetof(RMX_NODE_HEADER, Xpos) + 12);
					w.insert(w.end(), blob.begin() + offsetof(RMX_NODE_HEADER, Hash), blob.begin() + offsetof(RMX_NODE_HEADER, Flags));
					WP_REF ref;											// I collegamenti si confrontano completati nei due versi, in ordine libero (dopo il ciclo)
					ref.room = rooms.size();
					ref.item = cr.lists[t].size();
					memcpy(&ref.hash, &blob[offsetof(RMX_NODE_HEADER, Hash)], 4);
					uint32_t nl = 0;
					memcpy(&nl, &blob[offsetof(RMX_WAYPOINT, nLinks)], 4);
					for (uint32_t k = 0; k < nl; k++)
					{
						uint32_t link;
						memcpy(&link, &blob[offsetof(RMX_WAYPOINT, nLinks) + 4 + 4 * k], 4);
						ref.links.insert(link);
					}
					waypoints.push_back(ref);
					blob = w;
}
				// pRef (usato dal gioco, vedi RMX_Write): 0 = il nodo stesso, 1 = la prima copia di un nodo condiviso (stesso
				// tipo, hash e posizione), 2 = altro
				size_t pref = t == 10 ? offsetof(RMX_PS2_ROOM_OBJ, Unknown7) : t == 8 ? offsetof(RMX_EMITTER, Unknown3) : t == 7 ? offsetof(RMX_WATER, Unknown8) : 0;
				if (pref)
				{
					uint32_t v = U(o + pref), rel = (uint32_t)(ro - first) + n, kind = 2;
					string key = to_string(t) + string(&d[o + offsetof(RMX_NODE_HEADER, Hash)], 4) + string(&d[o + offsetof(RMX_NODE_HEADER, Xpos)], 12);
					auto it = shared.emplace(key, make_pair(rel, r)).first;
					bool copy = it->second.second != r;						// Prima copia in una stanza precedente
					if (v == rel && !copy)
						kind = 0;
					else if (copy && v == it->second.first)
						kind = 1;
					memcpy(&blob[pref], &kind, 4);
				}
				cr.lists[t].push_back(blob);
				uint32_t next = U(o + 4);
				if (n == lists[2 * t + 1] || next <= n)
					break;
				n = next;
			}
		}
		rooms.push_back(cr);
	}
	map <uint32_t, set <uint32_t>> closure;
	for (const WP_REF &w : waypoints)
		closure[w.hash].insert(w.links.begin(), w.links.end());
	for (const WP_REF &w : waypoints)
		for (uint32_t target : w.links)
			if (target != w.hash && closure.count(target))
				closure[target].insert(w.hash);
	for (const WP_REF &w : waypoints)
	{
		vector <char> &blob = rooms[w.room].lists[5][w.item];
		const set <uint32_t> &l = closure[w.hash];
		uint32_t n = (uint32_t)l.size();
		blob.insert(blob.end(), reinterpret_cast<char*>(&n), reinterpret_cast<char*>(&n) + 4);
		for (uint32_t link : l)
			blob.insert(blob.end(), reinterpret_cast<char*>(&link), reinterpret_cast<char*>(&link) + 4);
	}
	return true;
}


bool RMX_Compare (const string &filename, const vector <char> &original, const vector <char> &rebuilt)
{
	vector <uint32_t> ha, hb;
	vector <RMX_CANON_ROOM> a, b;
	if (!RMX_Canonical(original, ha, a) || !RMX_Canonical(rebuilt, hb, b))
	{
		msg(msg::TGT::FILE_CONS, msg::TYP::WARN) << filename << ": unable to read the rooms.";
		return false;
	}
	static const char *types[] = {"object", "light", "character", "trigger", "portal", "waypoint", "actor", "water", "emitter", "camera",
								  "static object", "audio locator", "list 12", "list 13"};
	unsigned int errors = 0;
	map <string, unsigned int> counts;
	auto Report = [&](const string &what) { counts[what.substr(0, what.find(':'))]++; if (errors++ < 25) msg(msg::TGT::FILE, msg::TYP::WARN) << filename << ": " << what; };
	auto FirstDiff = [](const vector <char> &x, const vector <char> &y) { size_t i = 0; while (i < x.size() && i < y.size() && x[i] == y[i]) i++; return i; };
	if (ha != hb)
		Report("header differs");
	for (size_t r = 0; r < min(a.size(), b.size()); r++)
	{
		string room = "room " + to_string(r);
		if (a[r].header != b[r].header)
			Report("room header: " + room + ", offset " + to_string(FirstDiff(a[r].header, b[r].header)));
		if (a[r].room_mask != b[r].room_mask)
			Report("room visibility mask: " + room);
		if (a[r].fake_mask != b[r].fake_mask)
			Report("fake visibility mask: " + room);
		if (a[r].zones != b[r].zones)
			Report("zone list: " + room);
		if (a[r].portals != b[r].portals)
			Report("portals: " + room + " (" + to_string(a[r].portals.size()) + " -> " + to_string(b[r].portals.size()) + ")");
		for (int t = 0; t < 14; t++)
		{
			if (a[r].lists[t].size() != b[r].lists[t].size())
			{
				Report(string(types[t]) + ": " + room + ", " + to_string(a[r].lists[t].size()) + " -> " + to_string(b[r].lists[t].size()) + " nodes");
				continue;
			}
			for (size_t i = 0; i < a[r].lists[t].size(); i++)
				if (a[r].lists[t][i] != b[r].lists[t][i])
					Report(string(types[t]) + ": " + room + ", node " + to_string(i) + ", offset " + to_string(FirstDiff(a[r].lists[t][i], b[r].lists[t][i])));
		}
	}
	if (a.size() != b.size())
		Report("rooms: " + to_string(a.size()) + " -> " + to_string(b.size()));
	if (errors)
	{
		string summary;
		for (auto &c : counts)
			summary += (summary.empty() ? "" : ", ") + c.first + " " + to_string(c.second);
		msg(msg::TGT::FILE_CONS, msg::TYP::WARN) << filename << ": " << errors << " differences (" << summary << ").";
	}
	return errors == 0;
}
