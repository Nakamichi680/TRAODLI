#include "stdafx.h"
#include "Classes.h"
#include "Misc_Functions.h"
#include "MA/MA_Classes.h"
#include "MA/MA_Functions.h"
#include "TRAOD/CLN/CLN_Struct.h"
#include "TRAOD/CLN/CLN_Functions.h"
#include "TRAOD/PRJ/PRJ_Project.h"
#include "MATH/math_Functions.h"
#include <functional>
#include <set>


/*------------------------------------------------------------------------------------------------------------------
Triangolo degenere: area nulla (vertici allineati o coincidenti, seno dell'angolo tra i lati < 1e-6). Non ha effetto
sulle collisioni e il suo piano non e' definito: non viene esportato (i file originali ne contengono alcuni).
------------------------------------------------------------------------------------------------------------------*/
bool CLN_IsDegenerate (const float p1[3], const float p2[3], const float p3[3])
{
	double ax = p2[0] - p1[0], ay = p2[1] - p1[1], az = p2[2] - p1[2];
	double bx = p3[0] - p1[0], by = p3[1] - p1[1], bz = p3[2] - p1[2];
	double cx = ay * bz - az * by, cy = az * bx - ax * bz, cz = ax * by - ay * bx;
	double cross = sqrt(cx * cx + cy * cy + cz * cz);
	double la = ax * ax + ay * ay + az * az, lb = bx * bx + by * by + bz * bz;
	return !(cross > 1e-6 * sqrt(la * lb));
}


// Set di collisioni dal nome della mesh: <LIVELLO>_CollisionMap_Set<N> (il parser MA scrive i nomi in maiuscolo); senza suffisso 0.
// Usato solo da Export_COLLISIONS (layer di una scena qualsiasi): i livelli leggono i set dal file di progetto (CLN_Write)
static unsigned int CLN_SetOfMesh (const string &name)
{
	string up = toUpper(name);
	if (up.size() > 5 && up.compare(up.size() - 5, 5, "SHAPE") == 0)				// Nome della shape: <transform>Shape
		up.erase(up.size() - 5);
	size_t p = up.rfind("_SET");
	if (p == string::npos || p + 4 >= up.size())
		return 0;
	for (size_t k = p + 4; k < up.size(); k++)
		if (!isdigit((unsigned char)up[k]))
			return 0;
	return (unsigned int)atoi(up.c_str() + p + 4);
}


static const Transform *CLN_FindTransform (const MA_IMPORT &MA, const string &name)
{
	for (const Transform &t : MA.Transform)
		if (t.name == name)
			return &t;
	return nullptr;
}


// MA_ApplyTransformsToMesh applica solo il transform diretto della mesh: qui quelli dei gruppi sopra di lui (il gruppo del set)
static void CLN_ApplyAncestors (MA_IMPORT &MA, unsigned int m)
{
	const Transform *t = CLN_FindTransform(MA, MA.Mesh[m].parent);
	for (int guard = 0; t && !t->parent.empty() && guard < 64; guard++)
	{
		const Transform *a = CLN_FindTransform(MA, t->parent);
		if (!a)
			break;
		for (unsigned int v = 0; v < MA.Mesh[m].X.size(); v++)
		{
			MA.Mesh[m].X[v] *= a->sX;
			MA.Mesh[m].Y[v] *= a->sY;
			MA.Mesh[m].Z[v] *= a->sZ;
			vec3 position(MA.Mesh[m].X[v], MA.Mesh[m].Y[v], MA.Mesh[m].Z[v]);
			position = RotateEulerXYZ(position, a->rX, a->rY, a->rZ);
			MA.Mesh[m].X[v] = position.x + a->tX;
			MA.Mesh[m].Y[v] = position.y + a->tY;
			MA.Mesh[m].Z[v] = position.z + a->tZ;
		}
		t = a;
	}
}


