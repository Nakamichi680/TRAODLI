#include "stdafx.h"
#include "Classes.h"
#include "MATH/math_Functions.h"
#include "TRAOD/CLN/CLN_Struct.h"


// Struttura per rappresentare un AABB
struct AABB
{
	float minX, minY, minZ;
	float maxX, maxY, maxZ;

	AABB() : minX(0), minY(0), minZ(0), maxX(0), maxY(0), maxZ(0) {}
	AABB(float mnx, float mny, float mnz, float mxx, float mxy, float mxz)
		: minX(mnx), minY(mny), minZ(mnz), maxX(mxx), maxY(mxy), maxZ(mxz) {}

	float getSizeX() const { return maxX - minX; }
	float getSizeY() const { return maxY - minY; }
	float getSizeZ() const { return maxZ - minZ; }
	float getMaxSize() const { return max(getSizeX(), max(getSizeY(), getSizeZ())); }
};

// Nodo dell'octree
struct OctreeNode
{
	AABB bounds;
	vector<uint16_t> triangleIndices;
	OctreeNode* children[8];
	OctreeNode* parent;
	int depth;

	OctreeNode() : parent(nullptr), depth(0) {
		for (int i = 0; i < 8; i++) children[i] = nullptr;
	}

	~OctreeNode() {
		for (int i = 0; i < 8; i++)
			if (children[i]) delete children[i];
	}

	bool isLeaf() const {
		for (int i = 0; i < 8; i++)
			if (children[i]) return false;
		return true;
	}

	int getChildCount() const {
		int count = 0;
		for (int i = 0; i < 8; i++)
			if (children[i]) count++;
		return count;
	}

	uint16_t getChildrenMask() const {
		uint16_t mask = 0;
		for (int i = 0; i < 8; i++)
			if (children[i]) mask |= (1 << i);
		return mask;
	}

	int countDescendants() const {
		int count = 0;
		for (int i = 0; i < 8; i++)
			if (children[i])
			{
				count++;
				count += children[i]->countDescendants();
			}
		return count;
	}

	// Trova il primo discendente foglia (nodo senza figli)
	OctreeNode* findFirstLeaf()
	{
		if (isLeaf()) return this;
		for (int i = 0; i < 8; i++)
			if (children[i])
				return children[i]->findFirstLeaf();
		return this;
	}

	// Conta tutti i triangoli includendo quelli dei figli
	uint32_t countAllTriangles() const
	{
		if (isLeaf())
			return static_cast<uint32_t>(triangleIndices.size());
		uint32_t count = 0;
		for (int i = 0; i < 8; i++)
			if (children[i])
				count += children[i]->countAllTriangles();
		return count;
	}
};

