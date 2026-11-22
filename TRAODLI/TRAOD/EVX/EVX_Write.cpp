#include "stdafx.h"
#include "Classes.h"
#include "AOD_HashNames.h"
#include "TRAOD/EVX/EVX_Struct.h"
#include "TRAOD/EVX/EVX_Messages.h"
#include "TRAOD/EVX/EVX_Functions.h"
#include "TRAOD/PRJ/PRJ_Project.h"


static string EVX_Trim (string s)
{
	while (!s.empty() && isspace((unsigned char)s.back()))
		s.pop_back();
	size_t start = 0;
	while (start < s.size() && isspace((unsigned char)s[start]))
		start++;
	return s.substr(start);
}


// Valore di un messaggio NM_* dal nome (tabella condivisa EVX_Messages.h) o da "MESSAGE_<n>"; -1 se sconosciuto
static int EVX_MessageID (const string &name)
{
	for (unsigned int i = 0; i < EVX_nMessages; i++)
		if (name == EVX_Messages[i].name)
			return i;
	if (name.compare(0, 8, "MESSAGE_") == 0 && name.size() > 8 && isdigit((unsigned char)name[8]))
		return (int)strtoul(name.c_str() + 8, nullptr, 10);
	return -1;
}


/*------------------------------------------------------------------------------------------------------------------
Gruppi di eventi da Scripts\<LIVELLO>_EVENTS.txt (Export_EVX di TRAODLE), nell'ordine del file (l'indice del gruppo e'
usato dai nodi RMX):
	EVENT GROUP <nome> (0x<hash>) | EVENT GROUP 0x<hash> | EVENT GROUP <NOME>	hash del nome in maiuscolo
	  <= ...																	nodi che avviano il gruppo (informativo, dati del RMX)
	    <NM_MESSAGGIO> -> <self> | <nodo> [<parametro> = 0x<valore>]   // commento
<self> = messaggio al nodo a cui e' legato il gruppo (EVX_MSG_SELF, destinatario 0); il parametro manca se e' 0.
------------------------------------------------------------------------------------------------------------------*/
// Testo di eventi / template: la sezione del progetto <LIVELLO>.PRJ (se c'e': e' la copia di lavoro del level editor), altrimenti il
// file di Scripts\ esportato da TRAODLE
static bool EVX_ReadText (const string &level, const string &section, const string &path, string &text)
{
	if (PRJ_LevelSection(TRAODLI_IO.folder_level, level, section, text))
		return true;
	ifstream in(path, ios::binary);
	if (!in.is_open())
	{
		msg(msg::TGT::FILE_CONS, msg::TYP::WARN) << path << " not found.";
		return false;
	}
	text.assign((istreambuf_iterator <char> (in)), istreambuf_iterator <char> ());
	return true;
}


static bool EVX_ReadEvents (const string &level, vector <EVX_GROUP> &groups, vector <vector <EVX_MESSAGE>> &messages)
{
	string path = TRAODLI_IO.folder_level + "Scripts\\" + level + "_EVENTS.txt", source;
	if (!EVX_ReadText(level, "events", path, source))
		return false;
	istringstream in(source);
	string line;
	unsigned int n = 0;
	while (getline(in, line))
	{
		n++;
		size_t comment = line.find("//");
		if (comment != string::npos)
			line.erase(comment);
		line = EVX_Trim(line);
		if (line.empty() || line.compare(0, 2, "<=") == 0)
			continue;
		if (line.compare(0, 11, "EVENT GROUP") == 0)
		{
			EVX_GROUP g = {};
			g.Hash = AOD_LabelHash(line.substr(11), true);
			groups.push_back(g);
			messages.push_back(vector <EVX_MESSAGE> ());
			continue;
		}
		size_t arrow = line.find("->");
		if (arrow == string::npos || groups.empty())
		{
			msg(msg::TGT::FILE_CONS, msg::TYP::ERR) << path << " line " << n << ": invalid line.";
			return false;
		}
		EVX_MESSAGE m = {};
		int id = EVX_MessageID(EVX_Trim(line.substr(0, arrow)));
		if (id < 0)
		{
			msg(msg::TGT::FILE_CONS, msg::TYP::ERR) << path << " line " << n << ": unknown message " << EVX_Trim(line.substr(0, arrow)) << ".";
			return false;
		}
		m.Message = (uint32_t)id;
		string target = line.substr(arrow + 2);
		size_t bracket = target.find('[');
		if (bracket != string::npos)								// Parametro: [<nome o numero> = 0x<valore>]
		{
			string param = target.substr(bracket + 1, target.find(']', bracket) - bracket - 1);
			size_t eq = param.rfind("= 0x");
			if (eq != string::npos)
			{
				m.Param = (uint32_t)strtoul(param.c_str() + eq + 4, nullptr, 16);
				string name = EVX_Trim(param.substr(0, eq));
				if (!name.empty() && !isdigit((unsigned char)name[0]))
					AOD_RegisterName(name, m.Param);
			}
			else
				m.Param = (uint32_t)strtoul(EVX_Trim(param).c_str(), nullptr, 0);
			target.erase(bracket);
		}
		size_t brace = target.find('{');							// Descrizione del nodo (informativa)
		if (brace != string::npos)
			target.erase(brace);
		target = EVX_Trim(target);
		if (target == "<self>")
			m.Message |= EVX_MSG_SELF;
		else
			m.Target = AOD_NodeHash(target);
		messages.back().push_back(m);
	}
	return true;
}