// La mesh sta nel gruppo (o e' il gruppo stesso: il transform che la contiene); group in maiuscolo
static bool CLN_InGroup (const MA_IMPORT &MA, const Mesh &mesh, const string &group)
{
	string current = mesh.parent;
	for (int guard = 0; !current.empty() && guard < 64; guard++)
	{
		if (toUpper(current) == group)
			return true;
		const Transform *t = CLN_FindTransform(MA, current);
		if (!t)
			break;
		current = t->parent;
	}
	return false;
}


// Triangoli delle mesh scelte da set_of (set di collisioni della mesh, -1 = ignorata) di una scena gia' letta
static void CLN_Collect (MA_IMPORT &MA, const function <int (const Mesh &)> &set_of, vector <AOD_CollisionTriangle> &AllTriangles)
{
	for (unsigned int m = 0; m < MA.Mesh.size(); m++)
	{
		int set = set_of(MA.Mesh[m]);
		if (set < 0)
			continue;
		MA_ApplyTransformsToMesh(MA, m);				// Points, scalature, rotazioni e traslazioni del transform della mesh
		CLN_ApplyAncestors(MA, m);						// ... e dei gruppi sopra di lui
		size_t first = AllTriangles.size();
		if (!CLN_MeshToTriangles(MA.Mesh[m], MA.ShadingEngine, AllTriangles))
			msg(msg::TGT::FILE_CONS, msg::TYP::ERR) << "Error while reading mesh: " << MA.Mesh[m].name << ". Skipping...";
		for (size_t k = first; k < AllTriangles.size(); k++)
			AllTriangles[k].set = (unsigned int)set;
	}
}


/*------------------------------------------------------------------------------------------------------------------
Collisioni (CLN) dai triangoli raccolti: l'attributo dei materiali e' gia' in CLN_MeshToTriangles (CLN_GetAttributeFromMaterial),
qui i triangoli degeneri (CLN_IsDegenerate) vengono scartati e si ricostruisce l'octree con CLN_Write_Collisions.
OUTPUT: data (file CLN, allineato a 2048 bytes con zeri come i file del gioco)
------------------------------------------------------------------------------------------------------------------*/
static bool CLN_Finish (const vector <AOD_CollisionTriangle> &AllTriangles, const string &label, vector <char> &data)
{
	vector <AOD_CollisionTriangle> TriangleList;
	for (const AOD_CollisionTriangle &t : AllTriangles)
	{
		const float p1[3] = {t.p1.x, t.p1.y, t.p1.z}, p2[3] = {t.p2.x, t.p2.y, t.p2.z}, p3[3] = {t.p3.x, t.p3.y, t.p3.z};
		if (!CLN_IsDegenerate(p1, p2, p3))
			TriangleList.push_back(t);
	}
	if (TriangleList.size() < AllTriangles.size())
		msg(msg::TGT::FILE_CONS, msg::TYP::LOG) << label << ": " << AllTriangles.size() - TriangleList.size() << " degenerate triangles (zero area) skipped.";
	if (TriangleList.empty())
	{
		msg(msg::TGT::FILE_CONS, msg::TYP::ERR) << label << ": the collision triangle list is empty.";
		return false;
	}
	ostringstream COLLISIONS_DATA;
	if (!CLN_Write_Collisions(TriangleList, COLLISIONS_DATA, 16, 32, 256.0f))
		return false;
	string text = COLLISIONS_DATA.str();
	data.assign(text.begin(), text.end());
	data.resize((data.size() + 2047) / 2048 * 2048, 0);
	msg(msg::TGT::FILE, msg::TYP::LOG) << label << ": " << TriangleList.size() << " collision triangles.";
	return true;
}


// Collisioni dalle mesh di un layer di una scena gia' letta con MA_Parse / MA_LinkNodes (set dal nome della mesh)
bool CLN_BuildFromScene (MA_IMPORT &MA, const string &layername, vector <char> &data)
{
	vector <AOD_CollisionTriangle> AllTriangles;
	CLN_Collect(MA, [&layername](const Mesh &mesh) { return mesh.layer == layername ? (int)CLN_SetOfMesh(mesh.name) : -1; }, AllTriangles);
	return CLN_Finish(AllTriangles, "Layer " + layername, data);
}