// Test intersezione triangolo-AABB
bool triangleAABBIntersect(const XYZ& v0, const XYZ& v1, const XYZ& v2, const AABB& box)
{
	// Test 1: Verifica se almeno un vertice è dentro il box
	auto pointInBox = [&](const XYZ& p) {
		return p.x >= box.minX && p.x <= box.maxX &&
			p.y >= box.minY && p.y <= box.maxY &&
			p.z >= box.minZ && p.z <= box.maxZ;
	};

	if (pointInBox(v0) || pointInBox(v1) || pointInBox(v2)) return true;

	// Test 2: AABB vs triangolo usando il Separating Axis Theorem (SAT)
	XYZ boxCenter((box.minX + box.maxX) * 0.5f, (box.minY + box.maxY) * 0.5f, (box.minZ + box.maxZ) * 0.5f);
	XYZ boxHalfSize((box.maxX - box.minX) * 0.5f, (box.maxY - box.minY) * 0.5f, (box.maxZ - box.minZ) * 0.5f);

	// Trasla il triangolo in modo che il box sia centrato nell'origine
	XYZ tv0(v0.x - boxCenter.x, v0.y - boxCenter.y, v0.z - boxCenter.z);
	XYZ tv1(v1.x - boxCenter.x, v1.y - boxCenter.y, v1.z - boxCenter.z);
	XYZ tv2(v2.x - boxCenter.x, v2.y - boxCenter.y, v2.z - boxCenter.z);

	// Lati del triangolo
	XYZ e0(tv1.x - tv0.x, tv1.y - tv0.y, tv1.z - tv0.z);
	XYZ e1(tv2.x - tv1.x, tv2.y - tv1.y, tv2.z - tv1.z);
	XYZ e2(tv0.x - tv2.x, tv0.y - tv2.y, tv0.z - tv2.z);

	// Test 3: Assi del box
	auto testAxis = [&](float p0, float p1, float p2, float halfSize) {
		float minP = min(p0, min(p1, p2));
		float maxP = max(p0, max(p1, p2));
		return !(maxP < -halfSize || minP > halfSize);	};

	if (!testAxis(tv0.x, tv1.x, tv2.x, boxHalfSize.x)) return false;
	if (!testAxis(tv0.y, tv1.y, tv2.y, boxHalfSize.y)) return false;
	if (!testAxis(tv0.z, tv1.z, tv2.z, boxHalfSize.z)) return false;

	// Test 4: Piano del triangolo
	XYZ normal (e0.y * e1.z - e0.z * e1.y,
				e0.z * e1.x - e0.x * e1.z,
				e0.x * e1.y - e0.y * e1.x);

	float d = -(normal.x * tv0.x + normal.y * tv0.y + normal.z * tv0.z);
	float r = boxHalfSize.x * abs(normal.x) + boxHalfSize.y * abs(normal.y) + boxHalfSize.z * abs(normal.z);

	if (abs(d) > r) return false;

	// Test 5: Prodotti vettoriali tra lati del triangolo e assi del box (9 assi)
	auto testCrossAxis = [&](float axis_x, float axis_y, float axis_z) {
		float p0 = tv0.x * axis_x + tv0.y * axis_y + tv0.z * axis_z;
		float p1 = tv1.x * axis_x + tv1.y * axis_y + tv1.z * axis_z;
		float p2 = tv2.x * axis_x + tv2.y * axis_y + tv2.z * axis_z;
		float rad = boxHalfSize.x * abs(axis_x) + boxHalfSize.y * abs(axis_y) + boxHalfSize.z * abs(axis_z);
		float minP = min(p0, min(p1, p2));
		float maxP = max(p0, max(p1, p2));
		return !(maxP < -rad || minP > rad);
	};

	// X-axis cross edges
	if (!testCrossAxis(0, -e0.z, e0.y)) return false;
	if (!testCrossAxis(0, -e1.z, e1.y)) return false;
	if (!testCrossAxis(0, -e2.z, e2.y)) return false;

	// Y-axis cross edges
	if (!testCrossAxis(e0.z, 0, -e0.x)) return false;
	if (!testCrossAxis(e1.z, 0, -e1.x)) return false;
	if (!testCrossAxis(e2.z, 0, -e2.x)) return false;

	// Z-axis cross edges
	if (!testCrossAxis(-e0.y, e0.x, 0)) return false;
	if (!testCrossAxis(-e1.y, e1.x, 0)) return false;
	if (!testCrossAxis(-e2.y, e2.x, 0)) return false;

	return true;
}

// Calcola il bounding box di una lista di triangoli
AABB calculateBoundingBox(const vector<AOD_CollisionTriangle>& triangles)
{
	if (triangles.empty()) return AABB();

	float minX = triangles[0].p1.x, maxX = triangles[0].p1.x;
	float minY = triangles[0].p1.y, maxY = triangles[0].p1.y;
	float minZ = triangles[0].p1.z, maxZ = triangles[0].p1.z;

	for (const auto& tri : triangles)
		for (const XYZ* p : { &tri.p1, &tri.p2, &tri.p3 })
		{
			minX = min(minX, p->x); maxX = max(maxX, p->x);
			minY = min(minY, p->y); maxY = max(maxY, p->y);
			minZ = min(minZ, p->z); maxZ = max(maxZ, p->z);
		}

	return AABB(minX, minY, minZ, maxX, maxY, maxZ);
}

