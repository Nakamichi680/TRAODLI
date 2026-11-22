#include "stdafx.h"
#include <set>
#include <cstddef>
#include <array>
#include <tuple>
#include <functional>
#include "Classes.h"
#include "Misc_Functions.h"
#include "TRAOD/ZONE/ZONE_Struct.h"
#include "TRAOD/CLN/CLN_Struct.h"
#include "TRAOD/CLN/CLN_Functions.h"
#include "TRAOD/CHR/CHR_Functions.h"
#include "TRAOD/ZONE/ZONE_Functions.h"
#include "TRAOD/ZONE/ZONE_Scene.h"


/*==================================================================================================================
	FILE ZONE (formato in ZONE_Struct.h) - FASE 1: REPACK SENZA LA GEOMETRIA PS2

	Il writer riscrive il file ZONE estratto dal GMX togliendo la geometria della PlayStation 2 (piu' della meta' del
	file), per verificare nel gioco che la versione PC non la usi, prima di ricostruire le zone dalle scene di Maya.
	Cosa legge TRAOD_P4.exe (mapZoneBindResidentZone):
		header			il primo campo (0x20) e' l'offset della tabella delle stanze PS2; gli altri gli offset delle sezioni
		stanze PS2		mapZoneBindRooms scorre la tabella (RoomID, offset) e mapBindRoomFromZoneModule copia nella stanza
						l'header PS2 (numero di lotti e puntatori, usati solo dal disegno PS2): scritta con header vuoti
						(0 lotti), una voce per stanza nello stesso ordine
		oggetti			mapBindMeshFile: tabella degli slot (offset delle liste di comandi, FFFFFFFF = vuoto), poi
						ZONE_OBJECT_INFO x nObjects; mapBindMesh riloca DATA_PTR e i suoi nBatches puntatori (lotti PS2:
						qui 0, DATA_PTR punta ad una parola 0) e, con il flag di collisione, CollisionPtr
						(colFixupObjectCollision: nodo ZONE_OBJECT_COLLISION, triangoli CLN e TLIST)
		materiali		sysD3DRoom_Create: header, materiali, header delle textures (40 bytes) e dati in sequenza, senza
						offset assoluti: copiati cosi' come sono
		geometria PC	mapPlatformBindZoneData: stanze e oggetti in sequenza (dimensioni e conteggi, nessun offset
						assoluto, campo 1 dell'header = 4): copiata cosi' com'e'. La geometria del oggetto i va a
						ZONE_OBJECT_INFO i (pPCData)
		Fakes			mapZoneBindFakes: lista collegata (offset del primo e dell'ultimo, BegPrev / BegNext di ogni elemento)
	Verificato su tutti i 97 file ZONE: sezioni in quest'ordine, geometria PC che finisce a EOF_PTR, Fakes contigui e
	collegati, collisioni = nodo + triangoli + TLIST (gruppi per attributo: attributo, 0, n, n indici) contigui.
	Layout scritto: header, tabella e header PS2 vuoti delle stanze, sezione oggetti (header, slot, info, liste di
	comandi, parola 0 per i lotti, collisioni), materiali, geometria PC, Fakes, zeri fino a 2048.
==================================================================================================================*/