/*------------------------------------------------------------------------------------------------------------------
<LIVELLO>.CLN dai set di collisioni del file di progetto (<LIVELLO>.PRJ, righe "colset"): ogni ID e' associato a una scena Maya e a
un gruppo (nome libero) le cui mesh figlie formano il set. Le mesh fuori dai gruppi associati non entrano nel livello.
------------------------------------------------------------------------------------------------------------------*/
bool CLN_Write (const string &filename, vector <char> &data)
{
	string level = filename.substr(0, filename.find('.'));
	const PRJ_PROJECT *project = PRJ_Level(TRAODLI_IO.folder_level, level);
	vector <PRJ_LINK> assigned;
	if (project)
		for (const PRJ_LINK &l : project->col_sets)
			if (l.Assigned())
				assigned.push_back(l);
	if (assigned.empty())
	{
		msg(msg::TGT::FILE_CONS, msg::TYP::WARN) << filename << ": no collision set in the project " << TRAODLI_IO.folder_level << "Project\\" << level << ".PRJ.";
		return false;
	}
	const vector <PRJ_LINK> links = assigned;
	set <string> done;
	vector <AOD_CollisionTriangle> AllTriangles;
	for (const PRJ_LINK &first : links)
	{
		if (!done.insert(first.path).second)
			continue;
		string path = TRAODLI_IO.folder_level + first.path;
		for (char &c : path)
			if (c == '/')
				c = '\\';
		if (GetFileAttributesA(path.c_str()) == INVALID_FILE_ATTRIBUTES)
		{
			msg(msg::TGT::FILE_CONS, msg::TYP::WARN) << filename << ": " << path << " not found.";
			return false;
		}
		MA_IMPORT MA;
		MA_Parse(path, MA);																			// Il parser MA scrive i nomi in maiuscolo
		if (!MA_LinkNodes(MA))
			return false;
		for (const PRJ_LINK &l : links)
			if (l.path == first.path)
			{
				bool any = false;
				for (const Mesh &mesh : MA.Mesh)
					any = any || CLN_InGroup(MA, mesh, toUpper(l.group));
				if (!any)
					msg(msg::TGT::FILE_CONS, msg::TYP::WARN) << filename << ": collision set " << l.id << " (group " << l.group << ") has no mesh in " << path << ".";
			}
		CLN_Collect(MA, [&](const Mesh &mesh)
		{
			for (const PRJ_LINK &l : links)
				if (l.path == first.path && CLN_InGroup(MA, mesh, toUpper(l.group)))
					return (int)l.id;
			return -1;
		}, AllTriangles);
	}
	return CLN_Finish(AllTriangles, level + " collision sets", data);
}


class CLN_TRI {
public:
	float v[3][3];
	uint32_t attribute;
	uint32_t set = 0;								// Set di collisioni (TLIST)
	uint32_t axis;										// MissingAxis: 1 = X, 2 = Y, 3 = Z (coordinata ricavata dal piano)
};