// Suddivide l'octree ricorsivamente
void subdivideOctree(OctreeNode* node,
					const vector<AOD_CollisionTriangle>& triangles,
					int maxDepth,
					unsigned int maxTrianglesPerNode,
					float minOctantSize)
{
	// Condizioni di terminazione
	if (node->depth >= maxDepth || node->triangleIndices.size() <= maxTrianglesPerNode || min(min(node->bounds.maxX - node->bounds.minX, node->bounds.maxY - node->bounds.minY), node->bounds.maxZ - node->bounds.minZ) < 2 * minOctantSize)	// Come gli originali: un nodo si divide solo se il lato minimo dei figli resta >= minOctantSize
		return;

	// Calcola i centri per la suddivisione
	float midX = (node->bounds.minX + node->bounds.maxX) * 0.5f;
	float midY = (node->bounds.minY + node->bounds.maxY) * 0.5f;
	float midZ = (node->bounds.minZ + node->bounds.maxZ) * 0.5f;

	// Crea gli 8 figli (ordine specifico)
	AABB childBounds[8] = {
		AABB(node->bounds.minX, node->bounds.minY, node->bounds.minZ, midX, midY, midZ), // 0: x-, y-, z-
		AABB(midX, node->bounds.minY, node->bounds.minZ, node->bounds.maxX, midY, midZ), // 1: x+, y-, z-
		AABB(node->bounds.minX, node->bounds.minY, midZ, midX, midY, node->bounds.maxZ), // 2: x-, y-, z+
		AABB(midX, node->bounds.minY, midZ, node->bounds.maxX, midY, node->bounds.maxZ), // 3: x+, y-, z+
		AABB(node->bounds.minX, midY, node->bounds.minZ, midX, node->bounds.maxY, midZ), // 4: x-, y+, z-
		AABB(midX, midY, node->bounds.minZ, node->bounds.maxX, node->bounds.maxY, midZ), // 5: x+, y+, z-
		AABB(node->bounds.minX, midY, midZ, midX, node->bounds.maxY, node->bounds.maxZ), // 6: x-, y+, z+
		AABB(midX, midY, midZ, node->bounds.maxX, node->bounds.maxY, node->bounds.maxZ)  // 7: x+, y+, z+
	};

	// Assegna i triangoli ai figli
	for (int i = 0; i < 8; i++)
	{
		vector<uint16_t> childTriangles;

		for (uint16_t idx : node->triangleIndices)
		{
			const AOD_CollisionTriangle& tri = triangles[idx];
			if (triangleAABBIntersect(tri.p1, tri.p2, tri.p3, childBounds[i]))
				childTriangles.push_back(idx);
		}

		// Crea il figlio solo se contiene triangoli
		if (!childTriangles.empty())
		{
			node->children[i] = new OctreeNode();
			node->children[i]->bounds = childBounds[i];
			node->children[i]->triangleIndices = childTriangles;
			node->children[i]->parent = node;
			node->children[i]->depth = node->depth + 1;

			// Ricorsione
			subdivideOctree(node->children[i], triangles, maxDepth, maxTrianglesPerNode, minOctantSize);
		}
	}
}

