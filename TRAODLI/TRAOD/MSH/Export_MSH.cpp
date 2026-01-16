#include "stdafx.h"
#include "Classes.h"
#include "MA/MA_Classes.h"
#include "MA/MA_Functions.h"
#include "TRAOD/MSH/MSH_Functions.h"
#include "Misc_Functions.h"


bool fileExists (string path)
{
	struct stat buffer;
	return (stat(path.c_str(), &buffer) == 0);
}


string makeUniqueFilename (string baseName)
{
	if (!fileExists(baseName))
		return baseName;

	string name = baseName;
	string extension;
	string stem = baseName;

	// Separazione estensione (se presente)
	size_t dotPos = baseName.find_last_of('.');
	if (dotPos != string::npos)
	{
		stem = baseName.substr(0, dotPos);
		extension = baseName.substr(dotPos);	// include il punto
	}

	// Genera filename_1, filename_2, ...
	int counter = 1;
	while (true)
	{
		ostringstream oss;
		oss << stem << "_" << counter << extension;
		string candidate = oss.str();

		if (!fileExists(candidate))
			return candidate;

		++counter;
	}
}


bool Export_MSH (MA_IMPORT &MA, string layername)
{
	// Creazione nome file di output
	string prefix = "MSH_";
	string mshname;
	string rest = layername.substr(prefix.size());
	if (rest.empty())				// Se non c'è null dopo il prefisso MSH_
	{
		msg(msg::TGT::FILE_CONS, msg::TYP::ERR) << "Layer " << layername << ": invalid name. Skipping...";
		return false;
	}

	size_t pos = rest.find('_');	// Cerca il secondo underscore _

	if (pos == string::npos)		// Se non c'è il secondo underscore prende tutta la parte rimanente della stringa
		mshname = rest;
	else if (pos == 0)				// Se il secondo underscore è subito dopo il primo
	{
		msg(msg::TGT::FILE_CONS, msg::TYP::ERR) << "Layer " << layername << ": invalid name. Skipping...";
		return false;
	}
	else							// Se il secondo underscore è presente ed è in una posizione valida
		mshname = rest.substr(0, pos);

	if (!isValidFilename(mshname))	// Se il layer contiene caratteri non validi \/:?"<>|*
	{
		msg(msg::TGT::FILE_CONS, msg::TYP::ERR) << "Layer " << layername << ": invalid name. Skipping...";
		return false;
	}

	mshname = mshname.append(".MSH");
	//string filename = makeUniqueFilename(mshname);
	string filename = mshname;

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
	   
			// Assegnazione nome mesh e ID materiale
			msg(msg::TGT::FILE, msg::TYP::LOG) << "Setting up mesh attributes...";
			out.name = MA.Mesh[m].name;

			out.Material = 0;

			if (!MA.Mesh[m].material_name.empty())
				for (ShadingEngine se : MA.ShadingEngine)
				{
					if (MA.Mesh[m].material_name[0] == se.name && se.surfaceShader.find("_MATERIAL_N") != string::npos)
					{
						string temp = se.surfaceShader.substr(se.surfaceShader.find("_MATERIAL_N") + 11);
						out.Material = isValidInteger(temp) ? stoi(temp) : 0;
					}
					else if (MA.Mesh[m].material_name[0] == se.name && se.surfaceShader.find("_MATERIAL_") != string::npos)
					{
						string temp = se.surfaceShader.substr(se.surfaceShader.find("_MATERIAL_") + 10);
						out.Material = isValidInteger(temp) ? -stoi(temp) : 0;
					}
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
	ostringstream MSH_DATA;
	if (!MSH_Write_Meshes(MSH_DATA, MeshesList))
		return false;
	

	// Creazione file di output
	fstream output;											// File di output
	output.open(filename, fstream::in | fstream::out | fstream::binary | fstream::trunc);
	output << MSH_DATA.str();
	output.close();

	msg(msg::TGT::FILE_CONS, msg::TYP::LOG) << "Layer " << layername << " exported succesfully.";

	return true;
}