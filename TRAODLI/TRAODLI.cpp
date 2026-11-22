#include "stdafx.h"
#include "Classes.h"
#include "MA/MA_Functions.h"
#include "TRAOD/ZONE/Zone_Functions.h"
#include "TRAOD/CLN/CLN_Functions.h"
#include "TRAOD/MSH/MSH_Functions.h"
#include "Misc_Functions.h"
#include "TRAOD/GMX/GMX_Functions.h"
#include "TRAOD/LEVEL/LEVEL_Functions.h"
#include "TRAOD/SCX/SMALL_Compiler.h"
ofstream msg_file_stream;
TRAODLI_IO_CLASS TRAODLI_IO;							// Classe Input/Output globale per TRAODLI
D3DPRIMITIVETYPE primitiveType;


int main(int argc, char **argv)
{
	primitiveType = D3DPRIMITIVETYPE::D3DPT_TRIANGLESTRIP;

	chrono::steady_clock::time_point begin = chrono::steady_clock::now();
	msgInit();
	if (argc >= 4 && _stricmp(argv[1], "--build") == 0)					// Per il level editor: GMX / .GMX.CLZ della cartella del livello, senza console
		return Build_Level(argv[2], argv[3]) ? 0 : 1;
	if (argc >= 5 && _stricmp(argv[1], "--chr") == 0)					// Per il level editor: il CHR di Characters<NOME>.MA scritto in un file
		return Write_CharacterFile(argv[2], argv[3], argv[4]) ? 0 : 1;
	if (argc >= 4 && _stricmp(argv[1], "--make") == 0)					// Per il level editor: file del gioco (RMX, EVX, ...) scritti nella cartella del livello
	{
		vector <string> extensions;
		for (int i = 3; i < argc; i++)
			extensions.push_back(argv[i]);
		return Make_LevelFiles(argv[2], extensions) ? 0 : 1;
	}
	if (argc > 1 && strlen(argv[1]) > 2 && _stricmp(argv[1] + strlen(argv[1]) - 2, ".p") == 0)	// Prova del compilatore Small su un sorgente .p (confronto con il .amx accanto)
		return SMALL_TestFile(argv[1]) ? 0 : 1;
	if (argc > 1 && strlen(argv[1]) > 4 && _stricmp(argv[1] + strlen(argv[1]) - 4, ".amx") == 0)
		return SMALL_RegenerateSource(argv[1]) ? 0 : 1;
	msg(msg::TGT::FILE_CONS, msg::TYP::OVR) << "Tomb Raider - The Angel of Darkness Level Importer by Nakamichi680\n";
	msg(msg::TGT::FILE_CONS, msg::TYP::OVR) << "Version 0.251229\n";

	msg(msg::TGT::FILE_CONS, msg::TYP::LOG) << "Initializing IO";
	if (!TRAODLI_IO_Init(argv))						// Se c'è qualsiasi errore in fase di avvio il programma termina
		return Fatal_Error_Terminate();

	if (TRAODLI_IO.input != InputType::MA)			// Cartella di un livello estratto da TRAODLE o test del GMX
	{
		bool ok = TRAODLI_IO.input == InputType::LEVEL ? Import_Level() : GMX_RoundTrip();
		chrono::steady_clock::time_point end = chrono::steady_clock::now();
		if (ok)
			msg(msg::TGT::FILE_CONS, msg::TYP::LOG) << green << "Operation completed in " << chrono::duration_cast<chrono::seconds>(end - begin).count() << " seconds." << dark_white;
		else
			msg(msg::TGT::FILE_CONS, msg::TYP::ERR) << "Operation completed with errors or differences.";
		cout << endl;
		system("pause");
		SetConsoleTitle(TRAODLI_IO.Console_OldTitle);
		msg_file_stream.close();
		return ok ? 0 : 1;
	}

	msg(msg::TGT::FILE_CONS, msg::TYP::LOG) << "Reading file Maya ASCII: " << TRAODLI_IO.file_ma;
	SetCurrentDirectory(TRAODLI_IO.folder_ma_lpwstr);		// Imposta la cartella di input come attiva
	MA_IMPORT MA;
	MA_Parse(TRAODLI_IO.file_ma, MA);
	msg(msg::TGT::FILE_CONS, msg::TYP::LOG) << "Parsing completed.";


	/*for (unsigned int m = 0; m < MA.Mesh.size(); m++)
{
	msg(msg::TGT::CONS, msg::TYP::DBG) << "Mesh Name: " << MA.Mesh[m].name;
	for (unsigned int j = 0; j < MA.Mesh[m].groupPart.size(); j++)
	{
		msg(msg::TGT::CONS, msg::TYP::OVR) << "\n Group part " << j << ": ";
		for (unsigned int l = 0; l < MA.Mesh[m].groupPart[j].size(); l++)
			msg(msg::TGT::CONS, msg::TYP::OVR) << MA.Mesh[m].groupPart[j][l] << " ";
	}
}*/
	/*for (unsigned int m = 0; m < MA.Mesh.size(); m++)
	{
		msg(msg::TGT::FILE, msg::TYP::DBG) << "----------- MESH #" << m;
		msg(msg::TGT::FILE, msg::TYP::DBG) << "Name: " << MA.Mesh[m].name;
		msg(msg::TGT::FILE, msg::TYP::DBG) << "Parent: " << MA.Mesh[m].parent;
		msg(msg::TGT::FILE, msg::TYP::DBG) << "X size: " << MA.Mesh[m].X.size();
		msg(msg::TGT::FILE, msg::TYP::DBG) << "Y size: " << MA.Mesh[m].Y.size();
		msg(msg::TGT::FILE, msg::TYP::DBG) << "Z size: " << MA.Mesh[m].Z.size();
		msg(msg::TGT::FILE, msg::TYP::DBG) << "Xn size: " << MA.Mesh[m].Xn.size();
		msg(msg::TGT::FILE, msg::TYP::DBG) << "Yn size: " << MA.Mesh[m].Yn.size();
		msg(msg::TGT::FILE, msg::TYP::DBG) << "Zn size: " << MA.Mesh[m].Zn.size();
		msg(msg::TGT::FILE, msg::TYP::DBG) << "R size: " << MA.Mesh[m].R.size();
		msg(msg::TGT::FILE, msg::TYP::DBG) << "G size: " << MA.Mesh[m].G.size();
		msg(msg::TGT::FILE, msg::TYP::DBG) << "B size: " << MA.Mesh[m].B.size();
		msg(msg::TGT::FILE, msg::TYP::DBG) << "A size: " << MA.Mesh[m].A.size();
		msg(msg::TGT::FILE, msg::TYP::DBG) << "U1 size: " << MA.Mesh[m].U1.size();
		msg(msg::TGT::FILE, msg::TYP::DBG) << "V1 size: " << MA.Mesh[m].V1.size();
		msg(msg::TGT::FILE, msg::TYP::DBG) << "U2 size: " << MA.Mesh[m].U2.size();
		msg(msg::TGT::FILE, msg::TYP::DBG) << "V2 size: " << MA.Mesh[m].V2.size();
		msg(msg::TGT::FILE, msg::TYP::DBG) << "Edge size: " << MA.Mesh[m].Edge.size();
		msg(msg::TGT::FILE, msg::TYP::DBG) << "Face size: " << MA.Mesh[m].Face.size();
		msg(msg::TGT::FILE, msg::TYP::DBG) << "";
	}*/

	
	msg(msg::TGT::FILE_CONS, msg::TYP::LOG) << "Linking nodes...";
	if (!MA_LinkNodes(MA))
		return -1;


	// Esportazione file per tipologia
	CreateDirectory(TRAODLI_IO.folder_output_lpwstr, NULL);		// Crea la cartella di output
	SetCurrentDirectory(TRAODLI_IO.folder_output_lpwstr);		// Imposta la cartella di output come attiva
	for (Layer l : MA.Layer)
	{
		msg(msg::TGT::FILE_CONS, msg::TYP::LOG) << "Reading layer: " << l.name;

		if (l.name.find("BOUNDING_BOXES") != string::npos)	// Salta i layer contenenti bounding boxes
			continue;

		if (l.name.find("COLLISIONS_OCTREE") != string::npos)	// Salta i layer contenenti gli octree delle collisioni
			continue;

		if (l.name.substr(0, 4) == "MSH_")				// Esporta 1 file MSH
		{
			if (!Export_MSH(MA, l.name))
				msg(msg::TGT::FILE_CONS, msg::TYP::ERR) << "MSH exporting completed with error(s)";
		}

		if (isValidZoneName(l.name, "ROOMS"))			// Esporta 1 file ROOMS
		{
			if (!Export_ROOMS(MA, l.name))
				msg(msg::TGT::FILE_CONS, msg::TYP::ERR) << "ROOMS exporting completed with error(s)";
		}

		if (isValidZoneName(l.name, "OBJECTS"))			// Esporta 1 file OBJECTS
		{
			if (!Export_OBJECTS(MA, l.name))
				msg(msg::TGT::FILE_CONS, msg::TYP::ERR) << "OBJECTS exporting completed with error(s)";
		}

		if (l.name.find("COLLISIONS") != string::npos)	// Esporta 1 file CLN
		{
			if (!Export_COLLISIONS(MA, l.name))
				msg(msg::TGT::FILE_CONS, msg::TYP::ERR) << "COLLISIONS exporting completed with error(s)";
		}
	}


	//msg(msg::TGT::FILE_CONS, msg::TYP::LOG) << "Writing OBJ file(s)...";
	//for (unsigned int m = 0; m < MA.Mesh.size(); m++)
		//ExportOBJ(MA.Mesh[m].name, MA.Mesh[m]);
	



	//cout << endl << endl << "--------------------  TRANSFORMS  ----------------";
	/*for (unsigned int i = 0; i < MA.Transform.size(); i++)
	{
		cout << endl << i << ")" << endl;
		cout << "name: " << MA.Transform[i].name << endl;
		cout << "parent: " << MA.Transform[i].parent << endl;
		cout << "trasl: " << MA.Transform[i].tX << " " << MA.Transform[i].tY << " " << MA.Transform[i].tZ << endl;
		cout << "rot: " << MA.Transform[i].rX << " " << MA.Transform[i].rY << " " << MA.Transform[i].rZ << endl;
		cout << "scal: " << MA.Transform[i].sX << " " << MA.Transform[i].sY << " " << MA.Transform[i].sZ << endl;
	}*/

	//cout << endl << endl << "--------------------  CAMERAS  ----------------";

	/*for (unsigned int i = 0; i < MA.Camera.size(); i++)
	{
		cout << endl << i << ")" << endl;
		cout << "name: " << MA.Camera[i].name << endl;
		cout << "parent: " << MA.Camera[i].parent << endl;
		cout << "trasl: " << MA.Camera[i].tX << " " << MA.Camera[i].tY << " " << MA.Camera[i].tZ << endl;
		cout << "rot: " << MA.Camera[i].rX << " " << MA.Camera[i].rY << " " << MA.Camera[i].rZ << endl;
		cout << "scal: " << MA.Camera[i].sX << " " << MA.Camera[i].sY << " " << MA.Camera[i].sZ << endl;
		cout << "hfa: " << MA.Camera[i].hfa << endl;
		cout << "vfa: " << MA.Camera[i].vfa << endl;
		cout << "fl: " << MA.Camera[i].fl << endl;
		cout << "coi: " << MA.Camera[i].coi << endl;
	}*/

	/*cout << endl << endl << "--------------------  LAYERS  ----------------";
	for (unsigned int i = 0; i < MA.Layer.size(); i++)
	{
		cout << endl << i << ")" << endl;
		cout << "name: " << MA.Layer[i].name << endl;
	}*/

	for (unsigned int m = 0; m < MA.Mesh.size(); m++)
	{
		
		if (MA.Mesh[m].U1.size() == MA.Mesh[m].V1.size())
		{
			//for (unsigned int v = 0; v < MA.Mesh[m].U1.size(); v++)
				//debug << MA.Mesh[m].U1[v] << " " << MA.Mesh[m].V1[v] << " ";
		}

		//debug << endl;

		if (MA.Mesh[m].U2.size() == MA.Mesh[m].V2.size())
		{
			//for (unsigned int v = 0; v < MA.Mesh[m].U2.size(); v++)
				//debug << MA.Mesh[m].U2[v] << " " << MA.Mesh[m].V2[v] << " ";
		}

		//debug << endl;

		if (MA.Mesh[m].X.size() == MA.Mesh[m].Y.size() &&  MA.Mesh[m].Y.size() == MA.Mesh[m].Z.size())
		{
			//for (unsigned int v = 0; v < MA.Mesh[m].X.size(); v++)
				//debug << MA.Mesh[m].X[v] << " " << MA.Mesh[m].Y[v] << " " << MA.Mesh[m].Z[v] << " ";
		}

		//debug << endl;

		if (MA.Mesh[m].R.size() == MA.Mesh[m].G.size() && MA.Mesh[m].B.size() == MA.Mesh[m].A.size())
		{
			//for (unsigned int v = 0; v < MA.Mesh[m].R.size(); v++)
				//debug << MA.Mesh[m].R[v] << " " << MA.Mesh[m].G[v] << " " << MA.Mesh[m].B[v] << " " << MA.Mesh[m].A[v] << " ";
		}

		//debug << endl;

		if (MA.Mesh[m].Xn.size() == MA.Mesh[m].Yn.size() &&  MA.Mesh[m].Yn.size() == MA.Mesh[m].Zn.size())
		{
			//for (unsigned int v = 0; v < MA.Mesh[m].Xn.size(); v++)
				//debug << MA.Mesh[m].Xn[v] << " " << MA.Mesh[m].Yn[v] << " " << MA.Mesh[m].Zn[v] << " ";
		}

		//debug << endl;

		/*for (unsigned int e = 0; e < MA.Mesh[m].Edge.size(); e++)
		{
			debug << MA.Mesh[m].Edge[e].v1 << " " << MA.Mesh[m].Edge[e].v2 << " ";
			if (MA.Mesh[m].Edge[e].Type == EdgeType::HARD)
				debug <<  "HARD  ";
			else
				debug <<  "SMOOTH  ";
		}*/

		/*for (unsigned int f = 0; f < MA.Mesh[m].Face.size(); f++)
		{
			debug << "\nf ";
			if (MA.Mesh[m].Face[f].Type == PolyType::TRI)
			{
				debug << "3 " << MA.Mesh[m].Face[f].e1 << " " << MA.Mesh[m].Face[f].e2 << " " << MA.Mesh[m].Face[f].e3;
				if (MA.Mesh[m].Face[f].uv_set0_flag)
					debug << "\nmu 0 3 " << MA.Mesh[m].Face[f].uv01 << " " << MA.Mesh[m].Face[f].uv02 << " " << MA.Mesh[m].Face[f].uv03;
				if (MA.Mesh[m].Face[f].uv_set1_flag)
					debug << "\nmu 1 3 " << MA.Mesh[m].Face[f].uv11 << " " << MA.Mesh[m].Face[f].uv12 << " " << MA.Mesh[m].Face[f].uv13;
				if (MA.Mesh[m].Face[f].vcolors_flag)
					debug << "\nmc 0 3 " << MA.Mesh[m].Face[f].vc1 << " " << MA.Mesh[m].Face[f].vc2 << " " << MA.Mesh[m].Face[f].vc3;
			}
			if (MA.Mesh[m].Face[f].Type == PolyType::QUAD)
			{
				debug << "4 " << MA.Mesh[m].Face[f].e1 << " " << MA.Mesh[m].Face[f].e2 << " " << MA.Mesh[m].Face[f].e3 << " " << MA.Mesh[m].Face[f].e4;
				if (MA.Mesh[m].Face[f].uv_set0_flag)
					debug << "\nmu 0 4 " << MA.Mesh[m].Face[f].uv01 << " " << MA.Mesh[m].Face[f].uv02 << " " << MA.Mesh[m].Face[f].uv03 << " " << MA.Mesh[m].Face[f].uv04;
				if (MA.Mesh[m].Face[f].uv_set1_flag)
					debug << "\nmu 1 4 " << MA.Mesh[m].Face[f].uv11 << " " << MA.Mesh[m].Face[f].uv12 << " " << MA.Mesh[m].Face[f].uv13 << " " << MA.Mesh[m].Face[f].uv14;
				if (MA.Mesh[m].Face[f].vcolors_flag)
					debug << "\nmc 0 4 " << MA.Mesh[m].Face[f].vc1 << " " << MA.Mesh[m].Face[f].vc2 << " " << MA.Mesh[m].Face[f].vc3 << " " << MA.Mesh[m].Face[f].vc4;
			}
		}*/

		

	}

	chrono::steady_clock::time_point end = chrono::steady_clock::now();
	msg(msg::TGT::FILE_CONS, msg::TYP::LOG) << green << "Operation completed in " << chrono::duration_cast<chrono::seconds>(end - begin).count() << " seconds." << dark_white;
	cout << endl;
	system("pause");
	msg_file_stream.close();
	return 0;
}