// Converte un triangolo AOD in formato CLN
CLN_TRIANGLE convertTriangleToCLN(const AOD_CollisionTriangle& tri)
{
	CLN_TRIANGLE cln;

	// Copia la normale (già normalizzata)
	cln.vecX = tri.normal.x;
	cln.vecY = tri.normal.y;
	cln.vecZ = tri.normal.z;

	// Determina l'asse mancante (quello con la componente normale maggiore)
	float absX = abs(tri.normal.x);
	float absY = abs(tri.normal.y);
	float absZ = abs(tri.normal.z);

	if (absX >= absY && absX >= absZ)
	{
		cln.MissingAxis = 1; // X è l'asse mancante
		cln.v1a = tri.p1.y / 1024.0f;
		cln.v2a = tri.p2.y / 1024.0f;
		cln.v3a = tri.p3.y / 1024.0f;
		cln.v1b = tri.p1.z / 1024.0f;
		cln.v2b = tri.p2.z / 1024.0f;
		cln.v3b = tri.p3.z / 1024.0f;
		cln.ConstValue = (-tri.normal.x * tri.p1.x - tri.normal.y * tri.p1.y - tri.normal.z * tri.p1.z) / 1024.0f;
	}
	else if (absY >= absX && absY >= absZ)
	{
		cln.MissingAxis = 2; // Y è l'asse mancante
		cln.v1a = tri.p1.x / 1024.0f;
		cln.v2a = tri.p2.x / 1024.0f;
		cln.v3a = tri.p3.x / 1024.0f;
		cln.v1b = tri.p1.z / 1024.0f;
		cln.v2b = tri.p2.z / 1024.0f;
		cln.v3b = tri.p3.z / 1024.0f;
		cln.ConstValue = (-tri.normal.x * tri.p1.x - tri.normal.y * tri.p1.y - tri.normal.z * tri.p1.z) / 1024.0f;
	}
	else
	{
		cln.MissingAxis = 3; // Z è l'asse mancante
		cln.v1a = tri.p1.x / 1024.0f;
		cln.v2a = tri.p2.x / 1024.0f;
		cln.v3a = tri.p3.x / 1024.0f;
		cln.v1b = tri.p1.y / 1024.0f;
		cln.v2b = tri.p2.y / 1024.0f;
		cln.v3b = tri.p3.y / 1024.0f;
		cln.ConstValue = (-tri.normal.x * tri.p1.x - tri.normal.y * tri.p1.y - tri.normal.z * tri.p1.z) / 1024.0f;
	}

	cln.attribute = tri.attribute;

	return cln;
}

// Attraversamento depth-first dell'octree
void depthFirstTraversal(OctreeNode* node, vector<OctreeNode*>& nodeList)
{
	if (!node) return;

	nodeList.push_back(node);

	for (int i = 0; i < 8; i++)
		if (node->children[i])
			depthFirstTraversal(node->children[i], nodeList);
}

// TLIST in costruzione: intestazione del file (CLN_TLIST senza il primo indice) + indici dei triangoli
struct CLN_TLIST_BUILD
{
	CLN_TLIST header;
	vector<uint16_t> indices;
};