static vector <char> EVX_HexBytes (const string &hex)
{
	vector <char> bytes;
	for (size_t i = 0; i + 1 < hex.size(); i += 2)
		bytes.push_back((char)strtoul(hex.substr(i, 2).c_str(), nullptr, 16));
	return bytes;
}


// Stringa tra virgolette di un campo di testo ("" se mancano)
static string EVX_Quoted (const string &value)
{
	size_t a = value.find('"'), b = value.rfind('"');
	return a == string::npos || b <= a ? "" : value.substr(a + 1, b - a - 1);
}


/*------------------------------------------------------------------------------------------------------------------
Object Template e template delle porte da Scripts\<LIVELLO>_TEMPLATES.txt (Export_EVX di TRAODLE): "TEMPLATES <n> <d>",
poi blocchi "OBJECT_TEMPLATE <indice> <nome>" e "DOOR_TEMPLATE <indice>" con una riga "<campo> <valore>" per campo.
------------------------------------------------------------------------------------------------------------------*/
static bool EVX_ReadTemplates (const string &level, EVX_TEMPLATES_HEADER &th, vector <EVX_OBJTEMPLATE> &objects, vector <EVX_DOORTEMPLATE> &doors)
{
	string path = TRAODLI_IO.folder_level + "Scripts\\" + level + "_TEMPLATES.txt", source;
	if (!EVX_ReadText(level, "templates", path, source))
		return false;
	istringstream in(source);
	th = EVX_TEMPLATES_HEADER();
	EVX_OBJTEMPLATE *o = nullptr;
	EVX_DOORTEMPLATE *d = nullptr;
	string line;
	unsigned int n = 0;
	while (getline(in, line))
	{
		n++;
		if (!line.empty() && line.back() == '\r')
			line.pop_back();
		if (line.compare(0, 2, "//") == 0 || EVX_Trim(line).empty())
			continue;
		stringstream ss(line);
		string key;
		ss >> key;
		string value;
		getline(ss, value);
		value = EVX_Trim(value);
		stringstream vs(value);
		if (key == "TEMPLATES")
		{
			vs >> th.nTemplates >> th.nDoorTemplates;
			objects.assign(th.nTemplates, EVX_OBJTEMPLATE());
			doors.assign(th.nDoorTemplates, EVX_DOORTEMPLATE());
			continue;
		}
		if (key == "TemplatesPad")
		{
			string a, b;
			vs >> a >> b;
			th.pad[0] = strtoul(a.c_str(), nullptr, 16);
			th.pad[1] = strtoul(b.c_str(), nullptr, 16);
			continue;
		}
		if (key == "OBJECT_TEMPLATE" || key == "DOOR_TEMPLATE")
		{
			unsigned int index = 0;
			vs >> index;
			o = nullptr;
			d = nullptr;
			if (key == "OBJECT_TEMPLATE" && index < objects.size())
				o = &objects[index];
			else if (key == "DOOR_TEMPLATE" && index < doors.size())
				d = &doors[index];
			else
			{
				msg(msg::TGT::FILE_CONS, msg::TYP::ERR) << path << " line " << n << ": " << key << " " << index << " beyond the TEMPLATES counts.";
				return false;
			}
			continue;
		}
		auto U = [&]() { return (uint32_t)strtoul(value.c_str(), nullptr, 0); };
		if (o)
		{
			if (key == "Weight")				o->Weight = U();
			else if (key == "Strength")			o->Strength = U();
			else if (key == "Flags")			o->Flags = U();
			else if (key == "pAO")				o->pAO = U();
			else if (key == "pAL")				o->pAL = U();
			else if (key == "AnimCloned")		o->AnimCloned = U();
			else if (key == "DoorClass")		o->DoorClass = (uint32_t)strtol(value.c_str(), nullptr, 0);
			else if (key == "PuzzleCount")		o->PuzzleCount = U();
			else if (key == "PuzzleItem")		vs >> o->PuzzleItem[0] >> o->PuzzleItem[1] >> o->PuzzleItem[2] >> o->PuzzleItem[3];
			else if (key == "UserValue")		o->UserValue = U();
			else if (key == "SubClass")			o->SubClass = U();
			else if (key == "DisconnectRule")	o->DisconnectRule = U();
			else if (key == "Pad")				o->Pad = U();
			else if (key == "AnimFileName")		strncpy(o->AnimFileName, EVX_Quoted(value).c_str(), sizeof(o->AnimFileName));
			else if (key == "AnimFileNameRaw")
			{
				vector <char> raw = EVX_HexBytes(value);
				memcpy(o->AnimFileName, raw.data(), min(raw.size(), sizeof(o->AnimFileName)));
			}
			else
				msg(msg::TGT::FILE_CONS, msg::TYP::WARN) << path << " line " << n << ": unknown field " << key << ".";
		}
		else if (d)
		{
			int anim = -1;
			for (int a = 0; a < 24; a++)
				if (key == EVX_DoorAnimNames[a])
					anim = a;
			if (anim >= 0)						d->AnimHash[anim] = AOD_LabelHash(value, false);
			else if (key == "NoSequencedAnim")	d->NoSequencedAnim = U();
			else if (key == "Pad")
			{
				string a, b, c;
				vs >> a >> b >> c;
				d->Pad[0] = strtoul(a.c_str(), nullptr, 16);
				d->Pad[1] = strtoul(b.c_str(), nullptr, 16);
				d->Pad[2] = strtoul(c.c_str(), nullptr, 16);
			}
			else if (key == "AnimOffset")
			{
				string f[4];
				vs >> f[0] >> f[1] >> f[2] >> f[3];
				for (int i = 0; i < 4; i++)
					d->AnimOffset[i] = strtof(f[i].c_str(), nullptr);
			}
			else if (key == "DBName")			strncpy(d->DBName, EVX_Quoted(value).c_str(), sizeof(d->DBName));
			else if (key == "DBNameRaw")
			{
				vector <char> raw = EVX_HexBytes(value);
				memcpy(d->DBName, raw.data(), min(raw.size(), sizeof(d->DBName)));
			}
			else
				msg(msg::TGT::FILE_CONS, msg::TYP::WARN) << path << " line " << n << ": unknown field " << key << ".";
		}
		else
			msg(msg::TGT::FILE_CONS, msg::TYP::WARN) << path << " line " << n << ": field outside a template.";
	}
	return true;
}


