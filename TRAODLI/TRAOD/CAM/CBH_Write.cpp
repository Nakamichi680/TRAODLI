#include "stdafx.h"
#include "Classes.h"
#include "AOD_HashNames.h"
#include "MA/MA_Scene.h"
#include "TRAOD/CAM/CBH_Struct.h"
#include "TRAOD/CAM/CAM_Functions.h"


/*------------------------------------------------------------------------------------------------------------------
Telecamere di gioco del livello (<LIVELLO>.CBH, formato in CBH_Struct.h) dalla scena Cameras\<LIVELLO>_GAME_CAMERAS.MA
di TRAODLE (Export_CBH):
- gruppo <LIVELLO>_GAME_CAMERAS: numCameras (NumCameras, comprese le voci vuote finali);
- gruppi delle telecamere (attributo cameraIndex): posizione = traslazione del gruppo, punto inquadrato = traslazione
  del locator <gruppo>_Target (attributi targetX/Y/Z se il locator manca), FOV = attributo fov, oppure ricavato dalla
  lunghezza focale di <gruppo>_CameraShape se e' stata cambiata in Maya; trackingMode, trigger, roll e, per le
  telecamere delle rotaie, railTargetX/Y/Z e nextCamera dagli attributi. La rotazione del gruppo e' solo derivata
  (vista del gioco) e viene ignorata: per spostare una telecamera si muovono il gruppo e il suo locator _Target;
- gruppi delle rotaie (attributo railIndex): railType, trigger, cameras (prima telecamera e successive).
I campi [GARBAGE] (componenti W, pad, puntatori del runtime) e le voci vuote vengono scritti a zero.
------------------------------------------------------------------------------------------------------------------*/
bool CBH_Write (const string &filename, vector <char> &data)
{
	string level = filename.substr(0, filename.find('.'));
	string path = TRAODLI_IO.folder_level + "Cameras\\" + level + "_GAME_CAMERAS.MA";
	MA_SCENE scene;
	if (!scene.Load(path))
	{
		msg(msg::TGT::FILE_CONS, msg::TYP::WARN) << filename << ": " << path << " not found.";
		return false;
	}

	CBH_HEADER header = {};
	header.Version = 2;
	vector <CBH_RAIL> rails;
	vector <CBH_CAMERA> cameras;
	const MA_NODE *root = scene.Find(level + "_GAME_CAMERAS");
	if (root && root->Has("numCameras"))
		header.NumCameras = root->Int("numCameras");
	else
		msg(msg::TGT::FILE_CONS, msg::TYP::WARN) << filename << ": numCameras missing in " << path << " (old TRAODLE export), trailing empty cameras are lost.";

	for (const MA_NODE &n : scene.nodes)
	{
		if (n.type != "transform")
			continue;
		if (n.Has("cameraIndex"))
		{
			int index = n.Int("cameraIndex");
			if (index < 0 || index >= CBH_MAX_CAMERAS)
			{
				msg(msg::TGT::FILE_CONS, msg::TYP::ERR) << filename << ": " << n.name << " has an invalid cameraIndex " << index << ".";
				return false;
			}
			if ((int)cameras.size() <= index)
				cameras.resize(index + 1, CBH_CAMERA());
			CBH_CAMERA &c = cameras[index];
			c = CBH_CAMERA();
			if (!n.Vec3("t", c.EyePos[0], c.EyePos[1], c.EyePos[2]))
				msg(msg::TGT::FILE_CONS, msg::TYP::WARN) << filename << ": " << n.name << " has no position.";
			const MA_NODE *target = scene.Find(n.name + "_Target");		// Locator del punto inquadrato (modificabile in Maya)
			if (!target || !target->Vec3("t", c.Target[0], c.Target[1], c.Target[2]))
			{
				c.Target[0] = n.Float("targetX");
				c.Target[1] = n.Float("targetY");
				c.Target[2] = n.Float("targetZ");
			}
			c.Roll = n.Float("roll");
			c.FOV = n.Float("fov");
			const MA_NODE *shape = scene.Find(n.name + "_CameraShape");	// FOV dalla lunghezza focale se e' stata cambiata in Maya
			if (shape && shape->Has("fl"))
			{
				float fl = shape->Float("fl");
				float exported = 60 / (2 * tan(c.FOV * 3.141593f / 360));	// Conversione di Export_CBH (FOV -> lunghezza focale)
				if (fl > 0 && fabs(fl - exported) > 1e-4f * exported)
					c.FOV = (float)(2 * atan(30.0 / fl) * 360 / 3.141593);
			}
			c.RailTarget[0] = n.Float("railTargetX");
			c.RailTarget[1] = n.Float("railTargetY");
			c.RailTarget[2] = n.Float("railTargetZ");
			c.NextRailIndex = n.Int("nextCamera", 0);
			c.TrackingMode = (uint32_t)n.Int("trackingMode");
			c.TriggerHashID = AOD_NodeHash(n.Str("trigger"));
		}
		else if (n.Has("railIndex"))
		{
			int index = n.Int("railIndex");
			if (index < 0 || index >= CBH_MAX_RAILS)
			{
				msg(msg::TGT::FILE_CONS, msg::TYP::ERR) << filename << ": " << n.name << " has an invalid railIndex " << index << ".";
				return false;
			}
			if ((int)rails.size() <= index)
				rails.resize(index + 1, CBH_RAIL());
			CBH_RAIL &r = rails[index];
			r = CBH_RAIL();
			r.RailType = (uint32_t)n.Int("railType");
			r.TriggerHashID = AOD_NodeHash(n.Str("trigger"));
			stringstream list(n.Str("cameras"));
			vector <int> chain;
			int c;
			while (list >> c)
				chain.push_back(c);
			r.CameraCount = chain.size();
			r.HeadCamera = chain.empty() ? -1 : chain[0];
		}
	}
	for (CBH_RAIL &r : rails)									// Rotaie mancanti nella scena: vuote
		if (r.CameraCount == 0 && r.RailType == 0 && r.TriggerHashID == 0)
			r.HeadCamera = -1;
	header.NumCameras = max(header.NumCameras, (uint32_t)cameras.size());
	header.NumRails = rails.size();
	cameras.resize(header.NumCameras, CBH_CAMERA());

	data.assign(81920, 0);									// Immagine fissa di 81920 bytes (CBH_Struct.h)
	memcpy(data.data(), &header, sizeof(header));
	if (!rails.empty())
		memcpy(data.data() + CBH_RAILS_PTR, rails.data(), rails.size() * sizeof(CBH_RAIL));
	if (!cameras.empty())
		memcpy(data.data() + CBH_CAMERAS_PTR, cameras.data(), cameras.size() * sizeof(CBH_CAMERA));
	return true;
}