namespace {

class ZoneFile {
public:
	ZONE_HEADER header;
	vector <uint32_t> rooms;							// Ordine della tabella delle stanze PS2
	vector <vector <char>> slots;						// Lista di comandi di ogni slot (bounding box + comandi), vuota = slot vuoto
	vector <ZONE_OBJECT_INFO> infos;
	vector <vector <char>> collisions;					// Nodo + triangoli + TLIST di ogni mesh di collisione (vuoto se nessuna)
	vector <char> materials;							// TEXTURE_PTR .. MESH_PTR
	vector <char> meshes;								// MESH_PTR .. EOF_PTR
	vector <ZONE_FAKES_ELEMENT> fakes;
};


template <class T> bool Get (const vector <char> &d, size_t o, T &value)
{
	if (o + sizeof(T) > d.size())
		return false;
	memcpy(&value, &d[o], sizeof(T));
	return true;
}


template <class T> void Put (vector <char> &d, size_t o, const T &value)
{
	memcpy(&d[o], &value, sizeof(T));
}


template <class T> void Append (vector <char> &d, const T &value)
{
	d.insert(d.end(), reinterpret_cast<const char*>(&value), reinterpret_cast<const char*>(&value) + sizeof(T));
}


void Align (vector <char> &d, size_t alignment)
{
	d.resize((d.size() + alignment - 1) / alignment * alignment, 0);
}


bool Parse (const vector <char> &d, ZoneFile &z, string &error)
{
	if (!Get(d, 0, z.header) || z.header.ZONE_ID != 0x20 || !(0x20 < z.header.PS2_OBJ_PTR && z.header.PS2_OBJ_PTR < z.header.TEXTURE_PTR
		&& z.header.TEXTURE_PTR < z.header.MESH_PTR && z.header.MESH_PTR <= z.header.EOF_PTR && z.header.EOF_PTR + sizeof(ZONE_FAKES_HEADER) <= d.size()))
	{
		error = "invalid header";
		return false;
	}
	// Stanze PS2 (solo gli ID)
	uint32_t n = 0;
	Get(d, 0x20, n);
	for (uint32_t r = 0; r < n; r++)
	{
		ZONE_PS2_ROOM_ENTRY e;
		if (!Get(d, 0x24 + 8 * (size_t)r, e))
		{
			error = "room table";
			return false;
		}
		z.rooms.push_back(e.RoomID);
	}
	// Oggetti
	ZONE_PS2_OBJ_HEADER oh;
	if (!Get(d, z.header.PS2_OBJ_PTR, oh) || oh.nSlots > 100000 || oh.nObjects > 100000)
	{
		error = "object header";
		return false;
	}
	size_t o = z.header.PS2_OBJ_PTR + sizeof(oh);
	for (uint32_t s = 0; s < oh.nSlots; s++)
	{
		uint32_t ptr;
		Get(d, o + 4 * (size_t)s, ptr);
		vector <char> list;
		if (ptr != 0xFFFFFFFF)
		{
			size_t q = ptr + 32;
			for (int32_t c = 0; ; )
			{
				if (!Get(d, q, c))
				{
					error = "command list of slot " + to_string(s);
					return false;
				}
				q += 4;
				if (c == -1)
					break;
				q += (c == -4) ? 24 : (c >= 0 ? 12 : 0);
			}
			list.assign(d.begin() + ptr, d.begin() + q);
		}
		z.slots.push_back(list);
	}
	o += 4 * (size_t)oh.nSlots;
	z.infos.resize(oh.nObjects);
	z.collisions.resize(oh.nObjects);
	for (uint32_t i = 0; i < oh.nObjects; i++)
	{
		ZONE_OBJECT_INFO &info = z.infos[i];
		if (!Get(d, o + sizeof(ZONE_OBJECT_INFO) * (size_t)i, info))
		{
			error = "object info";
			return false;
		}
		if ((info.Flags & ZONE_MESHFLAG_COLLISION) && info.CollisionPtr)
		{
			ZONE_OBJECT_COLLISION node;
			if (!Get(d, info.CollisionPtr, node) || node.TRIANGLES_PTR != info.CollisionPtr + sizeof(node) || node.TLIST_PTR != node.TRIANGLES_PTR + sizeof(CLN_TRIANGLE) * node.nTriangles)
			{
				error = "collision of object mesh " + to_string(i);
				return false;
			}
			size_t q = node.TLIST_PTR;
			for (uint32_t total = 0; total < node.nTriangles; )
			{
				uint32_t attribute;
				uint16_t pad, count;
				if (!Get(d, q, attribute) || !Get(d, q + 4, pad) || !Get(d, q + 6, count) || count == 0)
				{
					error = "collision list of object mesh " + to_string(i);
					return false;
				}
				total += count;
				q += 8 + 2 * (size_t)count;
			}
			z.collisions[i].assign(d.begin() + info.CollisionPtr, d.begin() + q);
		}
	}
	// Materiali e textures: lunghezza esatta del contenuto (la sezione puo' finire con un riempimento)
	ZONE_MATERIALS_HEADER mh;
	if (!Get(d, z.header.TEXTURE_PTR, mh) || mh.nMaterials > 100000 || mh.nTextures > 100000)
	{
		error = "materials header";
		return false;
	}
	size_t end = z.header.TEXTURE_PTR + sizeof(mh) + sizeof(ZONE_MATERIALS_LIST) * (size_t)mh.nMaterials;
	size_t raw = end + sizeof(ZONE_TEXTURE_LIST) * (size_t)mh.nTextures;
	for (uint32_t t = 0; t < mh.nTextures; t++)
	{
		ZONE_TEXTURE_LIST tl;
		if (!Get(d, end + sizeof(tl) * (size_t)t, tl))
		{
			error = "texture header";
			return false;
		}
		raw += tl.RAWsize;
	}
	if (raw > z.header.MESH_PTR)
	{
		error = "textures";
		return false;
	}
	z.materials.assign(d.begin() + z.header.TEXTURE_PTR, d.begin() + raw);
	// Geometria PC: stanze (ID + blocco di Room_size bytes) e oggetti (blocchi di Object_size bytes)
	size_t q = z.header.MESH_PTR;
	uint32_t count = 0, size = 0;
	Get(d, q, count);
	q += 4;
	for (uint32_t r = 0; r < count; r++)
	{
		if (!Get(d, q + 4, size) || q + 4 + size > z.header.EOF_PTR)
		{
			error = "PC room geometry";
			return false;
		}
		q += 4 + (size_t)size;
	}
	Get(d, q, count);
	q += 4;
	for (uint32_t i = 0; i < count; i++)
	{
		if (!Get(d, q, size) || q + size > z.header.EOF_PTR)
		{
			error = "PC object geometry";
			return false;
		}
		q += size;
	}
	z.meshes.assign(d.begin() + z.header.MESH_PTR, d.begin() + q);
	// Fakes
	ZONE_FAKES_HEADER fh;
	Get(d, z.header.EOF_PTR, fh);
	for (uint32_t e = fh.P1_Fake_First; e; )
	{
		ZONE_FAKES_ELEMENT f;
		if (!Get(d, e, f) || z.fakes.size() > 100000)
		{
			error = "fakes";
			return false;
		}
		z.fakes.push_back(f);
		e = f.BegNext;
	}
	return true;
}

// Firma di contenuto di un materiale (record + textures degli slot letti dal gioco: nei tipi standard solo quelli dei
// loro bit; alcuni originali hanno textures anche negli slot che il tipo non usa)
string MaterialKey (const vector <char> &m, size_t index)
{
	ZONE_MATERIALS_HEADER h;
	memcpy(&h, m.data(), sizeof(h));
	ZONE_MATERIALS_LIST l;
	memcpy(&l, &m[sizeof(h) + sizeof(l) * index], sizeof(l));
	size_t headers = sizeof(h) + sizeof(ZONE_MATERIALS_LIST) * (size_t)h.nMaterials;
	stringstream key;
	key << l.TextureMode << " " << l.DoubleSided << " " << l.Unknown1;
	string out = key.str();
	int type = l.TextureMode & 0xFC;									// Slot letti dai tipi standard (diffuse, light, bump/env)
	bool standard = type < 0x80;
	bool used[4] = {!standard || (type & 0x04) != 0, !standard || (type & 0x10) != 0, !standard || (type & 0x48) != 0, !standard};
	int s = 0;
	for (int32_t t : {l.DiffuseID, l.ShadowMapID, l.BumpSpecID, l.FurID})
	{
		if (!used[s++])
		{
			out += "|x";
			continue;
		}
		if (t < 0 || (uint32_t)t >= h.nTextures)
		{
			out += "|-";
			continue;
		}
		size_t raw = headers + sizeof(ZONE_TEXTURE_LIST) * (size_t)h.nTextures;
		ZONE_TEXTURE_LIST tl;
		for (int32_t k = 0; k < t; k++)
		{
			memcpy(&tl, &m[headers + sizeof(tl) * k], sizeof(tl));
			raw += tl.RAWsize;
		}
		memcpy(&tl, &m[headers + sizeof(tl) * t], sizeof(tl));
		size_t n = tl.DXT == 21 ? (size_t)tl.Xsize * tl.Ysize * 4 : tl.RAWsize;
		stringstream tk;
		tk << "|" << tl.DXT << " " << tl.ColourBumpShadow << " " << tl.Xsize << " " << tl.Ysize << " " << (tl.DXT == 21 ? 0 : tl.Mips) << " ";
		out += tk.str() + string(m.begin() + raw, m.begin() + raw + min(n, (size_t)tl.RAWsize));
	}
	return out;
}


// Triangoli di ogni stanza ("room <ID>") e oggetto ("object <i>"): materiale (identificatore comune ai due file) + vertici
typedef map <string, map <string, vector <array <float, 12>>>> GEOMETRY;	// Stanza/oggetto -> triangolo senza UV -> UV dei 3 vertici


bool Geometry (const ZoneFile &z, map <string, unsigned int> &signatures, GEOMETRY &out, bool colors = true, bool materials = true)
{
	const vector <char> &m = z.materials, &g = z.meshes;
	ZONE_MATERIALS_HEADER mh;
	if (m.size() < sizeof(mh))
		return false;
	memcpy(&mh, m.data(), sizeof(mh));
	vector <unsigned int> sig(mh.nMaterials);
	for (uint32_t i = 0; i < mh.nMaterials; i++)
		sig[i] = signatures.emplace(MaterialKey(m, i), (unsigned int)signatures.size()).first->second;
	auto Block = [&](size_t b, const string &name)
	{
		uint32_t h[13];
		memcpy(h, &g[b], sizeof(h));
		size_t vs = b + 52, ss = vs + 40 * (size_t)h[3], es = ss + 2 * (size_t)h[5];
		auto VertexKey = [&](unsigned int v)
		{
			ZONE_MESH_VERTEX x;
			memcpy(&x, &g[vs + 40 * (size_t)v], sizeof(x));
			char buf[160];
			if (!colors)
				x.VC_red = x.VC_green = x.VC_blue = 0;
			snprintf(buf, sizeof(buf), "%.9g %.9g %.9g %d %d %d %d %d %d", x.X, x.Y, x.Z, x.Xn, x.Yn, x.Zn, x.VC_red, x.VC_green, x.VC_blue);
			return string(buf);
		};
		auto UV = [&](unsigned int v, float *out)
		{
			ZONE_MESH_VERTEX x;
			memcpy(&x, &g[vs + 40 * (size_t)v], sizeof(x));
			out[0] = x.U1;	out[1] = x.V1;	out[2] = x.U2;	out[3] = x.V2;
			for (int k = 0; k < 4; k++)											// NaN (in alcuni originali): valore fisso per l'ordinamento
				if (out[k] != out[k])
					out[k] = 3.0e38f;
		};
		map <string, vector <array <float, 12>>> &tris = out[name];
		for (uint32_t e = 0; e < h[7]; e++)
		{
			ZONE_MESH_ELEMENT el;
			memcpy(&el, &g[es + sizeof(el) * e], sizeof(el));
			vector <unsigned int> s(el.nElement_Indices);
			for (size_t i = 0; i < s.size(); i++)
			{
				uint16_t v;
				memcpy(&v, &g[ss + 2 * ((size_t)el.Offset + i)], 2);
				s[i] = v;
			}
			unsigned int material = !materials ? 0 : el.Material_Ref >= 0 && (size_t)el.Material_Ref < sig.size() ? sig[el.Material_Ref] : 0xFFFFFFFF;
			for (size_t i = 0; i + 2 < s.size(); i += (el.Draw_mode == 4 ? 3 : 1))
			{
				unsigned int a = s[i], bb = s[i + 1], c = s[i + 2];
				if (a == bb || bb == c || a == c)
					continue;
				array <unsigned int, 3> f = {c, bb, a};								// Faccia di Calculate_Faces
				if (el.Draw_mode == 5 && (el.Offset + i) % 2)
					f = {a, bb, c};
				array <string, 3> k = {VertexKey(f[0]), VertexKey(f[1]), VertexKey(f[2])};
				size_t first = 0;												// Rotazione minima (unica anche con vertici uguali)
				for (size_t r = 1; r < 3; r++)
					if (make_tuple(k[r], k[(r + 1) % 3], k[(r + 2) % 3]) < make_tuple(k[first], k[(first + 1) % 3], k[(first + 2) % 3]))
						first = r;
				array <float, 12> uv;
				for (int j = 0; j < 3; j++)
					UV(f[(first + j) % 3], &uv[4 * j]);
				rotate(k.begin(), k.begin() + first, k.end());
				tris[to_string(material) + "|" + k[0] + "|" + k[1] + "|" + k[2]].push_back(uv);
			}
		}
	};
	size_t o = 0;
	uint32_t count = 0, id = 0, size = 0;
	memcpy(&count, &g[o], 4);
	o += 4;
	for (uint32_t r = 0; r < count; r++)
	{
		memcpy(&id, &g[o], 4);
		memcpy(&size, &g[o + 4], 4);
		char name[32];
		snprintf(name, sizeof(name), "room 0x%08X", id);
		Block(o + 4, name);
		o += 4 + (size_t)size;
	}
	memcpy(&count, &g[o], 4);
	o += 4;
	for (uint32_t i = 0; i < count; i++)
	{
		memcpy(&size, &g[o], 4);
		Block(o, "object " + to_string(i));
		o += size;
	}
	return true;
}

}		// namespace