// Funzione principale
bool CLN_Write_Collisions(const vector<AOD_CollisionTriangle>& triangles,
	ostringstream &COLLISIONS_DATA,
	int maxDepth,
	unsigned int maxTrianglesPerNode,
	float minOctantSize)
{
	// Verifica limite triangoli
	if (triangles.size() > 65536)
	{
		msg(msg::TGT::FILE_CONS, msg::TYP::ERR) << "Error: there are more than 65536 triangles. Operation aborted.";
		return false;
	}

	if (triangles.empty()) {
		msg(msg::TGT::FILE_CONS, msg::TYP::ERR) << "Error: triangle list is empty. Operation aborted.";
		return false;
	}

	// 1. Crea l'octree root
	OctreeNode* root = new OctreeNode();
	root->bounds = calculateBoundingBox(triangles);
	root->depth = 0;

	// Riempi con tutti gli indici dei triangoli
	for (size_t i = 0; i < triangles.size(); i++)
		root->triangleIndices.push_back(static_cast<uint16_t>(i));

	// 2. Suddividi l'octree
	subdivideOctree(root, triangles, maxDepth, maxTrianglesPerNode, minOctantSize);

	// 3. Raccogli tutti i nodi in ordine depth-first
	vector<OctreeNode*> nodeList;
	depthFirstTraversal(root, nodeList);

	// 4. Crea una mappa per trovare l'indice di un nodo
	map<OctreeNode*, size_t> nodeIndexMap;
	for (size_t i = 0; i < nodeList.size(); i++)
		nodeIndexMap[nodeList[i]] = i;

	// 5. Ordina i triangoli per attribute
	vector<pair<AOD_CollisionTriangle, uint16_t>> sortedTriangles;
	for (size_t i = 0; i < triangles.size(); i++)
		sortedTriangles.push_back({ triangles[i], static_cast<uint16_t>(i) });

	sort(sortedTriangles.begin(), sortedTriangles.end(), [](const auto& a, const auto& b) { return a.first.set != b.first.set ? a.first.set < b.first.set : a.first.attribute < b.first.attribute; });

	// Crea una mappa dal vecchio indice al nuovo
	map<uint16_t, uint16_t> indexRemap;
	for (size_t i = 0; i < sortedTriangles.size(); i++)
		indexRemap[sortedTriangles[i].second] = static_cast<uint16_t>(i);

	// 6. Converti i triangoli in formato CLN
	vector<CLN_TRIANGLE> clnTriangles;
	for (const auto& pair : sortedTriangles)
		clnTriangles.push_back(convertTriangleToCLN(pair.first));

	// 7. Crea le TLIST solo per i nodi foglia
	vector<vector<CLN_TLIST_BUILD>> nodeTLists(nodeList.size());

	for (size_t nodeIdx = 0; nodeIdx < nodeList.size(); nodeIdx++)
	{
		OctreeNode* node = nodeList[nodeIdx];

		// Crea TLIST solo se è un nodo foglia
		if (!node->isLeaf()) continue;

		// Rimappa gli indici e raggruppa per attribute
		map<pair<uint32_t, uint32_t>, vector<uint16_t>> attributeGroups;		// Chiave: (set, attribute)
		for (uint16_t oldIdx : node->triangleIndices)
		{
			uint16_t newIdx = indexRemap[oldIdx];
			uint32_t attr = clnTriangles[newIdx].attribute;
			attributeGroups[make_pair((uint32_t)sortedTriangles[newIdx].first.set, attr)].push_back(newIdx);
		}

		// Crea le TLIST ordinate per attribute crescente
		for (const auto& group : attributeGroups)
		{
			CLN_TLIST_BUILD tlist;
			tlist.header.attribute = group.first.second;
			tlist.header.padding = static_cast<uint16_t>(group.first.first);		// Set di collisioni (bit di gcolEnableSet)
			tlist.header.nIndices = static_cast<uint16_t>(group.second.size());
			tlist.indices = group.second;
			nodeTLists[nodeIdx].push_back(tlist);
		}
	}

	// 8. Calcola gli offset
	size_t octreeBlockSize = nodeList.size() * sizeof(CLN_OCTREE);
	size_t triangleBlockStart = octreeBlockSize;
	size_t triangleBlockSize = clnTriangles.size() * sizeof(CLN_TRIANGLE);
	size_t tlistBlockStart = triangleBlockStart + triangleBlockSize;

	// Calcola gli offset delle TLIST per ogni nodo (solo foglie hanno TLIST)
	vector<uint32_t> tlistOffsets(nodeList.size(), 0);
	uint32_t currentTListOffset = 0;
	for (size_t i = 0; i < nodeList.size(); i++)
		if (nodeList[i]->isLeaf())
		{
			tlistOffsets[i] = currentTListOffset;
			for (const auto& tlist : nodeTLists[i])
				currentTListOffset += 8 + tlist.header.nIndices * 2; // 4+2+2 + n*2
		}

	// 9. Scrivi il blocco OCTREE
	for (size_t i = 0; i < nodeList.size(); i++)
	{
		OctreeNode* node = nodeList[i];
		CLN_OCTREE octree;

		// Parent pointer
		if (node->parent == nullptr)
			octree.PtrToParent = 0xFFFFFFFF;
		else
			octree.PtrToParent = static_cast<uint32_t>(nodeIndexMap[node->parent] * sizeof(CLN_OCTREE));

		// TLIST pointer (relativo all'inizio del blocco CLN_TRIANGLE)
		// Se il nodo ha figli, punta al primo discendente foglia
		if (!node->isLeaf())
		{
			OctreeNode* firstLeaf = node->findFirstLeaf();
			size_t leafIdx = nodeIndexMap[firstLeaf];
			octree.Ptr_TList = tlistOffsets[leafIdx] + static_cast<uint32_t>(triangleBlockSize);
		}
		else
			octree.Ptr_TList = tlistOffsets[i] + static_cast<uint32_t>(triangleBlockSize);

		octree.Unknown2 = 0;
		octree.nChildren = static_cast<uint16_t>(node->getChildCount());
		octree.ChildrenIndices = node->getChildrenMask();

		// Bounds (divisi per 1024)
		octree.Xmin = node->bounds.minX / 1024.0f;
		octree.Ymin = node->bounds.minY / 1024.0f;
		octree.Zmin = node->bounds.minZ / 1024.0f;
		octree.Xmax = node->bounds.maxX / 1024.0f;
		octree.Ymax = node->bounds.maxY / 1024.0f;
		octree.Zmax = node->bounds.maxZ / 1024.0f;

		octree.nDescendants = static_cast<uint32_t>(node->countDescendants());

		// nTriangles: somma di tutti i triangoli dei figli (o i propri se è foglia)
		octree.nTriangles = node->countAllTriangles();

		// Child pointers - riempiti sequenzialmente in base ai figli presenti
		int32_t childPtrs[8] = { -1, -1, -1, -1, -1, -1, -1, -1 };
		int childSlot = 0;
		for (int j = 0; j < 8; j++)
			if (node->children[j])
			{
				childPtrs[childSlot] = static_cast<int32_t>(nodeIndexMap[node->children[j]] * sizeof(CLN_OCTREE));
				childSlot++;
			}

		octree.Ptr_Child1 = childPtrs[0];
		octree.Ptr_Child2 = childPtrs[1];
		octree.Ptr_Child3 = childPtrs[2];
		octree.Ptr_Child4 = childPtrs[3];
		octree.Ptr_Child5 = childPtrs[4];
		octree.Ptr_Child6 = childPtrs[5];
		octree.Ptr_Child7 = childPtrs[6];
		octree.Ptr_Child8 = childPtrs[7];

		COLLISIONS_DATA.write(reinterpret_cast<const char*>(&octree), sizeof(CLN_OCTREE));
	}

	// 10. Scrivi il blocco TRIANGOLI
	for (const auto& tri : clnTriangles)
		COLLISIONS_DATA.write(reinterpret_cast<const char*>(&tri), sizeof(CLN_TRIANGLE));

	// 11. Scrivi il blocco TLIST
	for (size_t i = 0; i < nodeList.size(); i++)
		for (const auto& tlist : nodeTLists[i])
		{
			COLLISIONS_DATA.write(reinterpret_cast<const char*>(&tlist.header.attribute), 4);
			COLLISIONS_DATA.write(reinterpret_cast<const char*>(&tlist.header.padding), 2);
			COLLISIONS_DATA.write(reinterpret_cast<const char*>(&tlist.header.nIndices), 2);
			for (uint16_t idx : tlist.indices)
				COLLISIONS_DATA.write(reinterpret_cast<const char*>(&idx), 2);
		}

	// Pulizia
	delete root;

	//cout << "File di collisioni creato con successo!" << endl;
	//cout << "Nodi octree: " << nodeList.size() << endl;
	//cout << "Triangoli: " << triangles.size() << endl;

	return true;
}