/*------------------------------------------------------------------------------------------------------------------
Confronto dei campi usati dal gioco: intestazione, rotaie fino a NumRails, telecamere fino a NumCameras (le voci vuote,
con posizione e target a zero, devono essere vuote in entrambi i file). Ignora i campi [GARBAGE].
------------------------------------------------------------------------------------------------------------------*/
bool CBH_Compare (const string &filename, const vector <char> &original, const vector <char> &rebuilt)
{
	const size_t size = CBH_CAMERAS_PTR + sizeof(CBH_CAMERA) * CBH_MAX_CAMERAS;
	if (original.size() < size || rebuilt.size() < size)
	{
		msg(msg::TGT::FILE_CONS, msg::TYP::WARN) << filename << ": file too short.";
		return false;
	}
	CBH_HEADER a, b;
	memcpy(&a, original.data(), sizeof(a));
	memcpy(&b, rebuilt.data(), sizeof(b));
	unsigned int errors = 0;
	auto Report = [&](const string &what) { if (errors++ < 20) msg(msg::TGT::FILE_CONS, msg::TYP::WARN) << filename << ": " << what; };
	if (a.Version != b.Version || a.NumCameras != b.NumCameras || a.NumRails != b.NumRails)
		Report("header differs (cameras " + to_string(a.NumCameras) + " -> " + to_string(b.NumCameras) + ", rails " + to_string(a.NumRails) + " -> " + to_string(b.NumRails) + ")");
	for (uint32_t k = 0; k < min(a.NumRails, (uint32_t)CBH_MAX_RAILS); k++)
	{
		CBH_RAIL ra, rb;
		memcpy(&ra, &original[CBH_RAILS_PTR + k * sizeof(CBH_RAIL)], sizeof(ra));
		memcpy(&rb, &rebuilt[CBH_RAILS_PTR + k * sizeof(CBH_RAIL)], sizeof(rb));
		if (ra.CameraCount != rb.CameraCount || ra.RailType != rb.RailType || ra.HeadCamera != rb.HeadCamera || ra.TriggerHashID != rb.TriggerHashID)
			Report("rail " + to_string(k) + " differs");
	}
	for (uint32_t i = 0; i < min(a.NumCameras, (uint32_t)CBH_MAX_CAMERAS); i++)
	{
		CBH_CAMERA ca, cb;
		memcpy(&ca, &original[CBH_CAMERAS_PTR + i * sizeof(CBH_CAMERA)], sizeof(ca));
		memcpy(&cb, &rebuilt[CBH_CAMERAS_PTR + i * sizeof(CBH_CAMERA)], sizeof(cb));
		auto Empty = [](const CBH_CAMERA &c) { return c.EyePos[0] == 0 && c.EyePos[1] == 0 && c.EyePos[2] == 0 && c.Target[0] == 0 && c.Target[1] == 0 && c.Target[2] == 0; };
		if (Empty(ca) || Empty(cb))
		{
			if (Empty(ca) != Empty(cb))
				Report("camera " + to_string(i) + ": empty in only one file");
			continue;
		}
		bool same = memcmp(ca.EyePos, cb.EyePos, 12) == 0 && memcmp(ca.Target, cb.Target, 12) == 0 && memcmp(&ca.Roll, &cb.Roll, 4) == 0 &&
					memcmp(&ca.FOV, &cb.FOV, 4) == 0 && memcmp(ca.RailTarget, cb.RailTarget, 12) == 0 && ca.NextRailIndex == cb.NextRailIndex &&
					ca.TrackingMode == cb.TrackingMode && ca.TriggerHashID == cb.TriggerHashID;
		if (!same)
			Report("camera " + to_string(i) + " differs");
	}
	if (errors > 20)
		msg(msg::TGT::FILE_CONS, msg::TYP::WARN) << filename << ": " << errors << " differences in total.";
	return errors == 0;
}