/*------------------------------------------------------------------------------------------------------------------
Fase 1: <LIVELLO>.Z<nn> estratto riscritto senza la geometria PS2 (vedi sopra).
------------------------------------------------------------------------------------------------------------------*/
bool ZONE_Write (const string &filename, vector <char> &data)
{
	ifstream in(TRAODLI_IO.folder_level + filename, ios::binary);
	// Senza il file del gioco la zona si costruisce da zero dalle scene (associazione zone del progetto): niente oggetti, solo le stanze
	const bool scratch = !in.is_open();
	vector <char> original;
	ZoneFile z;
	string error;
	if (scratch)
	{
		memset(&z.header, 0, sizeof(z.header));
		z.header.ZONE_ID = 0x20;
	}
	else
	{
		original.assign((istreambuf_iterator<char>(in)), istreambuf_iterator<char>());
		if (!Parse(original, z, error))
		{
			msg(msg::TGT::FILE_CONS, msg::TYP::WARN) << filename << ": " << error << ".";
			return false;
		}
	}
	// Fase 2: stanze, materiali, textures, oggetti e Fakes dalla scena di Maya (se esiste)
	ZONE_SCENE_RESULT scene;
	vector <bool> original_slots;
	for (const vector <char> &s : z.slots)
		original_slots.push_back(!s.empty());
	const char *zone_env = getenv("TRAODLI_ZONE");						// Debug: "repack" = solo la fase 1 (senza la scena)
	int from_scene = (zone_env && string(zone_env) == "repack" && !scratch) ? 0 : ZONE_FromScene(filename, z.materials, z.meshes, original_slots, scene);
	if (from_scene < 0)
		return false;
	if (scratch && from_scene == 0)
	{
		msg(msg::TGT::FILE_CONS, msg::TYP::ERR) << filename << ": there is no original zone file and the project has no zone scene for it (zone line of the PRJ).";
		return false;
	}
	if (scratch)
		msg(msg::TGT::FILE_CONS, msg::TYP::LOG) << filename << ": no original file, built from the project.";
	bool objects_rebuilt = from_scene > 0 && scene.objects;
	if (from_scene > 0)
	{
		z.rooms = scene.rooms;
		z.materials = scene.materials;
		z.meshes = scene.meshes;
		z.fakes = scene.fakes;
		if (objects_rebuilt)
		{
			z.slots = scene.slots;
			z.infos = scene.infos;
			z.collisions = scene.collisions;
		}
		for (const ZONE_FAKES_ELEMENT &f : z.fakes)
			if (f.Fake_List_Index >= z.slots.size() || z.slots[f.Fake_List_Index].empty())
			{
				msg(msg::TGT::FILE_CONS, msg::TYP::ERR) << filename << ": fake of object slot " << f.Fake_List_Index << ", which is empty or does not exist.";
				return false;
			}
	}

	// Variante di debug (TRAODLI_ZONE): "keeprooms" conserva la geometria PS2 delle stanze (stessi offset), "keepobjects"
	// conserva quella degli oggetti (sezione copiata e puntatori rilocati), altrimenti tolte entrambe
	const char *mode_env = getenv("TRAODLI_ZONE");
	string mode = mode_env ? mode_env : "";
	bool keep_rooms = mode == "keeprooms", keep_objects = mode == "keepobjects" && !objects_rebuilt;
	ZONE_HEADER h = z.header;
	data.assign(0x20, 0);
	if (keep_rooms)
		data.assign(original.begin(), original.begin() + z.header.PS2_OBJ_PTR);
	else
	{
	// Stanze PS2: tabella + un header vuoto per stanza
	Append(data, (uint32_t)z.rooms.size());
	size_t table = data.size();
	data.resize(table + 8 * z.rooms.size(), 0);
	Align(data, 16);
	for (size_t r = 0; r < z.rooms.size(); r++)
	{
		ZONE_PS2_ROOM_ENTRY e;
		e.RoomID = z.rooms[r];
		e.Offset = (uint32_t)data.size();
		Put(data, table + 8 * r, e);
		ZONE_PS2_ROOM_HEADER rh;
		rh.nBatches = 0;
		rh.null1 = 0;
		rh.BATCHES_PTR = rh.BATCHES_PTR2 = (uint32_t)data.size() + sizeof(rh);	// Lista vuota subito dopo
		Append(data, rh);
	}
	}
	Align(data, 16);

	// Oggetti
	if (keep_objects)
	{
		while (data.size() % 16 != z.header.PS2_OBJ_PTR % 16)
			data.push_back(0);
		h.PS2_OBJ_PTR = (uint32_t)data.size();
		uint32_t delta = h.PS2_OBJ_PTR - z.header.PS2_OBJ_PTR, base = z.header.PS2_OBJ_PTR;
		vector <char> region(original.begin() + base, original.begin() + z.header.TEXTURE_PTR);
		auto Fix = [&](size_t at)										// Offset assoluto all'offset at (del file originale)
		{
			uint32_t v;
			memcpy(&v, &region[at - base], 4);
			if (v != 0 && v != 0xFFFFFFFF)
				v += delta;
			memcpy(&region[at - base], &v, 4);
		};
		size_t slots = base + sizeof(ZONE_PS2_OBJ_HEADER);
		for (size_t s = 0; s < z.slots.size(); s++)
			Fix(slots + 4 * s);
		size_t infos = slots + 4 * z.slots.size();
		set <uint32_t> lists, nodes;
		for (size_t i = 0; i < z.infos.size(); i++)
		{
			const ZONE_OBJECT_INFO &info = z.infos[i];
			size_t at = infos + sizeof(ZONE_OBJECT_INFO) * i;
			Fix(at + offsetof(ZONE_OBJECT_INFO, DATA_PTR));
			Fix(at + offsetof(ZONE_OBJECT_INFO, CollisionPtr));
			if (!(info.Flags & ZONE_MESHFLAG_COLLISION) && info.nBatches && info.DATA_PTR >= base && info.DATA_PTR + 4 * info.nBatches <= z.header.TEXTURE_PTR)
				lists.insert(info.DATA_PTR);
			if ((info.Flags & ZONE_MESHFLAG_COLLISION) && info.CollisionPtr >= base && info.CollisionPtr + sizeof(ZONE_OBJECT_COLLISION) <= z.header.TEXTURE_PTR)
				nodes.insert(info.CollisionPtr);
		}
		for (size_t i = 0; i < z.infos.size(); i++)						// Liste dei lotti PS2 (una volta per lista)
		{
			const ZONE_OBJECT_INFO &info = z.infos[i];
			if (lists.count(info.DATA_PTR))
			{
				for (uint32_t b = 0; b < info.nBatches; b++)
					Fix(info.DATA_PTR + 4 * b);
				lists.erase(info.DATA_PTR);
			}
		}
		for (uint32_t n : nodes)
		{
			Fix(n + offsetof(ZONE_OBJECT_COLLISION, TLIST_PTR));
			Fix(n + offsetof(ZONE_OBJECT_COLLISION, TRIANGLES_PTR));
		}
		data.insert(data.end(), region.begin(), region.end());
	}
	else
	{
	h.PS2_OBJ_PTR = (uint32_t)data.size();
	ZONE_PS2_OBJ_HEADER oh;
	oh.nObjects = (uint32_t)z.infos.size();
	oh.nSlots = (uint32_t)z.slots.size();
	Append(data, oh);
	size_t slot_table = data.size();
	data.resize(slot_table + 4 * z.slots.size(), 0);
	size_t info_table = data.size();
	data.resize(info_table + sizeof(ZONE_OBJECT_INFO) * z.infos.size(), 0);
	Align(data, 16);
	for (size_t s = 0; s < z.slots.size(); s++)
	{
		uint32_t ptr = 0xFFFFFFFF;
		if (!z.slots[s].empty())
		{
			Align(data, 16);
			ptr = (uint32_t)data.size();
			data.insert(data.end(), z.slots[s].begin(), z.slots[s].end());
		}
		Put(data, slot_table + 4 * s, ptr);
	}
	Align(data, 16);
	uint32_t no_batches = (uint32_t)data.size();						// Lista dei lotti PS2 vuota (parola 0)
	data.resize(data.size() + 16, 0);
	for (size_t i = 0; i < z.infos.size(); i++)
	{
		ZONE_OBJECT_INFO info = z.infos[i];
		info.nBatches = 0;
		info.DATA_PTR = no_batches;
		if (!z.collisions[i].empty())
		{
			Align(data, 16);
			uint32_t at = (uint32_t)data.size();
			vector <char> block = z.collisions[i];
			ZONE_OBJECT_COLLISION node;
			memcpy(&node, block.data(), sizeof(node));
			node.TRIANGLES_PTR = at + sizeof(node);
			node.TLIST_PTR = node.TRIANGLES_PTR + sizeof(CLN_TRIANGLE) * node.nTriangles;
			memcpy(block.data(), &node, sizeof(node));
			data.insert(data.end(), block.begin(), block.end());
			info.DATA_PTR = info.CollisionPtr = at;					// Nelle collisioni CollisionPtr = DATA_PTR
		}
		else
			info.CollisionPtr = 0;
		Put(data, info_table + sizeof(ZONE_OBJECT_INFO) * i, info);
	}
	}
	Align(data, 16);

	// Materiali e geometria PC
	h.TEXTURE_PTR = (uint32_t)data.size();
	data.insert(data.end(), z.materials.begin(), z.materials.end());
	Align(data, 16);
	h.MESH_PTR = (uint32_t)data.size();
	data.insert(data.end(), z.meshes.begin(), z.meshes.end());
	Align(data, 16);

	// Fakes
	h.EOF_PTR = (uint32_t)data.size();
	ZONE_FAKES_HEADER fh;
	memset(&fh, 0, sizeof(fh));
	uint32_t first = h.EOF_PTR + sizeof(fh);
	if (!z.fakes.empty())
	{
		fh.P1_Fake_First = first;
		fh.P1_Fake_Last = first + (uint32_t)(sizeof(ZONE_FAKES_ELEMENT) * (z.fakes.size() - 1));
	}
	Append(data, fh);
	for (size_t f = 0; f < z.fakes.size(); f++)
	{
		ZONE_FAKES_ELEMENT e = z.fakes[f];
		e.BegPrev = f ? first + (uint32_t)(sizeof(ZONE_FAKES_ELEMENT) * (f - 1)) : 0;
		e.BegNext = f + 1 < z.fakes.size() ? first + (uint32_t)(sizeof(ZONE_FAKES_ELEMENT) * (f + 1)) : 0;
		Append(data, e);
	}
	Align(data, 2048);
	memcpy(data.data(), &h, sizeof(h));
	msg(msg::TGT::FILE_CONS, msg::TYP::LOG) << filename << ": PS2 geometry removed" << (keep_rooms ? " (rooms kept)" : keep_objects ? " (objects kept)" : "") << " (" << original.size() << " -> " << data.size() << " bytes).";
	return true;
}


