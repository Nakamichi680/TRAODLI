#include "stdafx.h"
#include "MA/MA_Classes.h"
#include "MA/MA_Functions.h"
#include "MATH/math_Functions.h"
#include "TRAOD/CLN/CLN_Functions.h"


// Converte i triangoli di una mesh in triangoli per collisioni
bool CLN_MeshToTriangles (const Mesh& mesh, const vector <ShadingEngine> &SEngine, vector <AOD_CollisionTriangle> &TriangleList)
{
	for (unsigned int f = 0; f < mesh.Face.size(); f++)
	{
		if (mesh.Face[f].Type == PolyType::UNK)
		{
			msg(msg::TGT::FILE_CONS, msg::TYP::ERR) << "Mesh " << mesh.name << " polytype error. Only tris/quads are supported!";
			return false;
		}

		// Ricerca faccia nella lista dei groupParts per trovare il suo shadingengine
		string shadingengine, material;
		bool found = false;
		if (mesh.material_name.size() == 1 && mesh.groupParts.size() == 0)		// Se la mesh ha un materiale unico (no groupParts)
		{
			shadingengine = mesh.material_name[0];
			for (ShadingEngine se : SEngine)
				if (se.name == shadingengine)
				{
					material = se.surfaceShader;
					break;
				}
		}
		else																	// Se la mesh è multimateriale
			for (unsigned int m = 0; m < mesh.material_name.size() && !found; m++)
				if (find(mesh.groupParts[m].begin(), mesh.groupParts[m].end(), f) != mesh.groupParts[m].end())
				{
					shadingengine = mesh.material_name[m];
					for (ShadingEngine se : SEngine)
						if (se.name == shadingengine)
						{
							material = se.surfaceShader;
							found = true;
							break;
						}
				}

		// Lettura valori vertici, calcolo normal e calcolo attribute
		AOD_CollisionTriangle triangle1, triangle2;
		int v1, v2, v3, v4;
		bool isQuad;
		getFaceVertices(mesh, f, v1, v2, v3, v4, isQuad);
		switch (mesh.Face[f].Type)
		{
		case (PolyType::TRI):
			triangle1.name = mesh.name;
			triangle1.p1 = XYZ(mesh.X[v1], mesh.Y[v1], mesh.Z[v1]);
			triangle1.p2 = XYZ(mesh.X[v2], mesh.Y[v2], mesh.Z[v2]);
			triangle1.p3 = XYZ(mesh.X[v3], mesh.Y[v3], mesh.Z[v3]);
			triangle1.normal = calculateFaceNormal(triangle1.p1, triangle1.p2, triangle1.p3);
			triangle1.attribute = CLN_GetAttributeFromMaterial(material);
			TriangleList.push_back(triangle1);
			break;
		case (PolyType::QUAD):
			XYZ p1(mesh.X[v1], mesh.Y[v1], mesh.Z[v1]);
			XYZ p2(mesh.X[v2], mesh.Y[v2], mesh.Z[v2]);
			XYZ p3(mesh.X[v3], mesh.Y[v3], mesh.Z[v3]);
			XYZ p4(mesh.X[v4], mesh.Y[v4], mesh.Z[v4]);
			float v13_distance = CalcDistance3D(p1, p3);
			float v24_distance = CalcDistance3D(p2, p4);
			if (v13_distance < v24_distance)
			{
				triangle1.name = triangle2.name = mesh.name;
				triangle1.p1 = p1;
				triangle1.p2 = p2;
				triangle1.p3 = p4;
				triangle2.p1 = p2;
				triangle2.p2 = p3;
				triangle2.p3 = p4;
				triangle1.normal = calculateFaceNormal(triangle1.p1, triangle1.p2, triangle1.p3);
				triangle2.normal = calculateFaceNormal(triangle2.p1, triangle2.p2, triangle2.p3);
				triangle1.attribute = triangle2.attribute = CLN_GetAttributeFromMaterial(material);
				TriangleList.push_back(triangle1);
				TriangleList.push_back(triangle2);
			}
			else
			{
				triangle1.name = triangle2.name = mesh.name;
				triangle1.p1 = p1;
				triangle1.p2 = p2;
				triangle1.p3 = p3;
				triangle2.p1 = p1;
				triangle2.p2 = p3;
				triangle2.p3 = p4;
				triangle1.normal = calculateFaceNormal(triangle1.p1, triangle1.p2, triangle1.p3);
				triangle2.normal = calculateFaceNormal(triangle2.p1, triangle2.p2, triangle2.p3);
				triangle1.attribute = triangle2.attribute = CLN_GetAttributeFromMaterial(material);
				TriangleList.push_back(triangle1);
				TriangleList.push_back(triangle2);
			}
		}
	}
	return true;
}