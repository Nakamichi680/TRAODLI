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


	// Triangoli, attributi e octree
	vector <char> data;
	if (!CLN_BuildFromScene(MA, layername, data))
		return false;


	// Creazione file di output
	ofstream output(filename, ios::binary);
	output.write(data.data(), data.size());
	output.close();

	msg(msg::TGT::FILE_CONS, msg::TYP::LOG) << "Layer " << layername << " exported succesfully.";

	return true;
}