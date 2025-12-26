#include "stdafx.h"
#include "Classes.h"
#include "Misc_Functions.h"
#include "TRAOD/ZONE/ZONE_Struct.h"


bool ZONE_Write_Rooms (ostringstream &ZONE_ROOMS_DATA, vector <AOD_ZoneMesh> &MeshesList)
{
	ZONE_MESH_HEADER1 zone_mesh_header1;
	ZONE_MESH_ROOM_HEADER zone_mesh_room_header;
	ZONE_MESH_VERTEX zone_mesh_vertex;
	ZONE_MESH_STRIP zone_mesh_strip;
	ZONE_MESH_ELEMENT zone_mesh_element;
	vector <string> room_list;

	// Creazione lista stanze
	for (AOD_ZoneMesh m : MeshesList)
		if (find(room_list.begin(), room_list.end(), m.room) == room_list.end() && !m.room.empty())
			room_list.push_back(m.room);

	unsigned int nRooms = room_list.size();		// Numero di stanze che conterrà il file ZONE

	// Scrittura numero di stanze
	ZONE_ROOMS_DATA.write(reinterpret_cast<char*>(&nRooms), sizeof(zone_mesh_header1.nRooms));

	// Scrittura stanza
	for (unsigned int r = 0; r < nRooms; r++)
	{
		ostringstream VERTICES, INDICES, ELEMENTS;
		unsigned int Room_size(52), nVertices(0), nIndices(0), nElements(0);
		for (unsigned int m = 0; m < MeshesList.size(); m++)
			if (MeshesList[m].room == room_list[r])	// Se c'è corrispondenza fra il nome della mesh ed il nome della stanza la mesh viene inserita
			{
				unsigned int index_count;
				if (primitiveType == D3DPRIMITIVETYPE::D3DPT_TRIANGLESTRIP)
				{
					unsigned int first = MeshesList[m].Triangle_strip.front();
					unsigned int last = MeshesList[m].Triangle_strip.back();
					MeshesList[m].Triangle_strip.insert(MeshesList[m].Triangle_strip.begin(), first);
					if ((MeshesList[m].Triangle_strip.size() % 2) == 0)
					{
						MeshesList[m].Triangle_strip.push_back(last);
						MeshesList[m].Triangle_strip.push_back(last);
					}
					else
						MeshesList[m].Triangle_strip.push_back(last);
					index_count = MeshesList[m].Triangle_strip.size();
				}		
				else
					index_count = MeshesList[m].Faces.size() * 3;
				
				nVertices += MeshesList[m].Vertices.size();
				nIndices += index_count;
				nElements++;
				Room_size += 40 * MeshesList[m].Vertices.size() + 2 * index_count + 64;	// 40 lunghezza vertice, 2 lunghezza indice, 64 lunghezza elemento
				
				// SCRITTURA VERTICI
				for (unsigned int v = 0; v < MeshesList[m].Vertices.size(); v++)
				{
					zone_mesh_vertex.Xn = convertSignedFloatToUnsignedByte(MeshesList[m].Vertices[v].Xn);
					zone_mesh_vertex.Yn = convertSignedFloatToUnsignedByte(MeshesList[m].Vertices[v].Yn);
					zone_mesh_vertex.Zn = convertSignedFloatToUnsignedByte(MeshesList[m].Vertices[v].Zn);
					zone_mesh_vertex.Xtg = convertSignedFloatToUnsignedByte(MeshesList[m].Vertices[v].Xtg);
					zone_mesh_vertex.Ytg = convertSignedFloatToUnsignedByte(MeshesList[m].Vertices[v].Ytg);
					zone_mesh_vertex.Ztg = convertSignedFloatToUnsignedByte(MeshesList[m].Vertices[v].Ztg);
					zone_mesh_vertex.Xbn = convertSignedFloatToUnsignedByte(MeshesList[m].Vertices[v].Xbn);
					zone_mesh_vertex.Ybn = convertSignedFloatToUnsignedByte(MeshesList[m].Vertices[v].Ybn);
					zone_mesh_vertex.Zbn = convertSignedFloatToUnsignedByte(MeshesList[m].Vertices[v].Zbn);
					zone_mesh_vertex.VC_red = convertFloatToUnsignedByte(MeshesList[m].Vertices[v].R);
					zone_mesh_vertex.VC_green = convertFloatToUnsignedByte(MeshesList[m].Vertices[v].G);
					zone_mesh_vertex.VC_blue = convertFloatToUnsignedByte(MeshesList[m].Vertices[v].B);
					VERTICES.write(reinterpret_cast<char*>(&MeshesList[m].Vertices[v].X), sizeof(zone_mesh_vertex.X));
					VERTICES.write(reinterpret_cast<char*>(&MeshesList[m].Vertices[v].Y), sizeof(zone_mesh_vertex.Y));
					VERTICES.write(reinterpret_cast<char*>(&MeshesList[m].Vertices[v].Z), sizeof(zone_mesh_vertex.Z));
					VERTICES.write(reinterpret_cast<char*>(&MeshesList[m].Vertices[v].U1), sizeof(zone_mesh_vertex.U1));
					VERTICES.write(reinterpret_cast<char*>(&MeshesList[m].Vertices[v].V1), sizeof(zone_mesh_vertex.V1));
					VERTICES.write(reinterpret_cast<char*>(&MeshesList[m].Vertices[v].U2), sizeof(zone_mesh_vertex.U2));
					VERTICES.write(reinterpret_cast<char*>(&MeshesList[m].Vertices[v].V2), sizeof(zone_mesh_vertex.V2));
					VERTICES.write(reinterpret_cast<char*>(&zone_mesh_vertex.Xn), sizeof(zone_mesh_vertex.Xn));
					VERTICES.write(reinterpret_cast<char*>(&zone_mesh_vertex.Yn), sizeof(zone_mesh_vertex.Yn));
					VERTICES.write(reinterpret_cast<char*>(&zone_mesh_vertex.Zn), sizeof(zone_mesh_vertex.Zn));
					VERTICES.write(reinterpret_cast<char*>(&zone_mesh_vertex.Xtg), sizeof(zone_mesh_vertex.Xtg));
					VERTICES.write(reinterpret_cast<char*>(&zone_mesh_vertex.Ytg), sizeof(zone_mesh_vertex.Ytg));
					VERTICES.write(reinterpret_cast<char*>(&zone_mesh_vertex.Ztg), sizeof(zone_mesh_vertex.Ztg));
					VERTICES.write(reinterpret_cast<char*>(&zone_mesh_vertex.Xbn), sizeof(zone_mesh_vertex.Xbn));
					VERTICES.write(reinterpret_cast<char*>(&zone_mesh_vertex.Ybn), sizeof(zone_mesh_vertex.Ybn));
					VERTICES.write(reinterpret_cast<char*>(&zone_mesh_vertex.Zbn), sizeof(zone_mesh_vertex.Zbn));
					VERTICES.write(reinterpret_cast<char*>(&zone_mesh_vertex.VC_red), sizeof(zone_mesh_vertex.VC_red));
					VERTICES.write(reinterpret_cast<char*>(&zone_mesh_vertex.VC_green), sizeof(zone_mesh_vertex.VC_green));
					VERTICES.write(reinterpret_cast<char*>(&zone_mesh_vertex.VC_blue), sizeof(zone_mesh_vertex.VC_blue));
				}

				// SCRITTURA INDICI
				if (primitiveType == D3DPRIMITIVETYPE::D3DPT_TRIANGLESTRIP)
				{
					for (unsigned int i = 0; i < MeshesList[m].Triangle_strip.size(); i++)
					{
						unsigned int index_uint32 = MeshesList[m].Triangle_strip[i] + nVertices - MeshesList[m].Vertices.size();
						unsigned short index_uint16 = 0;
						if (index_uint32 <= 65535)
							index_uint16 = static_cast<unsigned short>(index_uint32);
						else
						{
							msg(msg::TGT::FILE_CONS, msg::TYP::ERR) << "Too many vertices!";
							return false;
						}
						INDICES.write(reinterpret_cast<char*>(&index_uint16), sizeof(zone_mesh_strip.Index));
					}
				}
				else
					for (unsigned int f = 0; f < MeshesList[m].Faces.size(); f++)
					{
						unsigned int index1_uint32 = MeshesList[m].Faces[f].v1 + nVertices - MeshesList[m].Vertices.size();
						unsigned int index2_uint32 = MeshesList[m].Faces[f].v2 + nVertices - MeshesList[m].Vertices.size();
						unsigned int index3_uint32 = MeshesList[m].Faces[f].v3 + nVertices - MeshesList[m].Vertices.size();
						unsigned short index1_uint16(0), index2_uint16(0), index3_uint16(0);
						if (index1_uint32 <= 65535 && index2_uint32 <= 65535 && index3_uint32 <= 65535)
						{
							index1_uint16 = static_cast<unsigned short>(index3_uint32);
							index2_uint16 = static_cast<unsigned short>(index2_uint32);
							index3_uint16 = static_cast<unsigned short>(index1_uint32);
						}
						else
						{
							msg(msg::TGT::FILE_CONS, msg::TYP::ERR) << "Too many vertices!";
							return false;
						}
						INDICES.write(reinterpret_cast<char*>(&index1_uint16), sizeof(zone_mesh_strip.Index));
						INDICES.write(reinterpret_cast<char*>(&index2_uint16), sizeof(zone_mesh_strip.Index));
						INDICES.write(reinterpret_cast<char*>(&index3_uint16), sizeof(zone_mesh_strip.Index));
					}

				// SCRITTURA ELEMENTO
				// Calcolo valori min e max del Bounding Box
				zone_mesh_element.BB_Xmin = zone_mesh_element.BB_Xmax = MeshesList[m].Vertices[0].X;
				zone_mesh_element.BB_Ymin = zone_mesh_element.BB_Ymax = MeshesList[m].Vertices[0].Y;
				zone_mesh_element.BB_Zmin = zone_mesh_element.BB_Zmax = MeshesList[m].Vertices[0].Z;
				for (unsigned int v = 0; v < MeshesList[m].Vertices.size(); v++)
				{
					if (MeshesList[m].Vertices[v].X < zone_mesh_element.BB_Xmin)		zone_mesh_element.BB_Xmin = MeshesList[m].Vertices[v].X;
					if (MeshesList[m].Vertices[v].Y < zone_mesh_element.BB_Ymin)		zone_mesh_element.BB_Ymin = MeshesList[m].Vertices[v].Y;
					if (MeshesList[m].Vertices[v].Z < zone_mesh_element.BB_Zmin)		zone_mesh_element.BB_Zmin = MeshesList[m].Vertices[v].Z;
					if (MeshesList[m].Vertices[v].X > zone_mesh_element.BB_Xmax)		zone_mesh_element.BB_Xmax = MeshesList[m].Vertices[v].X;
					if (MeshesList[m].Vertices[v].Y > zone_mesh_element.BB_Ymax)		zone_mesh_element.BB_Ymax = MeshesList[m].Vertices[v].Y;
					if (MeshesList[m].Vertices[v].Z > zone_mesh_element.BB_Zmax)		zone_mesh_element.BB_Zmax = MeshesList[m].Vertices[v].Z;
				}

				// Preparazione valori
				zone_mesh_element.Unknown1 = -1;
				zone_mesh_element.Unknown2 = zone_mesh_element.Unknown3 = 0;
				zone_mesh_element.Vbuffer_min = nVertices - MeshesList[m].Vertices.size();
				zone_mesh_element.Vbuffer_max = nVertices - 1;

				if (primitiveType == D3DPRIMITIVETYPE::D3DPT_TRIANGLESTRIP)
				{
					zone_mesh_element.nElement_Triangles = MeshesList[m].Triangle_strip.size() - 2;
					zone_mesh_element.nElement_Indices = MeshesList[m].Triangle_strip.size();
					zone_mesh_element.Offset = nIndices - MeshesList[m].Triangle_strip.size();
				}
				else
				{
					zone_mesh_element.nElement_Triangles = 1;
					zone_mesh_element.nElement_Indices = MeshesList[m].Faces.size() * 3;
					zone_mesh_element.Offset = nIndices - (MeshesList[m].Faces.size() * 3);
				}

				// Scrittura valori elemento
				ELEMENTS.write(reinterpret_cast<char*>(&zone_mesh_element.nElement_Triangles), sizeof(zone_mesh_element.nElement_Triangles));
				ELEMENTS.write(reinterpret_cast<char*>(&zone_mesh_element.nElement_Indices), sizeof(zone_mesh_element.nElement_Indices));
				ELEMENTS.write(reinterpret_cast<char*>(&zone_mesh_element.Offset), sizeof(zone_mesh_element.Offset));
				ELEMENTS.write(reinterpret_cast<char*>(&MeshesList[m].Material), sizeof(zone_mesh_element.Material_Ref));
				ELEMENTS.write(reinterpret_cast<char*>(&zone_mesh_element.Unknown1), sizeof(zone_mesh_element.Unknown1));
				ELEMENTS.write(reinterpret_cast<char*>(&zone_mesh_element.Vbuffer_min), sizeof(zone_mesh_element.Vbuffer_min));
				ELEMENTS.write(reinterpret_cast<char*>(&zone_mesh_element.Vbuffer_max), sizeof(zone_mesh_element.Vbuffer_max));
				ELEMENTS.write(reinterpret_cast<char*>(&primitiveType), sizeof(zone_mesh_element.Draw_mode));
				ELEMENTS.write(reinterpret_cast<char*>(&zone_mesh_element.BB_Xmin), sizeof(zone_mesh_element.BB_Xmin));
				ELEMENTS.write(reinterpret_cast<char*>(&zone_mesh_element.BB_Ymin), sizeof(zone_mesh_element.BB_Ymin));
				ELEMENTS.write(reinterpret_cast<char*>(&zone_mesh_element.BB_Zmin), sizeof(zone_mesh_element.BB_Zmin));
				ELEMENTS.write(reinterpret_cast<char*>(&zone_mesh_element.Unknown2), sizeof(zone_mesh_element.Unknown2));
				ELEMENTS.write(reinterpret_cast<char*>(&zone_mesh_element.BB_Xmax), sizeof(zone_mesh_element.BB_Xmax));
				ELEMENTS.write(reinterpret_cast<char*>(&zone_mesh_element.BB_Ymax), sizeof(zone_mesh_element.BB_Ymax));
				ELEMENTS.write(reinterpret_cast<char*>(&zone_mesh_element.BB_Zmax), sizeof(zone_mesh_element.BB_Zmax));
				ELEMENTS.write(reinterpret_cast<char*>(&zone_mesh_element.Unknown3), sizeof(zone_mesh_element.Unknown3));
			}
		
		if (nIndices % 2 != 0)
		{
			Room_size += 2;
			nIndices += 1;
			unsigned short index = 0;
			INDICES.write(reinterpret_cast<char*>(&index), sizeof(zone_mesh_strip.Index));
		}
		// Scrittura header stanza
		zone_mesh_room_header.Unknown1 = 4;
		zone_mesh_room_header.Unknown2 = zone_mesh_room_header.Unknown3 = zone_mesh_room_header.Unknown4 = zone_mesh_room_header.Unknown5 = 0;
		zone_mesh_room_header.Unknown6 = zone_mesh_room_header.Unknown7 = zone_mesh_room_header.Unknown8 = zone_mesh_room_header.Unknown9 = 0;
		unsigned int HashedName;
		stringstream ss;
		ss << std::hex << room_list[r];
		ss >> HashedName;
		
		if (nVertices >= 65535)
		{
			msg(msg::TGT::FILE_CONS, msg::TYP::ERR) << "Too many vertices!";
			return false;
		}

		ZONE_ROOMS_DATA.write(reinterpret_cast<char*>(&HashedName), sizeof(zone_mesh_room_header.RoomID));
		ZONE_ROOMS_DATA.write(reinterpret_cast<char*>(&Room_size), sizeof(zone_mesh_room_header.Room_size));
		ZONE_ROOMS_DATA.write(reinterpret_cast<char*>(&zone_mesh_room_header.Unknown1), sizeof(zone_mesh_room_header.Unknown1));
		ZONE_ROOMS_DATA.write(reinterpret_cast<char*>(&zone_mesh_room_header.Unknown2), sizeof(zone_mesh_room_header.Unknown2));
		ZONE_ROOMS_DATA.write(reinterpret_cast<char*>(&nVertices), sizeof(zone_mesh_room_header.nVertices));
		ZONE_ROOMS_DATA.write(reinterpret_cast<char*>(&zone_mesh_room_header.Unknown3), sizeof(zone_mesh_room_header.Unknown3));
		ZONE_ROOMS_DATA.write(reinterpret_cast<char*>(&nIndices), sizeof(zone_mesh_room_header.nIndices));
		ZONE_ROOMS_DATA.write(reinterpret_cast<char*>(&zone_mesh_room_header.Unknown4), sizeof(zone_mesh_room_header.Unknown4));
		ZONE_ROOMS_DATA.write(reinterpret_cast<char*>(&nElements), sizeof(zone_mesh_room_header.nElements));
		ZONE_ROOMS_DATA.write(reinterpret_cast<char*>(&zone_mesh_room_header.Unknown5), sizeof(zone_mesh_room_header.Unknown5));
		ZONE_ROOMS_DATA.write(reinterpret_cast<char*>(&zone_mesh_room_header.Unknown6), sizeof(zone_mesh_room_header.Unknown6));
		ZONE_ROOMS_DATA.write(reinterpret_cast<char*>(&zone_mesh_room_header.Unknown7), sizeof(zone_mesh_room_header.Unknown7));
		ZONE_ROOMS_DATA.write(reinterpret_cast<char*>(&zone_mesh_room_header.Unknown8), sizeof(zone_mesh_room_header.Unknown8));
		ZONE_ROOMS_DATA.write(reinterpret_cast<char*>(&zone_mesh_room_header.Unknown9), sizeof(zone_mesh_room_header.Unknown9));

		// Copia dati vertici, indici ed elementi nello stream stanze
		ZONE_ROOMS_DATA << VERTICES.str() << INDICES.str() << ELEMENTS.str();
	}
	return true;
}