#include "stdafx.h"
#include "Classes.h"
#include "MA/MA_Classes.h"
#include "MA/MA_Functions.h"
#include "TRAOD/ZONE/ZONE_Functions.h"
#include "Misc_Functions.h"


bool Export_ROOMS (MA_IMPORT &MA, string layername)
{
	if (!isValidFilename(layername))	// Se il layer contiene caratteri non validi \/:?"<>|*
	{
		msg(msg::TGT::FILE_CONS, msg::TYP::ERR) << "Layer " << layername << ": invalid name. Skipping...";
		return false;
	}

	// Creazione nome file di output
	string levelname = layername.substr(0, layername.size() - 10);		// Rimuove "_Z##_ROOMS", rimane solo il nome del livello/cutscene
	string zonename = layername.substr(layername.size() - 9, 3);		// Mantiene solo "Z##"	
	stringstream temp;
	temp << levelname << "." << zonename << ".Rooms";
	string filename = temp.str();
	msg(msg::TGT::FILE_CONS, msg::TYP::LOG) << "Exporting layer " << layername << " to " << filename << ".";

	// Prepara i vertici e le facce per ciascuna mesh
	vector <AOD_ZoneMesh> MeshesList;
	for (unsigned int m = 0; m < MA.Mesh.size(); m++)
		if (MA.Mesh[m].layer == layername)					// Se la mesh corrente è associata al layer corrente, viene esportata
		{
			AOD_ZoneMesh out;

			// Applica Points, scalature, rotazioni e traslazioni del transform legato alla mesh
			MA_ApplyTransformsToMesh(MA, m);

			msg(msg::TGT::FILE, msg::TYP::LOG) << "Cleaning up mesh: " << MA.Mesh[m].name;
			msg(msg::TGT::FILE, msg::TYP::LOG) << "Number of MA vertices: " << MA.Mesh[m].X.size();
			msg(msg::TGT::FILE, msg::TYP::LOG) << "Number of MA faces: " << MA.Mesh[m].Face.size();

			// Creazione lista vertici
			msg(msg::TGT::FILE, msg::TYP::LOG) << "Building Vertex list...";
			out.Vertices = MA_ConvertMeshToVertices(MA.Mesh[m]);
			msg(msg::TGT::FILE, msg::TYP::LOG) << "Number of AOD_ZoneMesh vertices: " << out.Vertices.size();

			// Preparazione lista facce
			msg(msg::TGT::FILE, msg::TYP::LOG) << "Building Triangle list...";
			out.Faces = MA_BuildTrisList(out.Vertices.size() / 3);
			msg(msg::TGT::FILE, msg::TYP::LOG) << "Number of AoD faces: " << out.Faces.size();

			// Rimozione triangoli degenerati, unione vertici con uguali attributi e rimozione triangoli sovrapposti
			msg(msg::TGT::FILE, msg::TYP::LOG) << "Optimizing Vertex and Triangle list...";
			MA_OptimizeVertices(out.Vertices, out.Faces);
			msg(msg::TGT::FILE, msg::TYP::LOG) << "Number of AOD_ZoneMesh vertices after optimization: " << out.Vertices.size();

			// Rimozione mesh con meno di tre vertici
			if (out.Vertices.size() < 3)
			{
				msg(msg::TGT::FILE_CONS, msg::TYP::ERR) << "Mesh " << MA.Mesh[m].name << " has less than 3 vertices. Skipping...";
				continue;
			}

			// Rimozione mesh con zero facce
			if (out.Faces.size() < 1)
			{
				msg(msg::TGT::FILE_CONS, msg::TYP::ERR) << "Mesh " << MA.Mesh[m].name << " has no faces. Skipping...";
				continue;
			}

			// Creazione tangents e binormals
			msg(msg::TGT::FILE, msg::TYP::LOG) << "Building Tangents and Binormals...";
			MA_BuildTangentsBinormals(out.Vertices, out.Faces);

			// Creazione triangle strip
			if (primitiveType == D3DPRIMITIVETYPE::D3DPT_TRIANGLESTRIP)
			{
				msg(msg::TGT::FILE, msg::TYP::LOG) << "Building Triangle Strip...";
				MA_BuildTriangleStrip(out.Faces, out.Triangle_strip);

				// Rimozione mesh con meno di tre indici
				if (out.Triangle_strip.size() < 3)
				{
					msg(msg::TGT::FILE_CONS, msg::TYP::ERR) << "Mesh " << MA.Mesh[m].name << " has less than 3 indices. Skipping...";
					continue;
				}
			}

			// Assegnazione nome mesh, nome stanza e ID materiale
			msg(msg::TGT::FILE, msg::TYP::LOG) << "Setting up mesh attributes...";
			out.name = MA.Mesh[m].name;
			string HashedName;
			stringstream temp2;
			temp2 << levelname << "_" << zonename << "_ROOM_";
			for (Transform t : MA.Transform)
				if (MA.Mesh[m].parent == t.name && (t.parent.find(temp2.str()) != string::npos))
				{
					size_t pos = t.parent.rfind('_');
					if (pos != string::npos && pos + 1 < t.parent.size())
						HashedName = t.parent.substr(pos + 1);
					if (!isValidHex32(HashedName))
					{
						msg(msg::TGT::FILE_CONS, msg::TYP::ERR) << t.parent << ": invalid room hash name.";
						continue;
					}
					out.room = HashedName;
					break;
				}

			out.Material = 0;

			if (!MA.Mesh[m].material_name.empty())
				for (ShadingEngine se : MA.ShadingEngine)
					if (MA.Mesh[m].material_name[0] == se.name && se.surfaceShader.find("_MATERIAL_") != string::npos)
					{
						string temp = se.surfaceShader.substr(se.surfaceShader.find("_MATERIAL_") + 10);
						out.Material = isValidInteger(temp) ? stoi(temp) : 0;
					}

			msg(msg::TGT::FILE, msg::TYP::LOG) << "Cleanup completed.";
			msg(msg::TGT::FILE, msg::TYP::LOG) << "";
			MeshesList.push_back(out);
		}

	// Esce dalla funzione se non è stata trovata nemmeno una mesh valida collegata al layer corrente
	if (MeshesList.size() == 0)
	{
		msg(msg::TGT::FILE_CONS, msg::TYP::ERR) << "Layer " << layername << ": no valid meshes found. Skipping...";
		return false;
	}


	// Scrittura dati raw
	ostringstream ZONE_ROOMS_DATA;
	if (!ZONE_Write_Rooms(ZONE_ROOMS_DATA, MeshesList))
		return false;


	// Creazione file di output
	fstream output;											// File di output
	output.open(filename, fstream::in | fstream::out | fstream::binary | fstream::trunc);
	output << ZONE_ROOMS_DATA.str();
	output.close();

	msg(msg::TGT::FILE_CONS, msg::TYP::LOG) << "Layer " << layername << " exported succesfully.";

	return true;
}