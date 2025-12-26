#include "stdafx.h"
#include "Classes.h"
#include "MA/MA_Classes.h"
#include "MA/MA_Functions.h"
#include "TRAOD/CLN/CLN_Functions.h"
#include "Misc_Functions.h"


bool Export_COLLISIONS (MA_IMPORT &MA, string layername)
{
	if (!isValidFilename(layername))	// Se il layer contiene caratteri non validi \/:?"<>|*
	{
		msg(msg::TGT::FILE_CONS, msg::TYP::ERR) << "Layer " << layername << ": invalid name. Skipping...";
		return false;
	}


	// Creazione nome file di output
	string levelname = layername.substr(0, layername.size() - 11);		// Rimuove "_Collisions", rimane solo il nome del livello/cutscene
	string filename = levelname;
	filename.append(".CLN");


	msg(msg::TGT::FILE_CONS, msg::TYP::LOG) << "Exporting layer " << layername << " to " << filename << ".";


	// Prepara la lista dei triangoli
	vector <AOD_CollisionTriangle> TriangleList
		;
	for (unsigned int m = 0; m < MA.Mesh.size(); m++)
		if (MA.Mesh[m].layer == layername)					// Se la mesh corrente è associata al layer corrente, viene esportata
		{
			// Applica Points, scalature, rotazioni e traslazioni del transform legato alla mesh
			MA_ApplyTransformsToMesh(MA, m);


			// Legge le facce della mesh ed esporta i triangoli delle collisioni
			if (!CLN_MeshToTriangles(MA.Mesh[m], MA.ShadingEngine, TriangleList))
			{
				msg(msg::TGT::FILE_CONS, msg::TYP::ERR) << "Error while reading mesh: " << MA.Mesh[m].name << ". Skipping...";
				continue;
			}
		}

	// La funzione termina se non è stato trovato nemmeno un triangolo
	if (TriangleList.size() == 0)
	{
		msg(msg::TGT::FILE_CONS, msg::TYP::ERR) << levelname << " collision triangle list is empty. Nothing will be exported.";
		return false;
	}


	// Scrittura dati raw
	ostringstream COLLISIONS_DATA;
	if (!CLN_Write_Collisions(TriangleList,	COLLISIONS_DATA, 10, 30, 260.0f))
		return false;


	// Creazione file di output
	fstream output;											// File di output
	output.open(filename, fstream::in | fstream::out | fstream::binary | fstream::trunc);
	output << COLLISIONS_DATA.str();
	output.close();

	msg(msg::TGT::FILE_CONS, msg::TYP::LOG) << "Layer " << layername << " exported succesfully.";

	return true;
}