namespace {

// Triangoli di una stanza o mesh in due file: triangoli dell'originale non trovati (UV con tolleranza relativa 1e-6:
// TRAODLE le scrive con 7 cifre significative)
size_t CompareTriangles (map <string, vector <array <float, 12>>> x, map <string, vector <array <float, 12>>> y, size_t &na, size_t &nb)
{
	size_t missing = 0;
	na = nb = 0;
	set <string> keys;
	for (const auto &t : x) keys.insert(t.first);
	for (const auto &t : y) keys.insert(t.first);
	for (const string &k : keys)
	{
		vector <array <float, 12>> &p = x[k], &q = y[k];
		na += p.size();
		nb += q.size();
		if (p.size() != q.size())
		{
			missing += p.size() > q.size() ? p.size() - q.size() : 0;
			continue;
		}
		sort(p.begin(), p.end());
		sort(q.begin(), q.end());
		for (size_t i = 0; i < p.size(); i++)
			for (int j = 0; j < 12; j++)
				if (fabs(p[i][j] - q[i][j]) > 1e-6f * max(1.0f, fabs(p[i][j])))
				{
					missing++;
					break;
				}
	}
	return missing;
}


// Mesh di uno slot nell'ordine della lista di comandi con la trasformazione del loro nodo (come la pila del gioco)
vector <pair <int, ZONE_M44>> SlotMeshes (const vector <char> &list)
{
	vector <pair <int, ZONE_M44>> out;
	vector <ZONE_M44> stack;
	ZONE_M44 current, parent;
	for (size_t q = 32; q + 4 <= list.size(); )
	{
		int32_t c;
		memcpy(&c, &list[q], 4);
		q += 4;
		if (c == -1)
			break;
		if (c == -2)
		{
			stack.push_back(current);
			parent = current;
		}
		else if (c == -3)
		{
			if (!stack.empty())
			{
				current = stack.back();
				stack.pop_back();
			}
			parent = stack.empty() ? ZONE_M44() : stack.back();
		}
		else if (c == -4 && q + 24 <= list.size())
		{
			float v[6], f[16];
			memcpy(v, &list[q], 24);
			CHR_EulerMatrix(v[3], v[4], v[5], f);
			ZONE_M44 local;
			for (int i = 0; i < 16; i++)
				local.m[i] = f[i];
			local.m[12] = v[0];	local.m[13] = v[1];	local.m[14] = v[2];
			current = ZONE_Mul(local, parent);
			q += 24;
		}
		else if (c >= 0)
		{
			out.push_back(make_pair((int)c, current));
			q += 12;
		}
	}
	return out;
}


// Triangoli di una collisione (vertici nelle coordinate dell'oggetto) con l'attributo ridotto ai materiali di TRAODLE
struct ColTri { float v[3][3]; uint32_t attribute; };

vector <ColTri> CollisionTriangles (const vector <char> &block)
{
	vector <ColTri> out;
	if (block.size() < sizeof(ZONE_OBJECT_COLLISION))
		return out;
	ZONE_OBJECT_COLLISION node;
	memcpy(&node, block.data(), sizeof(node));
	for (uint32_t i = 0; i < node.nTriangles && sizeof(node) + sizeof(CLN_TRIANGLE) * (i + 1) <= block.size(); i++)
	{
		CLN_TRIANGLE t;
		memcpy(&t, &block[sizeof(node) + sizeof(t) * i], sizeof(t));
		const float a[3] = {t.v1a, t.v2a, t.v3a}, b[3] = {t.v1b, t.v2b, t.v3b}, n[3] = {t.vecX, t.vecY, t.vecZ};
		int ia = t.MissingAxis == 1 ? 1 : 0, ib = t.MissingAxis == 3 ? 1 : 2, im = (int)t.MissingAxis - 1;
		if (im < 0 || im > 2 || n[im] == 0)
			continue;
		ColTri c;
		for (int k = 0; k < 3; k++)
		{
			c.v[k][ia] = a[k] * 1024;
			c.v[k][ib] = b[k] * 1024;
			c.v[k][im] = -(t.ConstValue + n[ia] * a[k] + n[ib] * b[k]) / n[im] * 1024;
		}
		string name = "COLMAT_" + toUpper(CLN_GetAttributeName(t.attribute & 0xFF, (t.attribute >> 8) & 0x3, (t.attribute >> 10) & 0xFFF));
		c.attribute = CLN_GetAttributeFromMaterial(name);
		out.push_back(c);
	}
	return out;
}


// Triangoli dell'originale senza un triangolo uguale (stesso attributo, vertici entro 0.1, in qualunque rotazione)
size_t CompareCollisions (const vector <ColTri> &x, const vector <ColTri> &y)
{
	vector <bool> used(y.size(), false);
	size_t missing = 0;
	for (const ColTri &p : x)
	{
		bool found = false;
		for (size_t j = 0; j < y.size() && !found; j++)
		{
			if (used[j] || y[j].attribute != p.attribute)
				continue;
			for (int r = 0; r < 3 && !found; r++)
			{
				bool same = true;
				for (int k = 0; k < 3 && same; k++)
					for (int c = 0; c < 3 && same; c++)
						same = fabs(p.v[k][c] - y[j].v[(k + r) % 3][c]) <= 0.1f;
				if (same)
					found = used[j] = true;
			}
		}
		missing += !found;
	}
	return missing;
}

}		// namespace