// Triangoli di un file CLN in coordinate del mondo (vertici ricavati dal piano come in TRAODLE, CLN_Get_Triangle)
static bool CLN_ReadTriangles (const vector <char> &data, vector <CLN_TRI> &tris, vector <bool> &referenced)
{
	if (data.size() < sizeof(CLN_OCTREE))
		return false;
	CLN_OCTREE root;
	memcpy(&root, data.data(), sizeof(root));
	size_t start = sizeof(CLN_OCTREE) * ((size_t)root.nDescendants + 1);
	size_t count = root.Ptr_TList / sizeof(CLN_TRIANGLE);
	if (start + count * sizeof(CLN_TRIANGLE) > data.size())
		return false;
	for (size_t i = 0; i < count; i++)
	{
		CLN_TRIANGLE c;
		memcpy(&c, &data[start + i * sizeof(CLN_TRIANGLE)], sizeof(c));
		float a[3] = {c.v1a * 1024, c.v2a * 1024, c.v3a * 1024}, b[3] = {c.v1b * 1024, c.v2b * 1024, c.v3b * 1024}, k = c.ConstValue * 1024;
		CLN_TRI t;
		t.attribute = c.attribute;
		t.axis = c.MissingAxis;
		for (int j = 0; j < 3; j++)
		{
			float &x = t.v[j][0], &y = t.v[j][1], &z = t.v[j][2];
			if (c.MissingAxis == 1)			{ y = a[j]; z = b[j]; x = (y * c.vecY + z * c.vecZ + k) / -c.vecX; }
			else if (c.MissingAxis == 2)	{ x = a[j]; z = b[j]; y = (x * c.vecX + z * c.vecZ + k) / -c.vecY; }
			else							{ x = a[j]; y = b[j]; z = (x * c.vecX + y * c.vecY + k) / -c.vecZ; }
		}
		tris.push_back(t);
	}
	// Triangoli presenti nelle TLIST dei nodi dell'octree
	referenced.assign(count, false);
	size_t tlists = start + count * sizeof(CLN_TRIANGLE);
	for (size_t n = 0; n <= root.nDescendants; n++)
	{
		CLN_OCTREE node;
		memcpy(&node, &data[n * sizeof(CLN_OCTREE)], sizeof(node));
		if (node.nChildren)
			continue;
		size_t o = start + node.Ptr_TList;
		for (uint32_t t = 0; t < node.nTriangles && o + 8 <= data.size(); )
		{
			uint16_t nIndices;
			uint16_t set;
			memcpy(&set, &data[o + 4], 2);
			memcpy(&nIndices, &data[o + 6], 2);
			for (uint16_t k = 0; k < nIndices && o + 10 + 2 * k <= data.size(); k++)
			{
				uint16_t index;
				memcpy(&index, &data[o + 8 + 2 * k], 2);
				if (index < count)
					{ referenced[index] = true; tris[index].set = set; }
			}
			t += nIndices;
			o += 8 + 2 * (size_t)nIndices;
			if (nIndices == 0)
				break;
		}
	}
	(void)tlists;
	return true;
}


