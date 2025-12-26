#include "stdafx.h"
#include "MA/MA_Classes.h"
#include "MA/MA_Functions.h"
#include "Misc_Functions.h"


bool MA_LinkNodes (MA_IMPORT &MA)
{
	// Converte tutte le stringhe in uppercase
	for (Layer& l : MA.Layer)
		l.name = toUpper(l.name);

	for (Transform& t : MA.Transform)
	{
		t.name = toUpper(t.name);
		t.parent = toUpper(t.parent);
		t.layer = toUpper(t.layer);
	}

	for (Mesh& m : MA.Mesh)
	{
		m.name = toUpper(m.name);
		m.parent = toUpper(m.parent);
		m.layer = toUpper(m.layer);
		for (string& mat_name : m.material_name)
			mat_name = toUpper(mat_name);
	}

	for (GroupId& gi : MA.GroupId)
		gi.name = toUpper(gi.name);

	for (GroupParts& gp : MA.GroupParts)
		gp.name = toUpper(gp.name);

	for (ShadingEngine& se : MA.ShadingEngine)
	{
		se.name = toUpper(se.name);
		se.surfaceShader = toUpper(se.surfaceShader);
		se.volumeShader = toUpper(se.volumeShader);
		se.displacementShader = toUpper(se.displacementShader);
	}

	for (Camera& c : MA.Camera)
	{
		c.name = toUpper(c.name);
		c.parent = toUpper(c.parent);
		c.layer = toUpper(c.layer);
	}

	for (ConnectAttr& ca : MA.ConnectAttr)
	{
		ca.firstname = toUpper(ca.firstname);
		ca.firstattribute = toUpper(ca.firstattribute);
		ca.secondname = toUpper(ca.secondname);
		ca.secondattribute = toUpper(ca.secondattribute);
	}


	// CONNESSIONE LAYERS: assegna i layers a mesh, transform e camera leggendo i ConnectAttr
	for (Layer l : MA.Layer)
		for (ConnectAttr ca : MA.ConnectAttr)
			if (l.name == ca.firstname && ca.firstattribute == "DI")
			{
				for (Mesh& m : MA.Mesh)
					if (m.parent == ca.secondname && ca.secondattribute == "DO")
					{
						m.layer = l.name;
						break;
					}
				for (Transform& t : MA.Transform)
					if (t.name == ca.secondname && ca.secondattribute == "DO")
					{
						t.layer = l.name;
						break;
					}
				for (Camera& c : MA.Camera)
					if (c.name == ca.secondname && ca.secondattribute == "DO")
					{
						c.layer = l.name;
						break;
					}
			}


	// ASSEGNAZIONE LAYERS A MESHES: i layers sono assegnati sempre a Transform. Questo blocco li assegna alle meshes, anche in caso di gerarchie
	// multiple di transforms. La mesh prende il layer del transform ad essa più vicino in ordine di parentela
	unordered_map <string, const Transform*> transformMap;
	for (const auto& transform : MA.Transform)
		transformMap[transform.name] = &transform;
	
	for (Mesh& mesh : MA.Mesh)						// Per ogni mesh, risali la gerarchia dei transform per trovare il layer
	{
		if (!mesh.layer.empty())					// Se c'è già un layer salvato, passa alla mesh successiva
			continue;

		string currentParent = mesh.parent;
		while (!currentParent.empty())				// Risali la gerarchia finché non trovi un layer o finisci i parent
		{
			auto it = transformMap.find(currentParent);
			if (it == transformMap.end())			// Transform parent non trovato, interrompi
				break;

			const Transform* transform = it->second;

			if (!transform->layer.empty())			// Se questo transform ha un layer assegnato, usalo
			{
				mesh.layer = transform->layer;
				break;								// Trovato il layer, non proseguire oltre
			}

			currentParent = transform->parent;		// Altrimenti passa al parent del transform
		}
	}


	// CONNESSIONE MATERIAL - SHADINGENGINE: assegna surface, displacement e volume shader allo ShadingEngine
	for (ShadingEngine& se : MA.ShadingEngine)
		for (ConnectAttr ca : MA.ConnectAttr)
		{
			if (se.name == ca.secondname && ca.secondattribute == "SS")
			{
				se.surfaceShader = ca.firstname;
				break;
			}
			if (se.name == ca.secondname && ca.secondattribute == "VS")
			{
				se.volumeShader = ca.firstname;
				break;
			}
			if (se.name == ca.secondname && ca.secondattribute == "DS")
			{
				se.displacementShader = ca.firstname;
				break;
			}
		}


	// CONNESSIONE SHADINGENGINE - MESH: assegna lo ShadingEngine alle mesh
	for (Mesh& m : MA.Mesh)
		for (ConnectAttr ca : MA.ConnectAttr)
			if (m.name == ca.firstname && ca.firstattribute == "IOG" && ca.secondattribute == "DSM")								// Materiale singolo
			{
				m.material_name.push_back(ca.secondname);
				break;
			}
			else if (m.name == ca.firstname && ca.firstattribute.find("IOG.OG[") != string::npos && ca.secondattribute == "DSM")	// Multimateriale
			{
				string temp = ca.firstattribute.substr(ca.firstattribute.find("IOG.OG[") + 7);
				unsigned int index = stoi(temp.substr(0, temp.find("]")));
				if (index + 1 > m.material_name.size())
					m.material_name.resize(index + 1);
				m.material_name[index] = ca.secondname;
			}


	// INSERIMENTO GROUPPARTS NELLA MESH (SE NON ESPLICITAMENTE SALVATO NELLA MESH)
	for (Mesh& m : MA.Mesh)
	{
		for (ConnectAttr ca : MA.ConnectAttr)
		{
			if (ca.secondname == m.name &&
				ca.secondattribute.find("IOG.OG[") != string::npos &&
				ca.secondattribute.find("].GID") != string::npos &&
				ca.firstattribute == "ID")
			{
				string temp = ca.secondattribute.substr(ca.secondattribute.find("IOG.OG[") + 7);
				unsigned int index = stoi(temp.substr(0, temp.find("]")));
				for (ConnectAttr ca2 : MA.ConnectAttr)
					for (GroupParts gp : MA.GroupParts)
						if (ca2.firstname == ca.firstname &&
							ca2.firstattribute == "ID" &&
							ca.secondname == gp.name &&
							ca.secondattribute == "GI")
						{
							if (index + 1 > m.groupParts.size())
								m.groupParts.resize(index + 1);
							m.groupParts[index] = gp.ComponentList;
							break;
						}
			}
		}
	}

	return true;
}