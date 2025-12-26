#include "stdafx.h"
#include "MA/MA_Classes.h"
#include "MATH/math_Functions.h"


// Struttura per Union-Find (gestione cluster)
class UnionFind {
private:
	vector<int> parent;
	vector<int> rank;

public:
	UnionFind(int n) : parent(n), rank(n, 0) {
		for (int i = 0; i < n; i++) {
			parent[i] = i;
		}
	}

	int find(int x) {
		if (parent[x] != x) {
			parent[x] = find(parent[x]);
		}
		return parent[x];
	}

	void unite(int x, int y) {
		int px = find(x);
		int py = find(y);
		if (px == py) return;

		if (rank[px] < rank[py]) {
			parent[px] = py;
		}
		else if (rank[px] > rank[py]) {
			parent[py] = px;
		}
		else {
			parent[py] = px;
			rank[px]++;
		}
	}
};


// Verifica se un valore è il placeholder 1e+20
bool isInvalidNormal(float value)
{
	return fabs(value - 1e+20f) < 1e+10f;
}

// Ottieni gli indici dei vertici di una faccia
void getFaceVertices(const Mesh& mesh, int faceIdx, int& v1, int& v2, int& v3, int& v4, bool& isQuad)
{
	const MA_Face& face = mesh.Face[faceIdx];
	isQuad = (face.Type == PolyType::QUAD);

	// e1
	int e1_idx = face.e1;
	bool e1_reversed = false;
	if (e1_idx < 0)
	{
		e1_idx = -e1_idx - 1;
		e1_reversed = true;
	}
	v1 = e1_reversed ? mesh.Edge[e1_idx].v2 : mesh.Edge[e1_idx].v1;

	// e2
	int e2_idx = face.e2;
	bool e2_reversed = false;
	if (e2_idx < 0)
	{
		e2_idx = -e2_idx - 1;
		e2_reversed = true;
	}
	v2 = e2_reversed ? mesh.Edge[e2_idx].v2 : mesh.Edge[e2_idx].v1;

	// e3
	int e3_idx = face.e3;
	bool e3_reversed = false;
	if (e3_idx < 0)
	{
		e3_idx = -e3_idx - 1;
		e3_reversed = true;
	}
	v3 = e3_reversed ? mesh.Edge[e3_idx].v2 : mesh.Edge[e3_idx].v1;

	// e4 (solo per quad)
	if (isQuad) {
		int e4_idx = face.e4;
		bool e4_reversed = false;
		if (e4_idx < 0)
		{
			e4_idx = -e4_idx - 1;
			e4_reversed = true;
		}
		v4 = e4_reversed ? mesh.Edge[e4_idx].v2 : mesh.Edge[e4_idx].v1;
	}
	else {
		v4 = -1;
	}
}


// Determina se un vertice è smooth o hard in una faccia
// Un vertice è smooth se almeno uno degli edge che lo contiene è smooth
bool isVertexSmooth(const Mesh& mesh, int faceIdx, int vertexIdx)
{
	MA_Face face = mesh.Face[faceIdx];

	int v1, v2, v3, v4;
	bool isQuad;
	getFaceVertices(mesh, faceIdx, v1, v2, v3, v4, isQuad);

	// Ottieni gli edge effettivi (con indici corretti)
	int edges[3];
	edges[0] = (face.e1 < 0) ? (face.e1 ^ -1) : face.e1;
	edges[1] = (face.e2 < 0) ? (face.e2 ^ -1) : face.e2;
	edges[2] = (face.e3 < 0) ? (face.e3 ^ -1) : face.e3;

	// v1 appartiene a e1 e e3
	if (vertexIdx == v1) 
	{
		return (mesh.Edge[edges[0]].Type == EdgeType::SMOOTH ||	mesh.Edge[edges[2]].Type == EdgeType::SMOOTH);
	}
	// v2 appartiene a e1 e e2
	else if (vertexIdx == v2) 
	{
		return (mesh.Edge[edges[0]].Type == EdgeType::SMOOTH ||	mesh.Edge[edges[1]].Type == EdgeType::SMOOTH);
	}
	// v3 appartiene a e2 e e3
	else if (vertexIdx == v3)
	{
		return (mesh.Edge[edges[1]].Type == EdgeType::SMOOTH ||	mesh.Edge[edges[2]].Type == EdgeType::SMOOTH);
	}

	return false;
}


