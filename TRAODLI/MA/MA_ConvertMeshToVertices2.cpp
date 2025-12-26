#include "stdafx.h"
#include "MA/MA_Classes.h"
#include "MATH/math_Functions.h"


#if 0
//
//// Struttura per Union-Find (gestione cluster)
//class UnionFind {
//private:
//	vector<int> parent;
//	vector<int> rank;
//
//public:
//	UnionFind(int n) : parent(n), rank(n, 0) {
//		for (int i = 0; i < n; i++) {
//			parent[i] = i;
//		}
//	}
//
//	int find(int x) {
//		if (parent[x] != x) {
//			parent[x] = find(parent[x]);
//		}
//		return parent[x];
//	}
//
//	void unite(int x, int y) {
//		int px = find(x);
//		int py = find(y);
//		if (px == py) return;
//
//		if (rank[px] < rank[py]) {
//			parent[px] = py;
//		}
//		else if (rank[px] > rank[py]) {
//			parent[py] = px;
//		}
//		else {
//			parent[py] = px;
//			rank[px]++;
//		}
//	}
//};
//
//// Verifica se un valore è il placeholder 1e+20
//inline bool isInvalidNormal(float value) {
//	return fabs(value - 1e+20f) < 1e+10f;
//}
//
//// Calcola la distanza tra due punti
//inline float distanceSquared(float x1, float y1, float z1, float x2, float y2, float z2) {
//	float dx = x2 - x1;
//	float dy = y2 - y1;
//	float dz = z2 - z1;
//	return dx * dx + dy * dy + dz * dz;
//}
//
//// Calcola il normal di una faccia usando cross product
//XYZ calculateFaceNormal(const XYZ& p1, const XYZ& p2, const XYZ& p3) {
//	XYZ v1(p2.x - p1.x, p2.y - p1.y, p2.z - p1.z);
//	XYZ v2(p3.x - p1.x, p3.y - p1.y, p3.z - p1.z);
//
//	XYZ normal(
//		v1.y * v2.z - v1.z * v2.y,
//		v1.z * v2.x - v1.x * v2.z,
//		v1.x * v2.y - v1.y * v2.x
//	);
//
//	// Normalizza
//	float length = sqrt(normal.x * normal.x + normal.y * normal.y + normal.z * normal.z);
//	if (length > 0.0001f) {
//		normal.x /= length;
//		normal.y /= length;
//		normal.z /= length;
//	}
//
//	return normal;
//}
//
//// Struttura per rappresentare un triangolo espanso (da quad o già triangolo)
//struct ExpandedTriangle {
//	int vertices[3];      // Indici dei 3 vertici
//	int originalFaceIdx;  // Indice della faccia originale (tri o quad)
//	bool vertexSmooth[3]; // Flag smooth per ogni vertice
//	int clusterId;        // ID del cluster
//	int uv0[3];           // Indici UV set 0 per i 3 vertici
//	int uv1[3];           // Indici UV set 1 per i 3 vertici
//	int vc[3];            // Indici vertex color per i 3 vertici
//};
//
//// Ottieni gli indici dei vertici di una faccia
//void getFaceVertices(const Mesh& mesh, int faceIdx, int& v1, int& v2, int& v3, int& v4, bool& isQuad) {
//	const MA_Face& face = mesh.Face[faceIdx];
//	isQuad = (face.Type == PolyType::QUAD);
//
//	// e1
//	int e1_idx = face.e1;
//	bool e1_reversed = false;
//	if (e1_idx < 0) {
//		e1_idx = -e1_idx - 1;
//		e1_reversed = true;
//	}
//	v1 = e1_reversed ? mesh.Edge[e1_idx].v2 : mesh.Edge[e1_idx].v1;
//
//	// e2
//	int e2_idx = face.e2;
//	bool e2_reversed = false;
//	if (e2_idx < 0) {
//		e2_idx = -e2_idx - 1;
//		e2_reversed = true;
//	}
//	v2 = e2_reversed ? mesh.Edge[e2_idx].v2 : mesh.Edge[e2_idx].v1;
//
//	// e3
//	int e3_idx = face.e3;
//	bool e3_reversed = false;
//	if (e3_idx < 0) {
//		e3_idx = -e3_idx - 1;
//		e3_reversed = true;
//	}
//	v3 = e3_reversed ? mesh.Edge[e3_idx].v2 : mesh.Edge[e3_idx].v1;
//
//	// e4 (solo per quad)
//	if (isQuad) {
//		int e4_idx = face.e4;
//		bool e4_reversed = false;
//		if (e4_idx < 0) {
//			e4_idx = -e4_idx - 1;
//			e4_reversed = true;
//		}
//		v4 = e4_reversed ? mesh.Edge[e4_idx].v2 : mesh.Edge[e4_idx].v1;
//	}
//	else {
//		v4 = -1;
//	}
//}
//
//// Determina se un vertice è smooth in un triangolo
//bool isVertexSmoothInTriangle(const Mesh& mesh, int v1, int v2, int v3,
//	int e1_idx, int e2_idx, int e3_idx, int vertexIdx) {
//	// v1 appartiene a e1 e e3
//	if (vertexIdx == v1) {
//		return (mesh.Edge[e1_idx].Type == EdgeType::SMOOTH ||
//			mesh.Edge[e3_idx].Type == EdgeType::SMOOTH);
//	}
//	// v2 appartiene a e1 e e2
//	else if (vertexIdx == v2) {
//		return (mesh.Edge[e1_idx].Type == EdgeType::SMOOTH ||
//			mesh.Edge[e2_idx].Type == EdgeType::SMOOTH);
//	}
//	// v3 appartiene a e2 e e3
//	else if (vertexIdx == v3) {
//		return (mesh.Edge[e2_idx].Type == EdgeType::SMOOTH ||
//			mesh.Edge[e3_idx].Type == EdgeType::SMOOTH);
//	}
//
//	return false;
//}
//
//// Espandi le facce (tri e quad) in triangoli
//vector<ExpandedTriangle> expandFaces(const Mesh& mesh, UnionFind& uf) {
//	vector<ExpandedTriangle> triangles;
//	int numFaces = mesh.Face.size();
//
//	for (int faceIdx = 0; faceIdx < numFaces; faceIdx++) {
//		const MA_Face& face = mesh.Face[faceIdx];
//		int v1, v2, v3, v4;
//		bool isQuad;
//
//		getFaceVertices(mesh, faceIdx, v1, v2, v3, v4, isQuad);
//
//		// Ottieni indici edge corretti
//		int e1_idx = (face.e1 < 0) ? (-face.e1 - 1) : face.e1;
//		int e2_idx = (face.e2 < 0) ? (-face.e2 - 1) : face.e2;
//		int e3_idx = (face.e3 < 0) ? (-face.e3 - 1) : face.e3;
//		int e4_idx = isQuad ? ((face.e4 < 0) ? (-face.e4 - 1) : face.e4) : -1;
//
//		int clusterId = uf.find(faceIdx);
//
//		if (!isQuad) {
//			// TRIANGOLO: aggiungi direttamente
//			ExpandedTriangle tri;
//			tri.vertices[0] = v1;
//			tri.vertices[1] = v2;
//			tri.vertices[2] = v3;
//			tri.originalFaceIdx = faceIdx;
//			tri.clusterId = clusterId;
//
//			tri.vertexSmooth[0] = isVertexSmoothInTriangle(mesh, v1, v2, v3, e1_idx, e2_idx, e3_idx, v1);
//			tri.vertexSmooth[1] = isVertexSmoothInTriangle(mesh, v1, v2, v3, e1_idx, e2_idx, e3_idx, v2);
//			tri.vertexSmooth[2] = isVertexSmoothInTriangle(mesh, v1, v2, v3, e1_idx, e2_idx, e3_idx, v3);
//
//			// UV e vertex color per triangolo
//			tri.uv0[0] = face.uv01;
//			tri.uv0[1] = face.uv02;
//			tri.uv0[2] = face.uv03;
//
//			tri.uv1[0] = face.uv11;
//			tri.uv1[1] = face.uv12;
//			tri.uv1[2] = face.uv13;
//
//			tri.vc[0] = face.vc1;
//			tri.vc[1] = face.vc2;
//			tri.vc[2] = face.vc3;
//
//			triangles.push_back(tri);
//		}
//		else {
//			// QUAD: dividi in 2 triangoli usando la diagonale più corta
//
//			// Calcola le due diagonali
//			float diag13 = distanceSquared(mesh.X[v1], mesh.Y[v1], mesh.Z[v1],
//				mesh.X[v3], mesh.Y[v3], mesh.Z[v3]);
//			float diag24 = distanceSquared(mesh.X[v2], mesh.Y[v2], mesh.Z[v2],
//				mesh.X[v4], mesh.Y[v4], mesh.Z[v4]);
//
//			ExpandedTriangle tri1, tri2;
//			tri1.originalFaceIdx = faceIdx;
//			tri2.originalFaceIdx = faceIdx;
//			tri1.clusterId = clusterId;
//			tri2.clusterId = clusterId;
//
//			if (diag13 <= diag24) {
//				// Usa diagonale v1-v3: triangoli (v1,v2,v3) e (v1,v3,v4)
//				// Triangolo 1: v1, v2, v3 con edge e1, e2, diagonale(v1-v3)
//				tri1.vertices[0] = v1;
//				tri1.vertices[1] = v2;
//				tri1.vertices[2] = v3;
//
//				// v1: e1 + diagonale(smooth)
//				tri1.vertexSmooth[0] = (mesh.Edge[e1_idx].Type == EdgeType::SMOOTH || true);
//				// v2: e1 + e2
//				tri1.vertexSmooth[1] = (mesh.Edge[e1_idx].Type == EdgeType::SMOOTH ||
//					mesh.Edge[e2_idx].Type == EdgeType::SMOOTH);
//				// v3: e2 + diagonale(smooth)
//				tri1.vertexSmooth[2] = (mesh.Edge[e2_idx].Type == EdgeType::SMOOTH || true);
//
//				// UV e vertex color per tri1: usa v1, v2, v3
//				tri1.uv0[0] = face.uv01;
//				tri1.uv0[1] = face.uv02;
//				tri1.uv0[2] = face.uv03;
//
//				tri1.uv1[0] = face.uv11;
//				tri1.uv1[1] = face.uv12;
//				tri1.uv1[2] = face.uv13;
//
//				tri1.vc[0] = face.vc1;
//				tri1.vc[1] = face.vc2;
//				tri1.vc[2] = face.vc3;
//
//				// Triangolo 2: v1, v3, v4 con diagonale(v1-v3), e3, e4
//				tri2.vertices[0] = v1;
//				tri2.vertices[1] = v3;
//				tri2.vertices[2] = v4;
//
//				// v1: diagonale(smooth) + e4
//				tri2.vertexSmooth[0] = (true || mesh.Edge[e4_idx].Type == EdgeType::SMOOTH);
//				// v3: diagonale(smooth) + e3
//				tri2.vertexSmooth[1] = (true || mesh.Edge[e3_idx].Type == EdgeType::SMOOTH);
//				// v4: e3 + e4
//				tri2.vertexSmooth[2] = (mesh.Edge[e3_idx].Type == EdgeType::SMOOTH ||
//					mesh.Edge[e4_idx].Type == EdgeType::SMOOTH);
//
//				// UV e vertex color per tri2: usa v1, v3, v4
//				tri2.uv0[0] = face.uv01;
//				tri2.uv0[1] = face.uv03;
//				tri2.uv0[2] = face.uv04;
//
//				tri2.uv1[0] = face.uv11;
//				tri2.uv1[1] = face.uv13;
//				tri2.uv1[2] = face.uv14;
//
//				tri2.vc[0] = face.vc1;
//				tri2.vc[1] = face.vc3;
//				tri2.vc[2] = face.vc4;
//			}
//			else {
//				// Usa diagonale v2-v4: triangoli (v1,v2,v4) e (v2,v3,v4)
//				// Triangolo 1: v1, v2, v4 con e1, diagonale(v2-v4), e4
//				tri1.vertices[0] = v1;
//				tri1.vertices[1] = v2;
//				tri1.vertices[2] = v4;
//
//				// v1: e1 + e4
//				tri1.vertexSmooth[0] = (mesh.Edge[e1_idx].Type == EdgeType::SMOOTH ||
//					mesh.Edge[e4_idx].Type == EdgeType::SMOOTH);
//				// v2: e1 + diagonale(smooth)
//				tri1.vertexSmooth[1] = (mesh.Edge[e1_idx].Type == EdgeType::SMOOTH || true);
//				// v4: diagonale(smooth) + e4
//				tri1.vertexSmooth[2] = (true || mesh.Edge[e4_idx].Type == EdgeType::SMOOTH);
//
//				// UV e vertex color per tri1: usa v1, v2, v4
//				tri1.uv0[0] = face.uv01;
//				tri1.uv0[1] = face.uv02;
//				tri1.uv0[2] = face.uv04;
//
//				tri1.uv1[0] = face.uv11;
//				tri1.uv1[1] = face.uv12;
//				tri1.uv1[2] = face.uv14;
//
//				tri1.vc[0] = face.vc1;
//				tri1.vc[1] = face.vc2;
//				tri1.vc[2] = face.vc4;
//
//				// Triangolo 2: v2, v3, v4 con e2, e3, diagonale(v2-v4)
//				tri2.vertices[0] = v2;
//				tri2.vertices[1] = v3;
//				tri2.vertices[2] = v4;
//
//				// v2: diagonale(smooth) + e2
//				tri2.vertexSmooth[0] = (true || mesh.Edge[e2_idx].Type == EdgeType::SMOOTH);
//				// v3: e2 + e3
//				tri2.vertexSmooth[1] = (mesh.Edge[e2_idx].Type == EdgeType::SMOOTH ||
//					mesh.Edge[e3_idx].Type == EdgeType::SMOOTH);
//				// v4: e3 + diagonale(smooth)
//				tri2.vertexSmooth[2] = (mesh.Edge[e3_idx].Type == EdgeType::SMOOTH || true);
//
//				// UV e vertex color per tri2: usa v2, v3, v4
//				tri2.uv0[0] = face.uv02;
//				tri2.uv0[1] = face.uv03;
//				tri2.uv0[2] = face.uv04;
//
//				tri2.uv1[0] = face.uv12;
//				tri2.uv1[1] = face.uv13;
//				tri2.uv1[2] = face.uv14;
//
//				tri2.vc[0] = face.vc2;
//				tri2.vc[1] = face.vc3;
//				tri2.vc[2] = face.vc4;
//			}
//
//			triangles.push_back(tri1);
//			triangles.push_back(tri2);
//		}
//	}
//
//	return triangles;
//}
//
//// Calcola il normal medio per un vertice in un cluster
//XYZ calculateAverageNormal(const Mesh& mesh, const vector<XYZ>& faceNormals,
//	UnionFind& uf, int vertexIdx, int clusterId) {
//	XYZ avgNormal(0, 0, 0);
//	int count = 0;
//
//	for (unsigned int j = 0; j < mesh.Face.size(); j++) {
//		if (uf.find(j) == clusterId) {
//			int fv1, fv2, fv3, fv4;
//			bool isQuad;
//			getFaceVertices(mesh, j, fv1, fv2, fv3, fv4, isQuad);
//
//			if (fv1 == vertexIdx || fv2 == vertexIdx || fv3 == vertexIdx || (isQuad && fv4 == vertexIdx)) {
//				avgNormal.x += faceNormals[j].x;
//				avgNormal.y += faceNormals[j].y;
//				avgNormal.z += faceNormals[j].z;
//				count++;
//			}
//		}
//	}
//
//	if (count > 0) {
//		avgNormal.x /= count;
//		avgNormal.y /= count;
//		avgNormal.z /= count;
//
//		// Normalizza
//		float length = sqrt(avgNormal.x * avgNormal.x + avgNormal.y * avgNormal.y + avgNormal.z * avgNormal.z);
//		if (length > 0.0001f) {
//			avgNormal.x /= length;
//			avgNormal.y /= length;
//			avgNormal.z /= length;
//		}
//	}
//
//	return avgNormal;
//}
//
//vector<AOD_Vertex> ConvertMeshToVertices(const Mesh& mesh) {
//	vector<AOD_Vertex> listavertici;
//	int numFaces = mesh.Face.size();
//
//	if (numFaces == 0) return listavertici;
//
//	// 1. COSTRUZIONE CLUSTER
//	UnionFind uf(numFaces);
//
//	// Mappa: edge_index -> lista di facce che lo usano
//	map<int, vector<int>> edgeToFaces;
//
//	for (int i = 0; i < numFaces; i++) {
//		const MA_Face& face = mesh.Face[i];
//		bool isQuad = (face.Type == PolyType::QUAD);
//
//		int edges[4] = { face.e1, face.e2, face.e3, face.e4 };
//		int numEdges = isQuad ? 4 : 3;
//
//		for (int j = 0; j < numEdges; j++) {
//			int e = edges[j];
//			int edge_idx = (e < 0) ? (-e - 1) : e;
//			edgeToFaces[edge_idx].push_back(i);
//		}
//	}
//
//	// Unisci le facce che condividono edge smooth
//	for (const auto& pair : edgeToFaces) {
//		int edge_idx = pair.first;
//		const vector<int>& faces = pair.second;
//
//		if (mesh.Edge[edge_idx].Type == EdgeType::SMOOTH && faces.size() > 1) {
//			for (size_t j = 1; j < faces.size(); j++) {
//				uf.unite(faces[0], faces[j]);
//			}
//		}
//	}
//
//	// 2. CALCOLO NORMALS DELLE FACCE (basati sulla prima triangolazione)
//	vector<XYZ> faceNormals(numFaces);
//
//	for (int i = 0; i < numFaces; i++) {
//		int v1, v2, v3, v4;
//		bool isQuad;
//		getFaceVertices(mesh, i, v1, v2, v3, v4, isQuad);
//
//		XYZ p1(mesh.X[v1], mesh.Y[v1], mesh.Z[v1]);
//		XYZ p2(mesh.X[v2], mesh.Y[v2], mesh.Z[v2]);
//		XYZ p3(mesh.X[v3], mesh.Y[v3], mesh.Z[v3]);
//
//		faceNormals[i] = calculateFaceNormal(p1, p2, p3);
//	}
//
//	// 3. COSTRUZIONE MAPPA VERTICE -> FACCE
//	map<int, vector<int>> vertexToFaces;
//	for (int i = 0; i < numFaces; i++) {
//		int v1, v2, v3, v4;
//		bool isQuad;
//		getFaceVertices(mesh, i, v1, v2, v3, v4, isQuad);
//
//		vertexToFaces[v1].push_back(i);
//		vertexToFaces[v2].push_back(i);
//		vertexToFaces[v3].push_back(i);
//		if (isQuad) vertexToFaces[v4].push_back(i);
//	}
//
//	// 4. PRE-CALCOLO NORMALS SMOOTH
//	map<pair<int, int>, XYZ> smoothNormals;
//
//	for (const auto& vtxFaces : vertexToFaces) {
//		int vertexIdx = vtxFaces.first;
//		const vector<int>& faces = vtxFaces.second;
//
//		map<int, vector<int>> clusterFaces;
//		for (int faceIdx : faces) {
//			int clusterId = uf.find(faceIdx);
//			clusterFaces[clusterId].push_back(faceIdx);
//		}
//
//		for (const auto& clFaces : clusterFaces) {
//			int clusterId = clFaces.first;
//			const vector<int>& facesInCluster = clFaces.second;
//
//			XYZ avgNormal(0, 0, 0);
//			for (int faceIdx : facesInCluster) {
//				avgNormal.x += faceNormals[faceIdx].x;
//				avgNormal.y += faceNormals[faceIdx].y;
//				avgNormal.z += faceNormals[faceIdx].z;
//			}
//
//			int count = facesInCluster.size();
//			if (count > 0) {
//				avgNormal.x /= count;
//				avgNormal.y /= count;
//				avgNormal.z /= count;
//
//				float length = sqrt(avgNormal.x * avgNormal.x + avgNormal.y * avgNormal.y + avgNormal.z * avgNormal.z);
//				if (length > 0.0001f) {
//					avgNormal.x /= length;
//					avgNormal.y /= length;
//					avgNormal.z /= length;
//				}
//			}
//
//			smoothNormals[{vertexIdx, clusterId}] = avgNormal;
//		}
//	}
//
//	// 5. ESPANDI FACCE IN TRIANGOLI
//	vector<ExpandedTriangle> triangles = expandFaces(mesh, uf);
//
//	// Stima dimensione output
//	listavertici.reserve(triangles.size() * 3);
//
//	// 6. GESTIONE NORMALS
//	bool normalsExist = !mesh.Xn.empty();
//	map<pair<int, int>, XYZ> vertexClusterToNormal;
//	unsigned int normalCounter = 0;
//
//	// 7. PROCESSO TRIANGOLI E GENERAZIONE AOD_Vertex
//	for (const ExpandedTriangle& tri : triangles) {
//		int clusterId = tri.clusterId;
//		const MA_Face& face = mesh.Face[tri.originalFaceIdx];
//
//		for (int i = 0; i < 3; i++) {
//			int vertexIdx = tri.vertices[i];
//			bool isSmooth = tri.vertexSmooth[i];
//
//			AOD_Vertex aod;
//			aod.X = mesh.X[vertexIdx];
//			aod.Y = mesh.Y[vertexIdx];
//			aod.Z = mesh.Z[vertexIdx];
//			aod.v_index = vertexIdx;
//
//			// GESTIONE NORMALS
//			if (!isSmooth) {
//				// HARD
//				if (normalsExist && normalCounter < mesh.Xn.size()) {
//					if (isInvalidNormal(mesh.Xn[normalCounter]) ||
//						isInvalidNormal(mesh.Yn[normalCounter]) ||
//						isInvalidNormal(mesh.Zn[normalCounter])) {
//						aod.Xn = faceNormals[tri.originalFaceIdx].x;
//						aod.Yn = faceNormals[tri.originalFaceIdx].y;
//						aod.Zn = faceNormals[tri.originalFaceIdx].z;
//					}
//					else {
//						aod.Xn = mesh.Xn[normalCounter];
//						aod.Yn = mesh.Yn[normalCounter];
//						aod.Zn = mesh.Zn[normalCounter];
//					}
//					normalCounter++;
//				}
//				else {
//					aod.Xn = faceNormals[tri.originalFaceIdx].x;
//					aod.Yn = faceNormals[tri.originalFaceIdx].y;
//					aod.Zn = faceNormals[tri.originalFaceIdx].z;
//				}
//			}
//			else {
//				// SMOOTH
//				pair<int, int> key = { vertexIdx, clusterId };
//
//				if (vertexClusterToNormal.find(key) != vertexClusterToNormal.end()) {
//					XYZ normal = vertexClusterToNormal[key];
//					aod.Xn = normal.x;
//					aod.Yn = normal.y;
//					aod.Zn = normal.z;
//				}
//				else {
//					XYZ normal;
//					bool usePrecomputed = false;
//
//					if (normalsExist && normalCounter < mesh.Xn.size()) {
//						if (isInvalidNormal(mesh.Xn[normalCounter]) ||
//							isInvalidNormal(mesh.Yn[normalCounter]) ||
//							isInvalidNormal(mesh.Zn[normalCounter])) {
//							usePrecomputed = true;
//						}
//						else {
//							normal.x = mesh.Xn[normalCounter];
//							normal.y = mesh.Yn[normalCounter];
//							normal.z = mesh.Zn[normalCounter];
//						}
//						normalCounter++;
//					}
//					else {
//						usePrecomputed = true;
//					}
//
//					if (usePrecomputed) {
//						auto it = smoothNormals.find(key);
//						if (it != smoothNormals.end()) {
//							normal = it->second;
//						}
//					}
//
//					vertexClusterToNormal[key] = normal;
//
//					aod.Xn = normal.x;
//					aod.Yn = normal.y;
//					aod.Zn = normal.z;
//				}
//			}
//
//			listavertici.push_back(aod);
//		}
//
//		// LETTURA UV E VERTEX COLOR
//		unsigned int size = listavertici.size();
//
//		// LETTURA VERTEX COLOR
//		if (face.vcolors_flag == true) {
//			listavertici[size - 3].R = (tri.vc[0] >= 0) ? mesh.R[tri.vc[0]] : 1.0f;
//			listavertici[size - 3].G = (tri.vc[0] >= 0) ? mesh.G[tri.vc[0]] : 1.0f;
//			listavertici[size - 3].B = (tri.vc[0] >= 0) ? mesh.B[tri.vc[0]] : 1.0f;
//			listavertici[size - 3].A = (tri.vc[0] >= 0) ? mesh.A[tri.vc[0]] : 1.0f;
//
//			listavertici[size - 2].R = (tri.vc[1] >= 0) ? mesh.R[tri.vc[1]] : 1.0f;
//			listavertici[size - 2].G = (tri.vc[1] >= 0) ? mesh.G[tri.vc[1]] : 1.0f;
//			listavertici[size - 2].B = (tri.vc[1] >= 0) ? mesh.B[tri.vc[1]] : 1.0f;
//			listavertici[size - 2].A = (tri.vc[1] >= 0) ? mesh.A[tri.vc[1]] : 1.0f;
//
//			listavertici[size - 1].R = (tri.vc[2] >= 0) ? mesh.R[tri.vc[2]] : 1.0f;
//			listavertici[size - 1].G = (tri.vc[2] >= 0) ? mesh.G[tri.vc[2]] : 1.0f;
//			listavertici[size - 1].B = (tri.vc[2] >= 0) ? mesh.B[tri.vc[2]] : 1.0f;
//			listavertici[size - 1].A = (tri.vc[2] >= 0) ? mesh.A[tri.vc[2]] : 1.0f;
//		}
//
//		// LETTURA UV SET 0
//		if (face.uv_set0_flag == true) {
//			listavertici[size - 3].U1 = mesh.U1[tri.uv0[0]];
//			listavertici[size - 3].V1 = mesh.V1[tri.uv0[0]];
//
//			listavertici[size - 2].U1 = mesh.U1[tri.uv0[1]];
//			listavertici[size - 2].V1 = mesh.V1[tri.uv0[1]];
//
//			listavertici[size - 1].U1 = mesh.U1[tri.uv0[2]];
//			listavertici[size - 1].V1 = mesh.V1[tri.uv0[2]];
//		}
//
//		// LETTURA UV SET 1
//		if (face.uv_set1_flag == true) {
//			listavertici[size - 3].U2 = mesh.U2[tri.uv1[0]];
//			listavertici[size - 3].V2 = mesh.V2[tri.uv1[0]];
//
//			listavertici[size - 2].U2 = mesh.U2[tri.uv1[1]];
//			listavertici[size - 2].V2 = mesh.V2[tri.uv1[1]];
//
//			listavertici[size - 1].U2 = mesh.U2[tri.uv1[2]];
//			listavertici[size - 1].V2 = mesh.V2[tri.uv1[2]];
//		}
//	}
//
//	return listavertici;
//}

#endif