/*------------------------------------------------------------------------------------------------------------------
Confronto delle collisioni: l'octree viene ricostruito, quindi il file non puo' essere identico. Confronta l'insieme
dei triangoli (vertici entro 0.1 unita', in qualsiasi ordine) senza i degeneri dell'originale (non esportati), e il
loro attributo ridotto alla combinazione che usa il gioco: TRAODLE unisce gli attributi senza differenze in gioco
(varianti STONE1-3, ...) nello stesso materiale ColMat_<nome> (CLN_GetAttributeName), che TRAODLI riconverte in un
attributo (CLN_GetAttributeFromMaterial); due attributi sono uguali se danno lo stesso risultato. Verifica anche che
ogni triangolo ricostruito sia raggiungibile da una TLIST dell'octree.
Triangoli quasi degeneri (altezza minima < 1 unita'): il piano ricalcolato dai vertici puo' inclinarsi e spostare la
coordinata ricavata dal piano; bastano le due coordinate salvate di ogni vertice (contati a parte come "slivers").
------------------------------------------------------------------------------------------------------------------*/
bool CLN_Compare (const string &filename, const vector <char> &original, const vector <char> &rebuilt)
{
	vector <CLN_TRI> a, b;
	vector <bool> ra, rb;
	if (!CLN_ReadTriangles(original, a, ra) || !CLN_ReadTriangles(rebuilt, b, rb))
	{
		msg(msg::TGT::FILE_CONS, msg::TYP::WARN) << filename << ": unable to read the triangles.";
		return false;
	}
	size_t degenerate = 0;
	vector <CLN_TRI> kept;
	for (const CLN_TRI &t : a)
		if (CLN_IsDegenerate(t.v[0], t.v[1], t.v[2]))
			degenerate++;
		else
			kept.push_back(t);
	a.swap(kept);
	map <uint32_t, uint32_t> canonical;
	auto Canonical = [&](uint32_t attribute) {
		auto it = canonical.find(attribute);
		if (it != canonical.end())
			return it->second;
		string name = "COLMAT_" + toUpper(CLN_GetAttributeName(attribute & 0xFF, (attribute >> 8) & 0x3, (attribute >> 10) & 0xFFF));
		uint32_t value = CLN_GetAttributeFromMaterial(name);
		canonical[attribute] = value;
		return value;
	};
	const float tol = 0.1f, cell = 4.0f;
	auto Key = [&](const CLN_TRI &t, int dx, int dy, int dz) {
		long long x = (long long)floor((t.v[0][0] + t.v[1][0] + t.v[2][0]) / 3 / cell) + dx;
		long long y = (long long)floor((t.v[0][1] + t.v[1][1] + t.v[2][1]) / 3 / cell) + dy;
		long long z = (long long)floor((t.v[0][2] + t.v[1][2] + t.v[2][2]) / 3 / cell) + dz;
		return (x * 73856093) ^ (y * 19349663) ^ (z * 83492791);
	};
	unordered_multimap <long long, size_t> grid;
	for (size_t i = 0; i < b.size(); i++)
		grid.insert(make_pair(Key(b[i], 0, 0, 0), i));
	auto Same = [&](const CLN_TRI &p, const CLN_TRI &q, int skip) {		// Ogni vertice di p vicino a un vertice di q (va usata nei due sensi); skip: asse da non confrontare (-1 nessuno)
		for (int i = 0; i < 3; i++)
		{
			bool found = false;
			for (int j = 0; j < 3 && !found; j++)
			{
				found = true;
				for (int c = 0; c < 3; c++)
					if (c != skip && !(fabs(p.v[i][c] - q.v[j][c]) <= tol))
						found = false;
			}
			if (!found)
				return false;
		}
		return true;
	};
	auto Thin = [](const CLN_TRI &p) {										// Altezza minima < 1 unita'
		double e[3], longest = 0, cx, cy, cz;
		for (int i = 0; i < 3; i++)
		{
			const float *u = p.v[i], *w = p.v[(i + 1) % 3];
			e[i] = sqrt((double)(u[0] - w[0]) * (u[0] - w[0]) + (double)(u[1] - w[1]) * (u[1] - w[1]) + (double)(u[2] - w[2]) * (u[2] - w[2]));
			longest = max(longest, e[i]);
		}
		double ax = p.v[1][0] - p.v[0][0], ay = p.v[1][1] - p.v[0][1], az = p.v[1][2] - p.v[0][2];
		double bx = p.v[2][0] - p.v[0][0], by = p.v[2][1] - p.v[0][1], bz = p.v[2][2] - p.v[0][2];
		cx = ay * bz - az * by;	cy = az * bx - ax * bz;	cz = ax * by - ay * bx;
		double area2 = sqrt(cx * cx + cy * cy + cz * cz);
		return longest <= 0 || area2 / longest < 1.0;
	};
	vector <bool> used(b.size(), false), found(a.size(), false);
	vector <size_t> matched_by(b.size(), 0);					// Triangolo originale abbinato (diagnostica)
	vector <int> matched_pass(b.size(), 0);
	unsigned int matched = 0, wrong_attribute = 0, missing = 0, slivers = 0, merged = 0, wrong_set = 0;
	for (int pass = 0; pass < 2; pass++)						// Prima tutti i triangoli con i 3 assi, poi i sottili rimasti
		for (size_t i = 0; i < a.size(); i++)
		{
			const CLN_TRI &t = a[i];
			if (found[i] || (pass == 1 && !Thin(t)))
				continue;
			long long best = -1;
			int skip = pass == 0 ? -1 : (int)t.axis - 1;
			int reach = pass == 0 ? 1 : 3;						// Seconda passata: centroide spostato dal piano
			for (int dx = -reach; dx <= reach && best < 0; dx++)
				for (int dy = -reach; dy <= reach && best < 0; dy++)
					for (int dz = -reach; dz <= reach && best < 0; dz++)
					{
						auto range = grid.equal_range(Key(t, dx, dy, dz));
						for (auto it = range.first; it != range.second; ++it)
							if (!used[it->second] && Same(t, b[it->second], skip) && Same(b[it->second], t, skip) && (best < 0 || (Canonical(b[it->second].attribute) == Canonical(t.attribute) && b[it->second].set == t.set)))
							{
								best = (long long)it->second;
								if (Canonical(b[(size_t)best].attribute) == Canonical(t.attribute) && b[(size_t)best].set == t.set)
									break;
							}
					}
			if (best < 0)
				continue;
			found[i] = true;
			used[(size_t)best] = true;
			matched_by[(size_t)best] = i;
			matched_pass[(size_t)best] = pass;
			matched++;
			slivers += pass;
			if (b[(size_t)best].set != t.set)
				wrong_set++;
			if (b[(size_t)best].attribute != t.attribute)
				merged++;
			if (Canonical(b[(size_t)best].attribute) != Canonical(t.attribute) && wrong_attribute++ < 5)
				msg(msg::TGT::FILE, msg::TYP::WARN) << filename << ": attribute 0x" << hex << uppercase << t.attribute << " -> 0x" << b[(size_t)best].attribute << dec
													<< " (" << t.v[0][0] << " " << t.v[0][1] << " " << t.v[0][2] << ").";
		}
	for (size_t i = 0; i < a.size(); i++)
		if (!found[i] && missing++ < 5)
		{
			size_t nearest = 0;										// Diagnostica: triangolo ricostruito piu' vicino
			float nearest_d = FLT_MAX;
			for (size_t j = 0; j < b.size(); j++)
			{
				float d = 0;
				for (int p = 0; p < 3; p++)
				{
					float dp = FLT_MAX;
					for (int q = 0; q < 3; q++)
						dp = min(dp, max(fabs(a[i].v[p][0] - b[j].v[q][0]), max(fabs(a[i].v[p][1] - b[j].v[q][1]), fabs(a[i].v[p][2] - b[j].v[q][2]))));
					d = max(d, dp);
				}
				if (d < nearest_d)
				{
					nearest_d = d;
					nearest = j;
				}
			}
			msg(msg::TGT::FILE, msg::TYP::WARN) << filename << ": original triangle not found (" << a[i].v[0][0] << " " << a[i].v[0][1] << " " << a[i].v[0][2]
												<< "); nearest rebuilt " << nearest << " at " << nearest_d;
			if (!b.empty() && used[nearest])
				msg(msg::TGT::FILE, msg::TYP::OVR) << ", already matched to original " << matched_by[nearest] << " (pass " << matched_pass[nearest] << ", "
					<< a[matched_by[nearest]].v[0][0] << " " << a[matched_by[nearest]].v[0][1] << " " << a[matched_by[nearest]].v[0][2] << " / "
					<< a[matched_by[nearest]].v[2][0] << " " << a[matched_by[nearest]].v[2][1] << " " << a[matched_by[nearest]].v[2][2] << ")";
		}
	unsigned int unreferenced = (unsigned int)count(rb.begin(), rb.end(), false);
	msg(msg::TGT::FILE_CONS, msg::TYP::LOG) << filename << ": " << a.size() << " original triangles (+ " << degenerate << " degenerate, not exported), " << b.size() << " rebuilt, " << matched << " matched, "
											<< wrong_attribute << " with a different attribute (" << merged - min(merged, wrong_attribute) << " merged by TRAODLE into the same material), " << missing << " missing, " << unreferenced << " rebuilt triangles not in the octree"
											<< (slivers ? ", " + to_string(slivers) + " slivers matched on the stored coordinates." : ".");
	if (wrong_set)
		msg(msg::TGT::FILE_CONS, msg::TYP::WARN) << filename << ": " << wrong_set << " triangles with a different collision set.";
	return a.size() == b.size() && matched == a.size() && wrong_attribute == 0 && wrong_set == 0 && unreferenced == 0;
}