// Calcola il normal medio per un vertice in un cluster
XYZ calculateAverageNormal(const Mesh& mesh, vector<XYZ> faceNormals, UnionFind uf, int vertexIdx, int clusterId)
{
	XYZ avgNormal(0, 0, 0);
	int count = 0;

	for (unsigned int j = 0; j < mesh.Face.size(); j++)
	{
		if (uf.find(j) == clusterId) {
			int fv1, fv2, fv3, fv4;
			bool isQuad;
			getFaceVertices(mesh, j, fv1, fv2, fv3, fv4, isQuad);

			if (fv1 == vertexIdx || fv2 == vertexIdx || fv3 == vertexIdx)
			{
				avgNormal.x += faceNormals[j].x;
				avgNormal.y += faceNormals[j].y;
				avgNormal.z += faceNormals[j].z;
				count++;
			}
		}
	}

	if (count > 0)
	{
		avgNormal.x /= count;
		avgNormal.y /= count;
		avgNormal.z /= count;

		// Normalizza
		float length = sqrt(avgNormal.x * avgNormal.x + avgNormal.y * avgNormal.y + avgNormal.z * avgNormal.z);
		if (length > 0.0001f)
		{
			avgNormal.x /= length;
			avgNormal.y /= length;
			avgNormal.z /= length;
		}
	}

	return avgNormal;
}