/*------------------------------------------------------------------------------------------------------------------
Confronto dei dati letti dal gioco PC:
- ID delle stanze, geometria PC e materiali per contenuto delle stanze (triangoli con vertici - posizione, UV, normale,
  colore; non tangenti e binormali, ricalcolate - e materiale: record e textures dei suoi slot);
- oggetti per slot: bounding box (entro 0.5) e W della lista di comandi, mesh nell'ordine dei comandi (il gioco vi accede
  per posizione) con la trasformazione del loro nodo, ZONE_OBJECT_INFO (Hash, Flags, AliasHash con ZONE_MESHFLAG_ALIAS,
  nBroken, box entro 0.5, collisione legata per posizione nello slot; non i puntatori, i campi PS2, pPCData, pad, e
  BaseIndex, che conta solo per la geometria), geometria della mesh (della mesh base per le copie) come le stanze,
  collisioni come triangoli (entro 0.1, attributi ridotti ai materiali di TRAODLE). Le mesh che differiscono solo nei
  vertex color sono contate a parte (slot presi dalla scena di un'altra zona: illuminazione di quella zona). Mesh fuori
  dagli slot per Hash;
- Fakes (senza BegPrev / BegNext, pRef, segno di rot.y; box entro 0.01).
------------------------------------------------------------------------------------------------------------------*/
bool ZONE_Compare (const string &filename, const vector <char> &original, const vector <char> &rebuilt)
{
	ZoneFile a, b;
	string error;
	if (!Parse(original, a, error) || !Parse(rebuilt, b, error))
	{
		msg(msg::TGT::FILE_CONS, msg::TYP::WARN) << filename << ": cannot parse (" << error << ").";
		return false;
	}
	vector <string> errors;
	if (multiset <uint32_t>(a.rooms.begin(), a.rooms.end()) != multiset <uint32_t>(b.rooms.begin(), b.rooms.end()))
		errors.push_back("room table");
	map <string, unsigned int> signatures;
	GEOMETRY ga, gb, ga_nc, gb_nc, ga_nm, gb_nm, ga_n, gb_n;					// Completa, senza vertex color, senza materiali, senza entrambi
	if (!Geometry(a, signatures, ga) || !Geometry(b, signatures, gb) || !Geometry(a, signatures, ga_nc, false) || !Geometry(b, signatures, gb_nc, false)
		|| !Geometry(a, signatures, ga_nm, true, false) || !Geometry(b, signatures, gb_nm, true, false)
		|| !Geometry(a, signatures, ga_n, false, false) || !Geometry(b, signatures, gb_n, false, false))
	{
		errors.push_back("PC geometry (cannot decode)");
		for (const string &e : errors)
			msg(msg::TGT::FILE_CONS, msg::TYP::WARN) << filename << ": different " << e << ".";
		return false;
	}

	// Stanze
	unsigned int shown = 0;
	for (const auto &x : ga)
		if (x.first.compare(0, 5, "room ") == 0)
		{
			size_t na, nb, missing = CompareTriangles(x.second, gb[x.first], na, nb), na2, nb2;
			string why;														// Cosa differisce nei triangoli non trovati
			if (!CompareTriangles(ga_nm[x.first], gb_nm[x.first], na2, nb2) && na2 == nb2)
				why = ": only their materials";
			else if (!CompareTriangles(ga_nc[x.first], gb_nc[x.first], na2, nb2) && na2 == nb2)
				why = ": only their vertex colors";
			else if (!CompareTriangles(ga_n[x.first], gb_n[x.first], na2, nb2) && na2 == nb2)
				why = ": their materials and vertex colors";
			if ((missing || na != nb) && shown++ < 5)
				errors.push_back(x.first + " (" + to_string(na) + " / " + to_string(nb) + " triangles, " + to_string(missing) + " original triangles not found"
					+ why + ")");
		}

	// Oggetti per slot
	size_t slots = max(a.slots.size(), b.slots.size());
	unsigned int slot_errors = 0, color_only = 0;
	auto Effective = [](const ZoneFile &z, int i) { return z.infos[i].BaseIndex < z.infos.size() ? (int)z.infos[i].BaseIndex : i; };
	auto SameBox = [](const float *p, const float *q) {
		for (int k = 0; k < 3; k++)
			if (fabs(p[k] - q[k]) > 0.5f + 1e-4f * fabs(p[k]))
				return false;
		return true;
	};
	function <string (int, int, bool)> MeshDifference = [&](int i, int j, bool links) -> string
	{
		const ZONE_OBJECT_INFO &x = a.infos[i], &y = b.infos[j];
		if (x.Hash != y.Hash)
			return "hash";
		if (x.Flags != y.Flags)
			return "flags";
		if ((x.Flags & ZONE_MESHFLAG_ALIAS) && x.ParentHash != y.ParentHash)
			return "alias hash";
		if (x.Unknown2 != y.Unknown2)
			return "nBroken";
		if (!SameBox(&x.Xmin, &y.Xmin) || !SameBox(&x.Xmax, &y.Xmax))
			return "bounding box";
		bool la = x.CollisionIndex < a.infos.size(), lb = y.CollisionIndex < b.infos.size();
		if (la != lb)															// Collisione legata (anche di un altro slot): contenuto
			return "collision link";
		if (links && la && !MeshDifference(x.CollisionIndex, y.CollisionIndex, false).empty())
			return "linked collision";
		if (x.Flags & ZONE_MESHFLAG_COLLISION)
		{
			vector <ColTri> p = CollisionTriangles(a.collisions[i]), q = CollisionTriangles(b.collisions[j]);
			if (p.size() != q.size() || CompareCollisions(p, q))
				return "collision triangles (" + to_string(p.size()) + " / " + to_string(q.size()) + ")";
			return "";
		}
		string ka = "object " + to_string(Effective(a, i)), kb = "object " + to_string(Effective(b, j));
		size_t na, nb;
		if (!CompareTriangles(ga[ka], gb[kb], na, nb) && na == nb)
			return "";
		if (!CompareTriangles(ga_nc[ka], gb_nc[kb], na, nb) && na == nb)
		{
			color_only++;
			return "";
		}
		if (!CompareTriangles(ga_nm[ka], gb_nm[kb], na, nb) && na == nb)
			return "materials";
		if (!CompareTriangles(ga_n[ka], gb_n[kb], na, nb) && na == nb)
			return "materials and vertex colors";
		return "geometry (" + to_string(na) + " / " + to_string(nb) + " triangles)";
	};
	for (size_t s = 0; s < slots; s++)
	{
		bool ea = s >= a.slots.size() || a.slots[s].empty(), eb = s >= b.slots.size() || b.slots[s].empty();
		string difference;
		if (ea != eb)
			difference = ea ? "not empty" : "empty";
		else if (!ea)
		{
			const vector <char> &la = a.slots[s], &lb = b.slots[s];
			float boxa[8], boxb[8];
			memcpy(boxa, la.data(), 32);
			memcpy(boxb, lb.data(), 32);
			vector <pair <int, ZONE_M44>> ma = SlotMeshes(la), mb = SlotMeshes(lb);
			if (ma.size() != mb.size())
				difference = to_string(ma.size()) + " / " + to_string(mb.size()) + " meshes";
			else if (memcmp(&boxa[3], &boxb[3], 4) != 0 || memcmp(&boxa[7], &boxb[7], 4) != 0)
				difference = "W of the bounding box";
			else if (!SameBox(boxa, boxb) || !SameBox(&boxa[4], &boxb[4]))
				difference = "bounding box";
			for (size_t k = 0; k < ma.size() && difference.empty(); k++)
			{
				bool node = true;
				for (int e = 0; e < 16; e++)
					node &= fabs(ma[k].second.m[e] - mb[k].second.m[e]) <= (e >= 12 ? 0.05 + 1e-5 * fabs(ma[k].second.m[e]) : 1e-4);
				if (!node)
					difference = "transformation of mesh " + to_string(k);
				else if ((size_t)ma[k].first >= a.infos.size() || (size_t)mb[k].first >= b.infos.size())
					difference = "mesh index of mesh " + to_string(k);
				else
				{
					string d = MeshDifference(ma[k].first, mb[k].first, true);
					if (!d.empty())
						difference = d + " of mesh " + to_string(k);
				}
			}
		}
		if (!difference.empty())
		{
			msg(msg::TGT::FILE, msg::TYP::LOG) << filename << ": object slot " << s << ": different " << difference << ".";
			if (slot_errors++ < 5)
				errors.push_back("object slot " + to_string(s) + ": " + difference);
		}
	}
	if (slot_errors > 5)
		errors.push_back(to_string(slot_errors) + " object slots in total");

	// Mesh fuori dagli slot (per Hash)
	auto Outside = [](const ZoneFile &z)
	{
		set <int> used;
		for (const vector <char> &l : z.slots)
			if (!l.empty())
				for (const pair <int, ZONE_M44> &m : SlotMeshes(l))
					used.insert(m.first);
		multimap <uint32_t, int> out;
		for (size_t i = 0; i < z.infos.size(); i++)
			if (!used.count((int)i))
				out.emplace(z.infos[i].Hash, (int)i);
		return out;
	};
	multimap <uint32_t, int> oa = Outside(a), ob = Outside(b);
	if (oa.size() != ob.size())
		errors.push_back("meshes outside the object slots (" + to_string(oa.size()) + " / " + to_string(ob.size()) + ")");
	else
		for (auto x = oa.begin(), y = ob.begin(); x != oa.end(); ++x, ++y)
		{
			string d = x->first != y->first ? string("hash") : MeshDifference(x->second, y->second, true);
			if (!d.empty())
			{
				errors.push_back("mesh " + to_string(x->second) + " outside the object slots: " + d);
				break;
			}
		}
	if (color_only)
		msg(msg::TGT::FILE_CONS, msg::TYP::LOG) << filename << ": " << color_only << " object meshes differ only in the vertex colors (object slots taken from the scene of another zone: lighting of that zone).";
	if (a.fakes.size() != b.fakes.size())
		errors.push_back("number of fakes");
	else
		for (size_t f = 0; f < a.fakes.size(); f++)
		{
			// Senza i puntatori, pRef (valore casuale negli originali) e il segno di rot.y (0 o -0.0); bounding box (misurato
			// sulle mesh) con tolleranza
			ZONE_FAKES_ELEMENT x = a.fakes[f], y = b.fakes[f];
			bool bb = true;
			for (int k = 0; k < 3; k++)
				for (const float *p : {&x.BB_Xmin, &x.BB_Xmax})
				{
					size_t o = (const char*)(p + k) - (const char*)&x;
					float u, v;
					memcpy(&u, (const char*)&x + o, 4);
					memcpy(&v, (const char*)&y + o, 4);
					bb &= fabs(u - v) <= 0.01f + 1e-5f * fabs(u);
					memset((char*)&x + o, 0, 4);
					memset((char*)&y + o, 0, 4);
				}
			for (ZONE_FAKES_ELEMENT *e : {&x, &y})
			{
				e->BegPrev = e->BegNext = e->BegPrev2 = 0;
				if (e->Unknown3 == 0x80000000)
					e->Unknown3 = 0;
			}
			if (!bb || memcmp(&x, &y, sizeof(x)) != 0)
			{
				errors.push_back("fake " + to_string(f));
				break;
			}
		}
	for (const string &e : errors)
		msg(msg::TGT::FILE_CONS, msg::TYP::WARN) << filename << ": different " << e << ".";
	return errors.empty();
}
