#include "stdafx.h"
#include "MA/MA_Classes.h"


void MA_Parse_GroupParts (unsigned int *linecount, ifstream &MayaASCII, MA_IMPORT &MA)
{
	string nodename = "-n \"";
	string nodeic = "\".ic\"";
	unsigned int linecount2 = 0;													// Serve solo a evitare di scambiare il primo createNode con i successivi
	streamoff prevline = MayaASCII.tellg();
	GroupParts tempnode;

	for (string line; getline(MayaASCII, line);)									// Legge ogni riga del file
	{
		(*linecount)++;
		linecount2++;

		if (line.size() >= 2 && line[0] == '/' && line[1] == '/')									// SALTA LA LINEA SE E' UN COMMENTO
		{
			prevline = MayaASCII.tellg();
			continue;
		}

		if (line.find("createNode groupParts") != string::npos && linecount2 == 1)			// NOME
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

		if (line.find(nodeic) != string::npos)								// Lista facce
		{
			prevline = MayaASCII.tellg();
			if ((line.find(';')) == string::npos)
			{
				string temp;
				getline(MayaASCII, temp, ';');
				line.append(temp);
			}
			line = line.substr(line.find("-type \"componentList\" ") + 22);
			unsigned int counter = stoi(line.substr(0, line.find("\"f[")));
			for (unsigned int j = 0; j < counter; j++)
			{
				line = line.substr(line.find("f[") + 2);
				streamoff pos1, pos2;
				pos1 = line.find(':');
				pos2 = line.find(']');
				unsigned int first, last;
				if (pos1 < pos2)
				{
					first = stoi(line.substr(0, line.find(":")));
					last = stoi(line.substr(line.find(":") + 1, line.find("]\"")));
				}
				else
				{
					first = stoi(line.substr(0, line.find("]\"")));
					last = first;
				}
				line = line.substr(line.find("]\" ") + 3);
				for (first; first < last + 1; first++)
					tempnode.ComponentList.push_back(first);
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
			MA.GroupParts.push_back(tempnode);
			MayaASCII.seekg(prevline);
			(*linecount)--;
			return;
		}

		prevline = MayaASCII.tellg();
	}
	return;
}