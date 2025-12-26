#include "stdafx.h"
#include "MA/MA_Classes.h"


void MA_Parse_Mesh (unsigned int *linecount, ifstream &MayaASCII, MA_IMPORT &MA)
{
	string nodename = "-n \"";
	string nodeparent = "-p \"";
	string nodegroup = "setAttr \".iog[0].og[";
	string nodeuv0 = "\".uvst[0].uvsp[";
	string nodeuv1 = "\".uvst[1].uvsp[";
	string nodevc0 = "\".clst[0].clsp[";
	string nodevt = "\".vt[";
	string nodept = "\".pt[";
	string nodeed = "\".ed[";
	string noden = "\".n[";
	string nodefc = "\".fc[";
	unsigned int linecount2 = 0;													// Serve solo a evitare di scambiare il primo createNode con i successivi
	streamoff prevline = MayaASCII.tellg();
	Mesh tempnode;
	
	for (string line; getline(MayaASCII, line);)									// Legge ogni riga del file
	{
		(*linecount)++;
		linecount2++;

		if (line.size() >= 2 && line[0] == '/' && line[1] == '/')									// SALTA LA LINEA SE E' UN COMMENTO
		{
			prevline = MayaASCII.tellg();
			continue;
		}

		if (line.find("createNode mesh") != string::npos && linecount2 == 1)				// NOME E PARENT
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

		if (line.find(nodegroup) != string::npos)											// Group Parts, mesh multimateriali
		{
			prevline = MayaASCII.tellg();
			if ((line.find(';')) == string::npos)
			{
				string temp;
				getline(MayaASCII, temp, ';');
				line.append(temp);
			}
			line.erase(0, (line.find(nodegroup) + nodegroup.length()));
			unsigned int groupID, counter;
			groupID = stoi(line.substr(0, line.find("].gcl")));
			if (tempnode.groupParts.size() < groupID + 1)
				tempnode.groupParts.resize(groupID + 1);
			line = line.substr(line.find("-type \"componentList\" ") + 22);
			counter = stoi(line.substr(0, line.find("\"f[")));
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
					tempnode.groupParts[groupID].push_back(first);
			}
			MayaASCII.seekg(prevline);
			continue;
		}

		if (line.find(nodeuv0) != string::npos)											// UV SET 0
		{
			prevline = MayaASCII.tellg();
			if ((line.find(';')) == string::npos)
			{
				string temp;
				getline(MayaASCII, temp, ';');
				line.append(temp);
			}
			line.erase(0, (line.find(nodeuv0) + nodeuv0.length()));
			unsigned int first, last;
			first = stoi(line.substr(0, line.find(":")));
			last = stoi(line.substr(line.find(":") + 1, line.find("]")));
			if (first == 0)
				line = line.substr(line.find("-type \"float2\" ") + 15);
			else
				line = line.substr(line.find("]\" ") + 3);
			istringstream temp1(line);
			for (first; first < last + 1; first++)
			{
				string U, V;
				temp1 >> U >> V;
				tempnode.U1.push_back(stof(U));
				tempnode.V1.push_back(stof(V));
			}
			MayaASCII.seekg(prevline);
			continue;
		}

		if (line.find(nodeuv1) != string::npos)											// UV SET 1
		{
			prevline = MayaASCII.tellg();
			if ((line.find(';')) == string::npos)
			{
				string temp;
				getline(MayaASCII, temp, ';');
				line.append(temp);
			}
			line.erase(0, (line.find(nodeuv1) + nodeuv1.length()));
			unsigned int first, last;
			first = stoi(line.substr(0, line.find(":")));
			last = stoi(line.substr(line.find(":") + 1, line.find("]")));
			if (first == 0)
				line = line.substr(line.find("-type \"float2\" ") + 15);
			else
				line = line.substr(line.find("]\" ") + 3);
			istringstream temp1(line);
			for (first; first < last + 1; first++)
			{
				string U, V;
				temp1 >> U >> V;
				tempnode.U2.push_back(stof(U));
				tempnode.V2.push_back(stof(V));
			}
			MayaASCII.seekg(prevline);
			continue;
		}
		
		if (line.find(nodevc0) != string::npos)											// VERTEX COLOR SET 0
		{
			prevline = MayaASCII.tellg();
			if ((line.find(';')) == string::npos)
			{
				string temp;
				getline(MayaASCII, temp, ';');
				line.append(temp);
			}
			line.erase(0, (line.find(nodevc0) + nodevc0.length()));
			unsigned int first, last;
			first = stoi(line.substr(0, line.find(":")));
			last = stoi(line.substr(line.find(":") + 1, line.find("]")));
			line = line.substr(line.find("]\" ") + 3);
			istringstream temp1(line);
			for (first; first < last + 1; first++)
			{
				string R, G, B, A;
				temp1 >> R >> G >> B >> A;
				tempnode.R.push_back(stof(R));
				tempnode.G.push_back(stof(G));
				tempnode.B.push_back(stof(B));
				tempnode.A.push_back(stof(A));
			}
			MayaASCII.seekg(prevline);
			continue;
		}

		if (line.find(nodevt) != string::npos)												// VERTEX
		{
			prevline = MayaASCII.tellg();
			if ((line.find(';')) == string::npos)
			{
				string temp;
				getline(MayaASCII, temp, ';');
				line.append(temp);
			}
			line.erase(0, (line.find(nodevt) + nodevt.length()));
			unsigned int first, last;
			first = stoi(line.substr(0, line.find(":")));
			last = stoi(line.substr(line.find(":") + 1, line.find("]")));
			line = line.substr(line.find("]\" ") + 3);
			istringstream temp1(line);
			for (first; first < last + 1; first++)
			{
				string X, Y, Z;
				temp1 >> X >> Y >> Z;
				tempnode.X.push_back(stof(X));
				tempnode.Y.push_back(stof(Y));
				tempnode.Z.push_back(stof(Z));
			}
			MayaASCII.seekg(prevline);
			continue;
		}

		if (line.find(nodept) != string::npos)												// POINT
		{
			prevline = MayaASCII.tellg();
			if ((line.find(';')) == string::npos)
			{
				string temp;
				getline(MayaASCII, temp, ';');
				line.append(temp);
			}
			if (line.find(':') != string::npos)			// Se trova ":" vuol dire che c'è un elenco di punti che segue
			{
				line.erase(0, (line.find(nodept) + nodept.length()));
				unsigned int first, last;
				first = stoi(line.substr(0, line.find(":")));
				last = stoi(line.substr(line.find(":") + 1, line.find("]")));
				if (tempnode.Point.size() < last + 1)
					tempnode.Point.resize(last + 1);
				if (line.find("-type \"float3\" ") != string::npos)
					line = line.substr(line.find("-type \"float3\" ") + 15);
				else
					line = line.substr(line.find("]\" ") + 3);
				istringstream temp1(line);
				for (first; first < last + 1; first++)
				{
					string X, Y, Z;
					temp1 >> X >> Y >> Z;
					tempnode.Point[first].x = stof(X);
					tempnode.Point[first].y = stof(Y);
					tempnode.Point[first].z = stof(Z);
				}
			}
			else														// Altrimenti i punti sono specificati singolarmente
			{
				line.erase(0, (line.find(nodept) + nodept.length()));
				unsigned int index;
				index = stoi(line.substr(0, line.find("]")));
				if (tempnode.Point.size() < index + 1)
					tempnode.Point.resize(index + 1);
				line = line.substr(line.find("-type \"float3\" ") + 15);
				istringstream temp1(line);
				string X, Y, Z;
				temp1 >> X >> Y >> Z;
				tempnode.Point[index].x = stof(X);
				tempnode.Point[index].y = stof(Y);
				tempnode.Point[index].z = stof(Z);
			}
			MayaASCII.seekg(prevline);
			continue;
		}

		if (line.find(nodeed) != string::npos)												// EDGE
		{
			prevline = MayaASCII.tellg();
			if ((line.find(';')) == string::npos)
			{
				string temp;
				getline(MayaASCII, temp, ';');
				line.append(temp);
			}
			line.erase(0, (line.find(nodeed) + nodeed.length()));
			unsigned int first, last;
			first = stoi(line.substr(0, line.find(":")));
			last = stoi(line.substr(line.find(":") + 1, line.find("]")));
			line = line.substr(line.find("]\" ") + 3);
			istringstream temp1(line);
			for (first; first < last + 1; first++)
			{
				string v1, v2, Type;
				temp1 >> v1 >> v2 >> Type;
				MA_Edge tempedge;
				if (Type[0] == '0')
					tempedge.Type = EdgeType::HARD;
				else
					tempedge.Type = EdgeType::SMOOTH;
				tempedge.v1 = stoi(v1);
				tempedge.v2 = stoi(v2);
				tempnode.Edge.push_back(tempedge);
			}
			MayaASCII.seekg(prevline);
			continue;
		}

		if (line.find(noden) != string::npos)												// NORMAL
		{
			prevline = MayaASCII.tellg();
			if ((line.find(';')) == string::npos)
			{
				string temp;
				getline(MayaASCII, temp, ';');
				line.append(temp);
			}
			line.erase(0, (line.find(noden) + noden.length()));
			unsigned int first, last;
			first = stoi(line.substr(0, line.find(":")));
			last = stoi(line.substr(line.find(":") + 1, line.find("]")));
			line = line.substr(line.find("-type \"float3\" ") + 15);
			istringstream temp1(line);
			for (first; first < last + 1; first++)
			{
				string Xn, Yn, Zn;
				temp1 >> Xn >> Yn >> Zn;
				tempnode.Xn.push_back(stof(Xn));
				tempnode.Yn.push_back(stof(Yn));
				tempnode.Zn.push_back(stof(Zn));
			}
			MayaASCII.seekg(prevline);
			continue;
		}

		if (line.find(nodefc) != string::npos)												// FACE
		{
			prevline = MayaASCII.tellg();
			line.erase(0, (line.find(nodefc) + nodefc.length()));
			unsigned int first, last;
			first = stoi(line.substr(0, line.find(":")));
			last = stoi(line.substr(line.find(":") + 1, line.find("]")));
			for (first; first < last + 1;)
			{
				getline(MayaASCII, line);
				if (line.find("f 3 ") != string::npos)
				{
					first++;
					line = line.substr(line.find("f 3 ") + 4);
					istringstream temp1(line);
					string e1, e2, e3;
					temp1 >> e1 >> e2 >> e3;
					MA_Face tempface;
					tempface.Type = PolyType::TRI;
					tempface.e1 = stoi(e1);
					tempface.e2 = stoi(e2);
					tempface.e3 = stoi(e3);
					streamoff prevline2 = MayaASCII.tellg();
					while (1)
					{
						getline(MayaASCII, line);
						if (line.find("mu 0 3 ") != string::npos)
						{
							line = line.substr(line.find("mu 0 3 ") + 7);
							istringstream temp2(line);
							string uv01, uv02, uv03;
							temp2 >> uv01 >> uv02 >> uv03;
							tempface.uv01 = stoi(uv01);
							tempface.uv02 = stoi(uv02);
							tempface.uv03 = stoi(uv03);
							tempface.uv_set0_flag = true;
							continue;
						}

						if (line.find("mu 1 3 ") != string::npos)
						{
							line = line.substr(line.find("mu 1 3 ") + 7);
							istringstream temp2(line);
							string uv11, uv12, uv13;
							temp2 >> uv11 >> uv12 >> uv13;
							tempface.uv11 = stoi(uv11);
							tempface.uv12 = stoi(uv12);
							tempface.uv13 = stoi(uv13);
							tempface.uv_set1_flag = true;
							continue;
						}

						if (line.find("mc 0 3 ") != string::npos)
						{
							line = line.substr(line.find("mc 0 3 ") + 7);
							istringstream temp2(line);
							string vc1, vc2, vc3;
							temp2 >> vc1 >> vc2 >> vc3;
							tempface.vc1 = stoi(vc1);
							tempface.vc2 = stoi(vc2);
							tempface.vc3 = stoi(vc3);
							tempface.vcolors_flag = true;
							continue;
						}
						break;
					}
					MayaASCII.seekg(prevline2);
					tempnode.Face.push_back(tempface);
					continue;
				}

				if (line.find("f 4 ") != string::npos)
				{
					first++;
					line = line.substr(line.find("f 4 ") + 4);
					istringstream temp1(line);
					string e1, e2, e3, e4;
					temp1 >> e1 >> e2 >> e3 >> e4;
					MA_Face tempface;
					tempface.Type = PolyType::QUAD;
					tempface.e1 = stoi(e1);
					tempface.e2 = stoi(e2);
					tempface.e3 = stoi(e3);
					tempface.e4 = stoi(e4);
					streamoff prevline2 = MayaASCII.tellg();
					while (1)
					{
						getline(MayaASCII, line);
						if (line.find("mu 0 4 ") != string::npos)
						{
							line = line.substr(line.find("mu 0 4 ") + 7);
							istringstream temp2(line);
							string uv01, uv02, uv03, uv04;
							temp2 >> uv01 >> uv02 >> uv03 >> uv04;
							tempface.uv01 = stoi(uv01);
							tempface.uv02 = stoi(uv02);
							tempface.uv03 = stoi(uv03);
							tempface.uv04 = stoi(uv04);
							tempface.uv_set0_flag = true;
							continue;
						}

						if (line.find("mu 1 4 ") != string::npos)
						{
							line = line.substr(line.find("mu 1 4 ") + 7);
							istringstream temp2(line);
							string uv11, uv12, uv13, uv14;
							temp2 >> uv11 >> uv12 >> uv13 >> uv14;
							tempface.uv11 = stoi(uv11);
							tempface.uv12 = stoi(uv12);
							tempface.uv13 = stoi(uv13);
							tempface.uv14 = stoi(uv14);
							tempface.uv_set1_flag = true;
							continue;
						}

						if (line.find("mc 0 4 ") != string::npos)
						{
							line = line.substr(line.find("mc 0 4 ") + 7);
							istringstream temp2(line);
							string vc1, vc2, vc3, vc4;
							temp2 >> vc1 >> vc2 >> vc3 >> vc4;
							tempface.vc1 = stoi(vc1);
							tempface.vc2 = stoi(vc2);
							tempface.vc3 = stoi(vc3);
							tempface.vc4 = stoi(vc4);
							tempface.vcolors_flag = true;
							continue;
						}
						break;
					}
					MayaASCII.seekg(prevline2);
					tempnode.Face.push_back(tempface);
				}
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
			MA.Mesh.push_back(tempnode);
			MayaASCII.seekg(prevline);
			(*linecount)--;
			return;
		}

		prevline = MayaASCII.tellg();
	}
	return;
}