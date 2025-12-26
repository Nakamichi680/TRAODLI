#include "stdafx.h"
#include "MA/MA_Classes.h"


void MA_Parse_Camera (unsigned int *linecount, ifstream &MayaASCII, MA_IMPORT &MA)
{
	string nodename = "-n \"";
	string nodeparent = "-p \"";
	string nodecap = "setAttr \".cap\" -type \"double2\" ";
	string nodefl = "setAttr \".fl\" ";
	string nodecoi = "setAttr \".coi\" ";
	unsigned int linecount2 = 0;													// Serve solo a evitare di scambiare il primo createNode con i successivi
	streamoff prevline = MayaASCII.tellg();
	Camera tempnode;

	for (string line; getline(MayaASCII, line);)									// Legge ogni riga del file
	{
		(*linecount)++;
		linecount2++;

		if (line.size() >= 2 && line[0] == '/' && line[1] == '/')									// SALTA LA LINEA SE E' UN COMMENTO
		{
			prevline = MayaASCII.tellg();
			continue;
		}

		if (line.find("createNode camera") != string::npos && linecount2 == 1)				// NOME E PARENT
		{
			prevline = MayaASCII.tellg();
			if ((line.find(';')) == string::npos)
			{
				string temp;
				getline(MayaASCII, temp, ';');
				line.append(temp);
			}
			string temp1, temp2;
			temp1 = temp2 = line;

			if (temp1.find(nodename) != string::npos)
			{
				temp1.erase(0, (temp1.find(nodename) + nodename.length()));			// Cancella fino all'inizio del nome del nodo
				tempnode.name = temp1.substr(0, temp1.find("\""));					// Salva il nome del nodo
			}
			
			if (temp2.find(nodeparent) != string::npos)
			{
				temp2.erase(0, (temp2.find(nodeparent) + nodeparent.length()));		// Cancella fino all'inizio del nome del genitore del nodo
				tempnode.parent = temp2.substr(0, temp2.find("\""));				// Salva il nome del genitore del nodo
			}
			MayaASCII.seekg(prevline);
			continue;
		}

		if (line.find(nodecap) != string::npos)											// HORIZONTAL/VERTICAL FILM APERTURE
		{
			prevline = MayaASCII.tellg();
			if ((line.find(';')) == string::npos)
			{
				string temp;
				getline(MayaASCII, temp, ';');
				line.append(temp);
			}
			line.erase(0, (line.find(nodecap) + nodecap.length()));					// Cancella fino all'inizio del set di valori
			istringstream temp1(line);
			string hfa, vfa;
			temp1 >> hfa >> vfa;													// Estrae i valori hfa e vfa
			tempnode.hfa = stof(hfa);
			tempnode.vfa = stof(vfa);
			MayaASCII.seekg(prevline);
			continue;
		}

		if (line.find(nodefl) != string::npos)											// FOCAL LENGHT
		{
			prevline = MayaASCII.tellg();
			if ((line.find(';')) == string::npos)
			{
				string temp;
				getline(MayaASCII, temp, ';');
				line.append(temp);
			}
			line.erase(0, (line.find(nodefl) + nodefl.length()));					// Cancella fino all'inizio del valore
			istringstream temp1(line);
			string fl;
			temp1 >> fl;															// Estrae il valore fl
			tempnode.fl = stof(fl);
			MayaASCII.seekg(prevline);
			continue;
		}

		if (line.find(nodecoi) != string::npos)											// CENTER OF INTEREST
		{
			prevline = MayaASCII.tellg();
			if ((line.find(';')) == string::npos)
			{
				string temp;
				getline(MayaASCII, temp, ';');
				line.append(temp);
			}
			line.erase(0, (line.find(nodecoi) + nodecoi.length()));					// Cancella fino all'inizio del valore
			istringstream temp1(line);
			string coi;
			temp1 >> coi;															// Estrae il valore coi
			tempnode.coi = stof(coi);
			MayaASCII.seekg(prevline);
			continue;
		}

		// Stringhe di uscita
		if ((line.find("createNode ") != string::npos && linecount2 > 1) ||
			line.find("select ") != string::npos ||
			line.find("relationship ") != string::npos ||
			line.find("connectAttr ") != string::npos)
		{
			MA.Camera.push_back(tempnode);
			MayaASCII.seekg(prevline);
			(*linecount)--;
			return;
		}

		prevline = MayaASCII.tellg();
	}
	return;
}