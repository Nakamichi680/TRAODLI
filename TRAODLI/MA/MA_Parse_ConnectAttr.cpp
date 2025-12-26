#include "stdafx.h"
#include "MA/MA_Classes.h"


void MA_Parse_ConnectAttr (unsigned int *linecount, ifstream &MayaASCII, MA_IMPORT &MA)
{
	unsigned int linecount2 = 0;													// Serve solo a evitare di scambiare il primo createNode con i successivi
	streamoff prevline = MayaASCII.tellg();
	ConnectAttr tempnode;

	for (string line; getline(MayaASCII, line);)									// Legge ogni riga del file
	{
		(*linecount)++;
		linecount2++;

		if (line.size() >= 2 && line[0] == '/' && line[1] == '/')								// SALTA LA LINEA SE E' UN COMMENTO
		{
			prevline = MayaASCII.tellg();
			continue;
		}

		if (line.find("connectAttr \"") != string::npos && linecount2 == 1)
		{
			prevline = MayaASCII.tellg();
			if ((line.find(';')) == string::npos)
			{
				string temp;
				getline(MayaASCII, temp, ';');
				line.append(temp);
			}
			line = line.substr(line.find('\"') + 1);
			tempnode.firstname = line.substr(0, line.find('.'));
			line = line.substr(line.find('.') + 1);
			tempnode.firstattribute = line.substr(0, line.find('\"'));
			line = line.substr(line.find('\"') + 1);
			line = line.substr(line.find('\"') + 1);
			tempnode.secondname = line.substr(0, line.find('.'));
			line = line.substr(line.find('.') + 1);
			tempnode.secondattribute = line.substr(0, line.find('\"'));
			MayaASCII.seekg(prevline);
			continue;
		}

		// Stringhe di uscita
		if (line.find("createNode ") != string::npos ||
			line.find("select ") != string::npos ||
			line.find("relationship ") != string::npos ||
			(line.find("connectAttr ") != string::npos && linecount2 > 1))
		{
			MA.ConnectAttr.push_back(tempnode);
			MayaASCII.seekg(prevline);
			(*linecount)--;
			return;
		}

		prevline = MayaASCII.tellg();
	}
	return;
}