/*------------------------------------------------------------------------------------------------------------------
Hash dei gruppi di eventi nell'ordine del file (indice = RMX_MSG.Param dei nodi RMX), da Scripts\<LIVELLO>_EVENTS.txt.
------------------------------------------------------------------------------------------------------------------*/
bool EVX_GroupHashes (const string &level, vector <uint32_t> &hashes)
{
	vector <EVX_GROUP> groups;
	vector <vector <EVX_MESSAGE>> messages;
	if (!EVX_ReadEvents(level, groups, messages))
		return false;
	hashes.clear();
	for (const EVX_GROUP &g : groups)
		hashes.push_back(g.Hash);
	return true;
}


/*------------------------------------------------------------------------------------------------------------------
Gruppi di eventi del livello (<LIVELLO>.EVX, formato in EVX_Struct.h) dai testi di TRAODLE: header, tabella dei gruppi,
messaggi di ogni gruppo, zeri fino a multiplo di 16 bytes (Size), Object Template, template delle porte, zeri fino a
multiplo di 2048 bytes (negli originali il padding finale contiene residui di memoria dell'editor).
------------------------------------------------------------------------------------------------------------------*/
bool EVX_Write (const string &filename, vector <char> &data)
{
	string level = filename.substr(0, filename.find('.'));
	vector <EVX_GROUP> groups;
	vector <vector <EVX_MESSAGE>> messages;
	EVX_TEMPLATES_HEADER th;
	vector <EVX_OBJTEMPLATE> objects;
	vector <EVX_DOORTEMPLATE> doors;
	if (!EVX_ReadEvents(level, groups, messages) || !EVX_ReadTemplates(level, th, objects, doors))
		return false;

	EVX_HEADER header;
	header.Version = 8;
	header.nGroups = groups.size();
	size_t offset = sizeof(EVX_HEADER) + groups.size() * sizeof(EVX_GROUP);
	for (size_t g = 0; g < groups.size(); g++)
	{
		groups[g].Offset = (uint32_t)offset;
		offset += 4 + messages[g].size() * sizeof(EVX_MESSAGE);
	}
	header.Size = (uint32_t)((offset + 15) / 16 * 16);

	data.assign(header.Size, 0);
	memcpy(data.data(), &header, sizeof(header));
	if (!groups.empty())
		memcpy(data.data() + sizeof(EVX_HEADER), groups.data(), groups.size() * sizeof(EVX_GROUP));
	for (size_t g = 0; g < groups.size(); g++)
	{
		uint32_t count = messages[g].size();
		memcpy(data.data() + groups[g].Offset, &count, 4);
		if (count)
			memcpy(data.data() + groups[g].Offset + 4, messages[g].data(), count * sizeof(EVX_MESSAGE));
	}
	auto Append = [&](const void *p, size_t size) { const char *c = (const char*)p; data.insert(data.end(), c, c + size); };
	Append(&th, sizeof(th));
	if (!objects.empty())
		Append(objects.data(), objects.size() * sizeof(EVX_OBJTEMPLATE));
	if (!doors.empty())
		Append(doors.data(), doors.size() * sizeof(EVX_DOORTEMPLATE));
	data.resize((data.size() + 2047) / 2048 * 2048, 0);
	return true;
}


