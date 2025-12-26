#include "stdafx.h"
#include "MA/MA_Classes.h"
#include "MA/MA_Functions.h"


void MA_Parse (string input_filename, MA_IMPORT &MA)
{
	ifstream MayaASCII;
	MayaASCII.open(input_filename, ios::binary);
	unsigned int linecount = 0;
	streamoff prevline = MayaASCII.tellg();

	for (string line; getline(MayaASCII, line);)				// Legge ogni riga del file
	{
		linecount++;

		if (line.size() >= 2 && line[0] == '/' && line[1] == '/')				// SALTA LA LINEA SE E' UN COMMENTO
		{
			prevline = MayaASCII.tellg();
			continue;
		}

		if (line.find("createNode transform ") != string::npos)			// TRANSFORM
		{
			//msg(msg::TGT::FILE, msg::TYP::LOG) << "Transform node at line  " << linecount;
			MayaASCII.seekg(prevline);
			linecount--;
			MA_Parse_Transform(&linecount, MayaASCII, MA);
		}
		if (line.find("createNode groupId ") != string::npos)			// GROUPID
		{
			//msg(msg::TGT::FILE, msg::TYP::LOG) << "GroupId node at line  " << linecount;
			MayaASCII.seekg(prevline);
			linecount--;
			MA_Parse_GroupId(&linecount, MayaASCII, MA);
		}
		if (line.find("createNode groupParts ") != string::npos)		// GROUPPARTS
		{
			//msg(msg::TGT::FILE, msg::TYP::LOG) << "GroupParts node at line  " << linecount;
			MayaASCII.seekg(prevline);
			linecount--;
			MA_Parse_GroupParts(&linecount, MayaASCII, MA);
		}
		if (line.find("createNode shadingEngine ") != string::npos)		// SHADINENGINE
		{
			//msg(msg::TGT::FILE, msg::TYP::LOG) << "ShadingEngine node at line  " << linecount;
			MayaASCII.seekg(prevline);
			linecount--;
			MA_Parse_ShadingEngine(&linecount, MayaASCII, MA);
		}
		if (line.find("createNode mesh ") != string::npos)				// MESH
		{
			//msg(msg::TGT::FILE, msg::TYP::LOG) << "Mesh node at line  " << linecount;
			MayaASCII.seekg(prevline);
			linecount--;
			MA_Parse_Mesh(&linecount, MayaASCII, MA);
		}
		if (line.find("createNode camera ") != string::npos)			// CAMERA
		{
			//msg(msg::TGT::FILE, msg::TYP::LOG) << "Camera node at line  " << linecount;
			MayaASCII.seekg(prevline);
			linecount--;
			MA_Parse_Camera(&linecount, MayaASCII, MA);
		}
		if (line.find("createNode displayLayer ") != string::npos)		// LAYER
		{
			//msg(msg::TGT::FILE, msg::TYP::LOG) << "Layer node at line  " << linecount;
			MayaASCII.seekg(prevline);
			linecount--;
			MA_Parse_Layer(&linecount, MayaASCII, MA);
		}
		if (line.find("connectAttr \"") != string::npos)				// CONNECTATTR
		{
			//msg(msg::TGT::FILE, msg::TYP::LOG) << "ConnectAttr node at line  " << linecount;
			MayaASCII.seekg(prevline);
			linecount--;
			MA_Parse_ConnectAttr(&linecount, MayaASCII, MA);
		}

		prevline = MayaASCII.tellg();
	}
	return;
}