vector<AOD_Vertex> MA_ConvertMeshToVertices(const Mesh& mesh)
{
	vector<AOD_Vertex> output;
	unsigned int numFaces = mesh.Face.size();

	if (numFaces == 0) return output;

	// 1. COSTRUZIONE CLUSTER
	UnionFind uf(numFaces);

	// Mappa: edge_index -> lista di facce che lo usano
	map<int, vector<int>> edgeToFaces;

	for (unsigned int i = 0; i < numFaces; i++)
	{
		MA_Face face = mesh.Face[i];

		int edges[3] = { face.e1, face.e2, face.e3 };

		for (int e : edges)
		{
			int edge_idx = (e < 0) ? (e ^ -1) : e;
			edgeToFaces[edge_idx].push_back(i);
		}
	}

	// Unisci le facce che condividono edge smooth
	for (auto pair : edgeToFaces)
	{
		int edge_idx = pair.first;
		vector<int> faces = pair.second;

		if (mesh.Edge[edge_idx].Type == EdgeType::SMOOTH && faces.size() > 1)
		{
			for (unsigned int j = 1; j < faces.size(); j++)
				uf.unite(faces[0], faces[j]);
		}
	}

	// 2. CALCOLO NORMALS DELLE FACCE
	vector<XYZ> faceNormals(numFaces);

	for (unsigned int i = 0; i < numFaces; i++)
	{
		int v1, v2, v3, v4;
		bool isQuad;
		getFaceVertices(mesh, i, v1, v2, v3, v4, isQuad);

		XYZ p1(mesh.X[v1], mesh.Y[v1], mesh.Z[v1]);
		XYZ p2(mesh.X[v2], mesh.Y[v2], mesh.Z[v2]);
		XYZ p3(mesh.X[v3], mesh.Y[v3], mesh.Z[v3]);

		faceNormals[i] = calculateFaceNormal(p1, p2, p3);
	}

	// 3. GESTIONE NORMALS (DA MESH O CALCOLATI)
	bool normalsExist = !mesh.Xn.empty();

	// Mappa per tracciare quali vertici di quali cluster hanno già il normal assegnato
	// Key: (vertex_index, cluster_id) -> XYZ normal calcolato
	map<pair<int, int>, XYZ> vertexClusterToNormal;

	unsigned int normalCounter = 0; // Contatore per mappare gli indici in Xn, Yn, Zn

	// 4. PROCESSO FACCE E GENERAZIONE AOD_Vertex
	for (unsigned int faceIdx = 0; faceIdx < numFaces; faceIdx++)
	{
		MA_Face face = mesh.Face[faceIdx];
		int clusterId = uf.find(faceIdx);

		int vertices[4];
		bool isQuad;
		getFaceVertices(mesh, faceIdx, vertices[0], vertices[1], vertices[2], vertices[3], isQuad);

		for (unsigned int i = 0; i < 3; i++)
		{
			int vertexIdx = vertices[i];
			bool isSmooth = isVertexSmooth(mesh, faceIdx, vertexIdx);

			AOD_Vertex aod;
			aod.X = mesh.X[vertexIdx];
			aod.Y = mesh.Y[vertexIdx];
			aod.Z = mesh.Z[vertexIdx];
			aod.v_index = vertexIdx;

			// GESTIONE NORMALS
			if (!isSmooth) {
				// HARD: usa sempre il normal dalla sequenza o il normal della faccia
				if (normalsExist && normalCounter < mesh.Xn.size())
				{
					// Verifica se il normal è valido (non 1e+20)
					if (isInvalidNormal(mesh.Xn[normalCounter]) || isInvalidNormal(mesh.Yn[normalCounter]) || isInvalidNormal(mesh.Zn[normalCounter]))
					{
						// Normal invalido: usa il normal della faccia
						aod.Xn = faceNormals[faceIdx].x;
						aod.Yn = faceNormals[faceIdx].y;
						aod.Zn = faceNormals[faceIdx].z;
					}
					else
					{
						// Normal valido: usalo
						aod.Xn = mesh.Xn[normalCounter];
						aod.Yn = mesh.Yn[normalCounter];
						aod.Zn = mesh.Zn[normalCounter];
					}
					normalCounter++;
				}
				else
				{
					// Nessun normal esistente: usa il normal della faccia
					aod.Xn = faceNormals[faceIdx].x;
					aod.Yn = faceNormals[faceIdx].y;
					aod.Zn = faceNormals[faceIdx].z;
				}
			}
			else
			{
				// SMOOTH: applica la logica di cluster
				pair<int, int> key = { vertexIdx, clusterId };

				if (vertexClusterToNormal.find(key) != vertexClusterToNormal.end())
				{
					// CASO A: Vertice già processato in questo cluster - riusa il normal calcolato
					XYZ normal = vertexClusterToNormal[key];
					aod.Xn = normal.x;
					aod.Yn = normal.y;
					aod.Zn = normal.z;

				}
				else
				{
					// CASO B: Prima volta che incontro questo vertice in questo cluster
					XYZ normal;
					bool needsCalculation = false;

					if (normalsExist && normalCounter < mesh.Xn.size())
					{
						// Verifica se il normal è valido
						if (isInvalidNormal(mesh.Xn[normalCounter]) || isInvalidNormal(mesh.Yn[normalCounter]) || isInvalidNormal(mesh.Zn[normalCounter]))
							needsCalculation = true;	// Normal invalido: deve essere calcolato
						else
						{
							// Normal valido: usalo
							normal.x = mesh.Xn[normalCounter];
							normal.y = mesh.Yn[normalCounter];
							normal.z = mesh.Zn[normalCounter];
						}
						normalCounter++;
					}
					else
						needsCalculation = true;		// Nessun normal esistente: deve essere calcolato

					// Se necessario, calcola la media dei normals del cluster
					if (needsCalculation)
						normal = calculateAverageNormal(mesh, faceNormals, uf, vertexIdx, clusterId);

					// Salva il normal per riutilizzo futuro in questo cluster
					vertexClusterToNormal[key] = normal;

					aod.Xn = normal.x;
					aod.Yn = normal.y;
					aod.Zn = normal.z;
				}
			}
			output.push_back(aod);
		}

		unsigned int size = output.size();
		
		// LETTURA VERTEX COLOR
		// Se il file MA contiene vertex color questi vengono copiati, altrimenti rimane il valore di default 1/1/1/1 della classe AoD_Vertex
		if (face.vcolors_flag == TRUE)
		{
			output[size - 3].R = (face.vc1 >= 0) ? mesh.R[face.vc1] : 1.0f;
			output[size - 3].G = (face.vc1 >= 0) ? mesh.G[face.vc1] : 1.0f;
			output[size - 3].B = (face.vc1 >= 0) ? mesh.B[face.vc1] : 1.0f;
			output[size - 3].A = (face.vc1 >= 0) ? mesh.A[face.vc1] : 1.0f;
			output[size - 2].R = (face.vc2 >= 0) ? mesh.R[face.vc2] : 1.0f;
			output[size - 2].G = (face.vc2 >= 0) ? mesh.G[face.vc2] : 1.0f;
			output[size - 2].B = (face.vc2 >= 0) ? mesh.B[face.vc2] : 1.0f;
			output[size - 2].A = (face.vc2 >= 0) ? mesh.A[face.vc2] : 1.0f;
			output[size - 1].R = (face.vc3 >= 0) ? mesh.R[face.vc3] : 1.0f;
			output[size - 1].G = (face.vc3 >= 0) ? mesh.G[face.vc3] : 1.0f;
			output[size - 1].B = (face.vc3 >= 0) ? mesh.B[face.vc3] : 1.0f;
			output[size - 1].A = (face.vc3 >= 0) ? mesh.A[face.vc3] : 1.0f;
		}

		// LETTURA UV SET 0
		// Se il file MA contiene il set UV 0 questo viene copiato, altrimenti rimangono i valori di default 0/0/0 della classe AoD_Vertex
		if (face.uv_set0_flag == TRUE)
		{
			output[size - 3].U1 = mesh.U1[face.uv01];
			output[size - 3].V1 = mesh.V1[face.uv01];
			output[size - 2].U1 = mesh.U1[face.uv02];
			output[size - 2].V1 = mesh.V1[face.uv02];
			output[size - 1].U1 = mesh.U1[face.uv03];
			output[size - 1].V1 = mesh.V1[face.uv03];
		}

		// LETTURA UV SET 1
		// Se il file MA contiene il set UV 1 questo viene copiato, altrimenti rimangono i valori di default 0/0/0 della classe AoD_Vertex
		if (face.uv_set1_flag == TRUE)
		{
			output[size - 3].U2 = mesh.U2[face.uv11];
			output[size - 3].V2 = mesh.V2[face.uv11];
			output[size - 2].U2 = mesh.U2[face.uv12];
			output[size - 2].V2 = mesh.V2[face.uv12];
			output[size - 1].U2 = mesh.U2[face.uv13];
			output[size - 1].V2 = mesh.V2[face.uv13];
		}
	}
	return output;
}