/*------------------------------------------------------------------------------------------------------------------
Confronto fino alla fine dei template delle porte (il padding finale degli originali contiene residui di memoria).
------------------------------------------------------------------------------------------------------------------*/
bool EVX_Compare (const string &filename, const vector <char> &original, const vector <char> &rebuilt)
{
	EVX_HEADER header;
	EVX_TEMPLATES_HEADER th;
	if (original.size() < sizeof(header))
		return false;
	memcpy(&header, original.data(), sizeof(header));
	if ((size_t)header.Size + sizeof(th) > original.size())
		return false;
	memcpy(&th, &original[header.Size], sizeof(th));
	size_t used = (size_t)header.Size + sizeof(th) + (size_t)th.nTemplates * sizeof(EVX_OBJTEMPLATE) + (size_t)th.nDoorTemplates * sizeof(EVX_DOORTEMPLATE);
	if (used > original.size() || used > rebuilt.size())
	{
		msg(msg::TGT::FILE_CONS, msg::TYP::WARN) << filename << ": rebuilt file too short (" << rebuilt.size() << " bytes, " << used << " expected).";
		return false;
	}
	for (size_t i = 0; i < used; i++)
		if (original[i] != rebuilt[i])
		{
			string where = i < header.Size ? "event groups" : i < header.Size + sizeof(th) + th.nTemplates * sizeof(EVX_OBJTEMPLATE) ? "object templates" : "door templates";
			msg(msg::TGT::FILE_CONS, msg::TYP::WARN) << filename << ": first difference at offset 0x" << hex << uppercase << i << dec << " (" << where << ").";
			return false;
		}
	return original.size() == rebuilt.size();
}
