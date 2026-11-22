#include "stdafx.h"
#include "Classes.h"
#include "AOD_HashNames.h"
#include "MA/MA_Scene.h"
#include "TRAOD/CHR/CHR_Struct.h"
#include "TRAOD/CHR/CHR_Functions.h"


/*------------------------------------------------------------------------------------------------------------------
Matrice di rotazione (vettore riga) degli angoli XYZ di Maya in gradi: Rx * Ry * Rz.
------------------------------------------------------------------------------------------------------------------*/
void CHR_EulerMatrix (float rx, float ry, float rz, float m[16])
{
	const double k = 3.14159265358979323846 / 180;
	double cx = cos(rx * k), sx = sin(rx * k), cy = cos(ry * k), sy = sin(ry * k), cz = cos(rz * k), sz = sin(rz * k);
	double r[3][3] = {{cy * cz, cy * sz, -sy}, {sx * sy * cz - cx * sz, sx * sy * sz + cx * cz, sx * cy}, {cx * sy * cz + sx * sz, cx * sy * sz - sx * cz, cx * cy}};
	for (int i = 0; i < 16; i++)
		m[i] = (i % 5 == 0) ? 1.0f : 0.0f;
	for (int i = 0; i < 3; i++)
		for (int j = 0; j < 3; j++)
			m[4 * i + j] = (float)r[i][j] + 0.0f;					// + 0: niente -0 (sin(0) negato)
}


/*------------------------------------------------------------------------------------------------------------------
Oggetto animato (CHR "NODE", formato in CHR_Struct.h) dalla scena Characters\<NOME>.MA di TRAODLE: un gruppo per nodo
con l'attributo chrNode (indice del nodo), chrNodeName, chrNodeHash, chrNodeFlags, eventuale chrNodeRaw (byte del
nome com'e' nel file: residui dopo lo 0 o nome senza terminatore) e rotateOrient (matrice esatta, se non identita');
pivot dai pivot di Maya (.rp .sp .rpt .spt). Senza rotateOrient il rotate axis (.ra) viene convertito in matrice.
------------------------------------------------------------------------------------------------------------------*/
static bool CHR_WriteNode (const MA_SCENE &scene, const string &filename, vector <char> &data)
{
	map <int, const MA_NODE*> nodes;
	for (const MA_NODE &n : scene.nodes)
		if (n.Has("chrNode"))
			nodes[n.Int("chrNode")] = &n;
	if (nodes.empty())
		return false;
	data.assign(sizeof(CHR_NODE_HEADER), 0);
	for (auto &it : nodes)
	{
		const MA_NODE &n = *it.second;
		string raw;
		if (n.Has("chrNodeRaw"))
		{
			string hex = n.Str("chrNodeRaw");
			for (size_t i = 0; i + 1 < hex.size(); i += 2)
				raw.push_back((char)strtoul(hex.substr(i, 2).c_str(), nullptr, 16));
		}
		else
		{
			raw = n.Str("chrNodeName");
			raw.resize((raw.size() + 4) / 4 * 4, '\0');
		}
		CHR_NODE_DATA d;
		memset(&d, 0, sizeof(d));
		string name = n.Str("chrNodeName");
		d.Hash = n.Has("chrNodeHash") ? AOD_NodeHash(n.Str("chrNodeHash")) : AOD_Hash(name, false);
		AOD_RegisterName(name, d.Hash);
		d.Flags = (uint32_t)n.Int("chrNodeFlags");
		float v[3];
		auto Pivot = [&](const char *attr, float *out) { if (!n.Vec3(attr, out[0], out[1], out[2])) out[0] = out[1] = out[2] = 0; };
		Pivot("rp", d.RotatePivot);
		Pivot("sp", d.ScalePivot);
		Pivot("rpt", d.RotatePivotTranslate);
		Pivot("spt", d.ScalePivotTranslate);
		vector <float> orient = n.Floats("rotateOrient");
		if (orient.size() == 16)
			memcpy(d.RotateOrient, orient.data(), sizeof(d.RotateOrient));
		else if (n.Vec3("ra", v[0], v[1], v[2]))
			CHR_EulerMatrix(v[0], v[1], v[2], d.RotateOrient);
		else
			CHR_EulerMatrix(0, 0, 0, d.RotateOrient);
		uint32_t length = raw.size();
		data.insert(data.end(), reinterpret_cast<char*>(&length), reinterpret_cast<char*>(&length) + 4);
		data.insert(data.end(), raw.begin(), raw.end());
		data.insert(data.end(), reinterpret_cast<char*>(&d), reinterpret_cast<char*>(&d) + sizeof(d));
	}
	CHR_NODE_HEADER header;
	header.Magic = CHR_NODE_MAGIC;
	header.Size = (uint32_t)data.size();								// Fine dell'ultimo nodo (offset dall'inizio del file)
	header.nNodes = nodes.size();
	memcpy(data.data(), &header, sizeof(header));
	data.resize((data.size() + 2047) / 2048 * 2048, 0);					// Negli originali il resto e' memoria del builder
	return true;
}


bool CHR_Write (const string &filename, vector <char> &data)
{
	string name = filename.substr(0, filename.find('.'));
	string path = TRAODLI_IO.folder_level + "Characters\\" + name + ".MA";
	MA_SCENE scene;
	if (!scene.Load(path))
	{
		msg(msg::TGT::FILE_CONS, msg::TYP::WARN) << filename << ": " << path << " not found.";
		return false;
	}
	if (CHR_WriteNode(scene, filename, data))
		return true;
	return CHR_WriteCharacter(scene, name, data);
}


/*------------------------------------------------------------------------------------------------------------------
Confronto degli oggetti animati: header e nodi fino alla fine dell'ultimo nodo (CHR_NODE_HEADER.Size); il resto del
file negli originali e' memoria del builder.
------------------------------------------------------------------------------------------------------------------*/
bool CHR_Compare (const string &filename, const vector <char> &original, const vector <char> &rebuilt)
{
	if (original.size() < sizeof(CHR_NODE_HEADER) || rebuilt.size() < sizeof(CHR_NODE_HEADER))
		return false;
	CHR_NODE_HEADER a, b;
	memcpy(&a, original.data(), sizeof(a));
	memcpy(&b, rebuilt.data(), sizeof(b));
	if (a.Magic == 0)
		return CHR_CompareCharacter(filename, original, rebuilt);
	if (a.Magic != CHR_NODE_MAGIC)
		return false;
	if (a.Size != b.Size || a.nNodes != b.nNodes || a.Size > original.size() || b.Size > rebuilt.size())
	{
		msg(msg::TGT::FILE_CONS, msg::TYP::WARN) << filename << ": " << a.nNodes << " nodes (" << a.Size << " bytes) in the original, " << b.nNodes << " (" << b.Size << ") rebuilt.";
		return false;
	}
	for (size_t i = 0; i < a.Size; i++)
		if (original[i] != rebuilt[i])
		{
			msg(msg::TGT::FILE_CONS, msg::TYP::WARN) << filename << ": first difference at offset 0x" << hex << uppercase << i << dec << ".";
			return false;
		}
	return original.size() == rebuilt.size();
}
