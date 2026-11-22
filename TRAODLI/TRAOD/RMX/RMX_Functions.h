#pragma once


// Writer e confronto del file delle stanze e dei nodi della mappa (vedi LEVEL_Functions.h)
bool RMX_Write (const string &filename, vector <char> &data);			// <LIVELLO>.RMX da Rooms\<LIVELLO>.MA (e Scripts\<LIVELLO>_EVENTS.txt)
bool RMX_Compare (const string &filename, const vector <char> &original, const vector <char> &rebuilt);


// Stanze della scena Rooms (usate anche dal writer ZONE)
class MA_SCENE;
class MA_NODE;
struct RMX_PORTAL;
bool RMX_IsRoom (const MA_SCENE &scene, const MA_NODE &n);			// Gruppo stanza: rmxType 12, o (stanza nuova) gruppo con una mesh *_Bounding_Box
string RMX_RoomLabel (const MA_NODE &room);						// roomHash, altrimenti nome del gruppo senza "<LIVELLO>_ROOM_<x>_"
bool RMX_RoomBox (const MA_SCENE &scene, const MA_NODE &room, float bmin[3], float bmax[3], float pos[3]);	// Box e posizione

// RMX_AutoPortal.cpp: portale tra due box a contatto (usato dal Level Editor: Add new node e Auto-generate portals; TRAODLI non lo chiama)
bool RMX_AutoPortal (const float aMin[3], const float aMax[3], const float bMin[3], const float bMax[3], uint32_t dest, RMX_PORTAL &portal);
