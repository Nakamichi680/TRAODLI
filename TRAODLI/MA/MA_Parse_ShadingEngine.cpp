#include "stdafx.h"
#include "MA/MA_Classes.h"


void MA_Parse_ShadingEngine (unsigned int *linecount, ifstream &MayaASCII, MA_IMPORT &MA)
{
	string nodename = "-n \"";
	unsigned int linecount2 = 0;													// Serve solo a evitare di scambiare il primo createNode con i successivi
	streamoff prevline = MayaASCII.tellg();
	ShadingEngine tempnode;

	for (string line; getline(MayaASCII, line);)									// Legge ogni riga del file
	{
		(*linecount)++;
		linecount2++;

		if (line.size() >= 2 && line[0] == '/' && line[1] == '/')									// SALTA LA LINEA SE E' UN COMMENTO
		{
			prevline = MayaASCII.tellg();
			continue;
		}

		if (line.find("createNode shadingEngine") != string::npos && linecount2 == 1)		// NOME
		{
			prevline = MayaASCII.tellg();
			if ((line.find(';')) == string::npos)
			{
				string temp;
				getline(MayaASCII, temp, ';');
				line.append(temp);
			}
			string temp1, temp2;
			temp1 = line;

			if (temp1.find(nodename) != string::npos)
			{
				temp1.erase(0, (temp1.find(nodename) + nodename.length()));			// Cancella fino all'inizio del nome del nodo
				tempnode.name = temp1.substr(0, temp1.find("\""));					// Salva il nome del nodo
			}
			MayaASCII.seekg(prevline);
			continue;
		}

		// Stringhe di uscita
		if ((line.find("createNode ") != string::npos && linecount2 > 1) ||
			line.find("select ") != string::npos ||
			line.find("relationship ") != string::npos ||
			line.find("connectAttr ") != string::npos)
		{
			MA.ShadingEngine.push_back(tempnode);
			MayaASCII.seekg(prevline);
			(*linecount)--;
			return;
		}

		prevline = MayaASCII.tellg();
	}
	return;
}