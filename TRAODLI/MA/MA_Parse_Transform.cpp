#include "stdafx.h"
#include "MA/MA_Classes.h"


void MA_Parse_Transform (unsigned int *linecount, ifstream &MayaASCII, MA_IMPORT &MA)
{
	string nodename = "-n \"";
	string nodeparent = "-p \"";
	string nodet = "setAttr \".t\" -type \"double3\" ";
	string noder = "setAttr \".r\" -type \"double3\" ";
	string nodes = "setAttr \".s\" -type \"double3\" ";
	string setcustomattr = "addAttr -ci true ";
 	unsigned int linecount2 = 0;													// Serve solo a evitare di scambiare il primo createNode con i successivi
	streamoff prevline = MayaASCII.tellg();
	Transform tempnode;

	for (string line; getline(MayaASCII, line);)									// Legge ogni riga del file
	{
		(*linecount)++;
		linecount2++;

		if (line.size() >= 2 && line[0] == '/' && line[1] == '/')									// SALTA LA LINEA SE E' UN COMMENTO
		{
			prevline = MayaASCII.tellg();
			continue;
		}

		if (line.find("createNode transform") != string::npos && linecount2 == 1)			// NOME E PARENT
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

		if (line.find(nodet) != string::npos)												// TRASLAZIONE
		{
			prevline = MayaASCII.tellg();
			if ((line.find(';')) == string::npos)
			{
				string temp;
				getline(MayaASCII, temp, ';');
				line.append(temp);
			}
			line.erase(0, (line.find(nodet) + nodet.length()));						// Cancella fino all'inizio del set di coordinate
			istringstream temp1(line);
			string tX, tY, tZ;
			temp1 >> tX >> tY >> tZ;												// Estrae le coordinate X, Y e Z di traslazione
			tempnode.tX = stof(tX);
			tempnode.tY = stof(tY);
			tempnode.tZ = stof(tZ);
			MayaASCII.seekg(prevline);
			continue;
		}

		if (line.find(noder) != string::npos)												// ROTAZIONE
		{
			prevline = MayaASCII.tellg();
			if ((line.find(';')) == string::npos)
			{
				string temp;
				getline(MayaASCII, temp, ';');
				line.append(temp);
			}
			line.erase(0, (line.find(noder) + noder.length()));						// Cancella fino all'inizio del set di coordinate
			istringstream temp1(line);
			string rX, rY, rZ;
			temp1 >> rX >> rY >> rZ;												// Estrae le coordinate X, Y e Z di rotazione
			tempnode.rX = stof(rX);
			tempnode.rY = stof(rY);
			tempnode.rZ = stof(rZ);
			MayaASCII.seekg(prevline);
			continue;
		}

		if (line.find(nodes) != string::npos)												// SCALATURA
		{
			prevline = MayaASCII.tellg();
			if ((line.find(';')) == string::npos)
			{
				string temp;
				getline(MayaASCII, temp, ';');
				line.append(temp);
			}
			line.erase(0, (line.find(nodes) + nodes.length()));						// Cancella fino all'inizio del set di coordinate
			istringstream temp1(line);
			string sX, sY, sZ;
			temp1 >> sX >> sY >> sZ;												// Estrae le coordinate X, Y e Z di scalatura
			tempnode.sX = stof(sX);
			tempnode.sY = stof(sY);
			tempnode.sZ = stof(sZ);
			MayaASCII.seekg(prevline);
			continue;
		}

		if (line.find(setcustomattr) != string::npos)												// ADD CUSTOM ATTRIBUTE
		{
			prevline = MayaASCII.tellg();
			if ((line.find(';')) == string::npos)
			{
				string temp;
				getline(MayaASCII, temp, ';');
				line.append(temp);
			}
			CustomAttribute tempattr;
			if ((line.find("-ln \"")) != string::npos)
			{
				string temp = line.substr(line.find("-ln \"") + 5);

			}
			// Vec3

			// Float

			// Int

			// String

			// Bool

			// Enum




			MayaASCII.seekg(prevline);
			continue;
		}

		// Stringhe di uscita
		if ((line.find("createNode ") != string::npos && linecount2 > 1) ||
			line.find("select ") != string::npos ||
			line.find("relationship ") != string::npos ||
			line.find("connectAttr ") != string::npos)
		{
			MA.Transform.push_back(tempnode);
			MayaASCII.seekg(prevline);
			(*linecount)--;
			return;
		}

		prevline = MayaASCII.tellg();
	}
	return;
}