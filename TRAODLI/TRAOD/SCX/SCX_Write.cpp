#include "stdafx.h"
#include "Classes.h"
#include "TRAOD/PRJ/PRJ_Project.h"
#include "TRAOD/SCX/SCX_Functions.h"
#include "TRAOD/SCX/SMALL_Compiler.h"
#include <set>
#include <sstream>
#include "AOD_HashNames.h"


/*------------------------------------------------------------------------------------------------------------------
Archivio degli script di un livello (<LIVELLO>.SCX, formato in SCX_Struct.h). Si parte dal file estratto da TRAODLE
(stesso ordine degli script, stessi hash, stessa tabella dei simboli) e si ricompilano solo gli script il cui sorgente
.p e' stato modificato: il sorgente di lavoro e' la sezione "script <nome>.p" del progetto <LIVELLO>.PRJ (copia del level
editor) oppure il file Scripts\<LIVELLO>_SCRIPT_<NN>_<nome>.p. Uno script e' modificato se il suo testo differisce da
quello esportato (file .p, per le sezioni del progetto) o dalla decompilazione dell'AMX originale (file .p); gli script
non modificati restano identici all'originale (il compilatore Small ricostruisce i dati byte per byte ma il codice solo
in parte, vedi SMALL_Compiler.h). Se nessuno script e' modificato il file e' identico all'originale.
------------------------------------------------------------------------------------------------------------------*/
namespace {

struct SCX_PARSED {
	SCX_HEADER header;
	vector <SCX_ENTRY> entries;
	vector <size_t> offsets;								// Offset del blocco dati di ogni script
	size_t symbols_pos = 0;									// Offset di nSymbols
	uint32_t nSymbols = 0;
};


bool ParseSCX (const vector <char> &data, SCX_PARSED &scx)
{
	if (data.size() < sizeof(SCX_HEADER))
		return false;
	memcpy(&scx.header, data.data(), sizeof(SCX_HEADER));
	size_t p = sizeof(SCX_HEADER);
	for (uint32_t s = 0; s < scx.header.nScriptFiles; s++)
	{
		p = (p + 3) & ~(size_t)3;
		if (p + sizeof(SCX_ENTRY) > data.size())
			return false;
		SCX_ENTRY e;
		memcpy(&e, data.data() + p, sizeof(SCX_ENTRY));
		p = (p + sizeof(SCX_ENTRY) + 15) & ~(size_t)15;
		if (p + e.Size > data.size())
			return false;
		scx.entries.push_back(e);
		scx.offsets.push_back(p);
		p += e.Size;
	}
	p = (p + 3) & ~(size_t)3;
	if (p + 4 > data.size())
		return false;
	scx.symbols_pos = p;
	memcpy(&scx.nSymbols, data.data() + p, 4);
	return p + 4 + (size_t)scx.nSymbols * sizeof(SCX_SYMBOL) <= data.size();
}


bool ReadFileText (const string &path, string &text)
{
	ifstream in(path, ios::binary);
	if (!in.is_open())
		return false;
	text.assign((istreambuf_iterator <char> (in)), istreambuf_iterator <char> ());
	return true;
}


// Testo da confrontare: senza CR, senza la prima riga (nome del file) e senza il blocco dei nomi degli hash
string Normalize (const string &text)
{
	string s;
	for (char c : text)
		if (c != '\r')
			s += c;
	size_t first = s.find('\n');
	s = first == string::npos ? "" : s.substr(first + 1);
	size_t names = s.find("// Hashed names (GetHashValue)");				// Blocco di costanti (nomi degli hash noti) fino alla riga vuota
	if (names != string::npos)
	{
		size_t end = s.find("\n\n", names);
		s.erase(names, end == string::npos ? string::npos : end + 2 - names);
	}
	while (!s.empty() && (s.back() == '\n' || s.back() == ' ' || s.back() == '\t'))
		s.pop_back();
	return s;
}


// Nome base (senza estensione) del file di script estratto da TRAODLE: <LIVELLO>_SCRIPT_<NN>_<nome>
bool FindScriptBase (const string &scripts, const string &level, unsigned int index, string &base)
{
	char number[16];
	sprintf(number, "%02u", index);
	WIN32_FIND_DATAA fd;
	HANDLE h = FindFirstFileA((scripts + level + "_SCRIPT_" + number + "_*.amx").c_str(), &fd);
	if (h == INVALID_HANDLE_VALUE)
		return false;
	base = fd.cFileName;
	base.erase(base.size() - 4);
	FindClose(h);
	return true;
}


// ---- SCX da zero: gli script sono i sorgenti .p ---------------------------------------------------------------------------------------

string Lower (string s)
{
	for (char &c : s)
		c = (char)tolower((unsigned char)c);
	return s;
}


// Nome dello script come lo usa il livello: la parte dopo "_SCRIPT_<NN>_" (es. PARIS1B_SCRIPT_00_CARVIER -> CARVIER), altrimenti tutto il nome
string ScriptName (const string &base)
{
	size_t at = base.find("_SCRIPT_");
	if (at == string::npos)
		return base;
	size_t p = at + 8;
	while (p < base.size() && isdigit((unsigned char)base[p]))
		p++;
	if (p < base.size() && base[p] == '_')
		p++;
	return p < base.size() ? base.substr(p) : base;
}


// Sorgenti degli script del livello: file .p di Scripts e sezioni "script <nome>.p" del progetto (il testo del progetto ha la precedenza)
map <string, string> SourceScripts (const string &scripts, const string &level)
{
	map <string, string> found;
	WIN32_FIND_DATAA fd;
	HANDLE h = FindFirstFileA((scripts + "*.p").c_str(), &fd);
	if (h != INVALID_HANDLE_VALUE)
	{
		do
		{
			string name = fd.cFileName;
			if ((fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) || name.size() < 3 || Lower(name.substr(name.size() - 2)) != ".p")
				continue;
			string text;
			if (ReadFileText(scripts + name, text))
				found[name.substr(0, name.size() - 2)] = text;
		} while (FindNextFileA(h, &fd));
		FindClose(h);
	}
	const PRJ_PROJECT *project = PRJ_Level(TRAODLI_IO.folder_level, level);
	if (project)
		for (const auto &s : project->sections)
			if (s.first.compare(0, 7, "script ") == 0 && s.first.size() > 9 && Lower(s.first.substr(s.first.size() - 2)) == ".p")
				found[s.first.substr(7, s.first.size() - 9)] = s.second;
	return found;
}


// Proprietari degli script dalla sezione script_owners del progetto (.PRJ): righe "script<TAB>oggetti", nomi o 0xHASH separati da virgole
map <string, vector <uint32_t>> ScriptOwners (const string &level)
{
	map <string, vector <uint32_t>> owners;
	string text;
	if (!PRJ_LevelSection(TRAODLI_IO.folder_level, level, "script_owners", text))
		return owners;
	istringstream in(text);
	string line;
	while (getline(in, line))
	{
		while (!line.empty() && (line.back() == '\r' || line.back() == '\n'))
			line.pop_back();
		size_t tab = line.find('\t');
		if (tab == string::npos)
			continue;
		string base = line.substr(0, tab), list = line.substr(tab + 1);
		istringstream ss(list);
		string item;
		while (getline(ss, item, ','))
		{
			while (!item.empty() && isspace((unsigned char)item[0]))
				item.erase(0, 1);
			while (!item.empty() && isspace((unsigned char)item.back()))
				item.pop_back();
			if (item.empty() || item == "-")
				continue;
			uint32_t h = AOD_NodeHash(item);
			if (h)
				owners[base].push_back(h);
		}
	}
	return owners;
}


// SCX nuovo: ogni .p e' compilato (Small), l'hash dello script e' quello del suo nome completo, e ogni script e' legato ai suoi proprietari
// (hash del nome dello script, come "CARVIER" per i nodi con script = CARVIER, e quelli della sezione script_owners del progetto)
bool SCX_WriteScratch (const string &level, const string &scripts, vector <char> &data)
{
	map <string, string> sources = SourceScripts(scripts, level);
	if (sources.empty())
	{
		msg(msg::TGT::FILE_CONS, msg::TYP::WARN) << level << ".SCX: no script (.p) in " << scripts << " or in the project.";
		return false;
	}
	map <string, vector <uint32_t>> owners = ScriptOwners(level);
	vector <SCX_ENTRY> entries;
	vector <vector <char>> blocks;
	vector <SCX_SYMBOL> symbols;
	set <uint32_t> used;
	for (const auto &s : sources)
	{
		SMALL_LoadNames(s.second);
		SM_PROGRAM program;
		string error;
		vector <char> amx;
		if (!SMALL_Parse(s.second, program, error) || !SMALL_Compile(program, amx, error))
		{
			msg(msg::TGT::FILE_CONS, msg::TYP::ERR) << s.first << ".p: " << error;
			return false;
		}
		AMX_HEADER header;
		memcpy(&header, amx.data(), sizeof(AMX_HEADER));
		amx.resize((size_t)header.size + header.stp, 0);						// Dopo l'AMX il builder originale scriveva la memoria della VM
		SCX_ENTRY e;
		e.Hash = AOD_Hash(s.first, false);
		while (!e.Hash || used.count(e.Hash))
			e.Hash++;
		used.insert(e.Hash);
		e.Size = (uint32_t)amx.size();
		entries.push_back(e);
		blocks.push_back(amx);
		vector <uint32_t> list;
		auto o = owners.find(s.first);
		if (o != owners.end())													// Proprietari della sezione script_owners, altrimenti l'hash del nome dello script
			list = o->second;
		else
			list.push_back(AOD_Hash(ScriptName(s.first), false));
		set <uint32_t> seen;
		for (uint32_t h : list)
			if (seen.insert(h).second)
			{
				SCX_SYMBOL sym;
				sym.Hash = h;
				sym.Link = e.Hash;
				symbols.push_back(sym);
			}
		msg(msg::TGT::FILE_CONS, msg::TYP::LOG) << s.first << ".p compiled: " << amx.size() << " bytes, " << seen.size() << " owner(s).";
	}
	data.clear();
	auto Append = [&](const void *p, size_t n) { data.insert(data.end(), (const char*)p, (const char*)p + n); };
	auto Align = [&](size_t a)
	{
		static const unsigned char pad[4] = {0xEF, 0xBE, 0xAD, 0xDE};
		while (data.size() % a)
			data.push_back((char)pad[data.size() % 4]);
	};
	SCX_HEADER header;
	header.MAGIC = 0x102;
	header.nScriptFiles = (uint32_t)entries.size();
	Append(&header, sizeof(header));
	for (size_t s = 0; s < entries.size(); s++)
	{
		Align(4);
		Append(&entries[s], sizeof(SCX_ENTRY));
		Align(16);
		Append(blocks[s].data(), blocks[s].size());
	}
	Align(4);
	uint32_t n = (uint32_t)symbols.size();
	Append(&n, 4);
	Append(symbols.data(), symbols.size() * sizeof(SCX_SYMBOL));
	while (data.size() % 2048)
		data.push_back(0);
	msg(msg::TGT::FILE_CONS, msg::TYP::LOG) << level << ".SCX written from " << entries.size() << " script source(s).";
	return true;
}


}


bool SCX_Write (const string &filename, vector <char> &data)
{
	string level = filename.substr(0, filename.find('.'));
	string scripts = TRAODLI_IO.folder_level + "Scripts\\";
	ifstream in(TRAODLI_IO.folder_level + filename, ios::binary | ios::ate);
	if (!in.is_open())
	{
		if (!SourceScripts(scripts, level).empty())						// Senza l'SCX estratto: si crea dai sorgenti .p
			return SCX_WriteScratch(level, scripts, data);
		msg(msg::TGT::FILE_CONS, msg::TYP::WARN) << filename << " not found in the level folder.";
		return false;
	}
	vector <char> original((size_t)in.tellg());
	in.seekg(0);
	in.read(original.data(), original.size());
	in.close();
	SCX_PARSED scx;
	if (!ParseSCX(original, scx))
	{
		msg(msg::TGT::FILE_CONS, msg::TYP::ERR) << filename << " is not a valid SCX file.";
		return false;
	}

	// Blocchi dati di ogni script: l'originale oppure l'AMX ricompilato dal sorgente modificato
	vector <vector <char>> blocks(scx.entries.size());
	bool modified = false;
	for (size_t s = 0; s < scx.entries.size(); s++)
	{
		const char *block = original.data() + scx.offsets[s];
		blocks[s].assign(block, block + scx.entries[s].Size);
		string base;
		if (!FindScriptBase(scripts, level, (unsigned int)s, base))
		{
			msg(msg::TGT::FILE_CONS, msg::TYP::WARN) << filename << ": script " << s << " has no file in " << scripts << ", kept as it is.";
			continue;
		}
		string text, file;
		bool from_project = PRJ_LevelSection(TRAODLI_IO.folder_level, level, "script " + base + ".p", text);
		bool have_file = ReadFileText(scripts + base + ".p", file);
		if (!from_project)
		{
			if (!have_file)
				continue;
			text = file;
		}
		SMALL_LoadNames(text);										// Nomi degli hash: costanti "const NOME = 0x...;" del sorgente
		string baseline;
		if (from_project && have_file)
			baseline = file;
		else
		{
			AMX_SCRIPT amx;
			if (!AMX_Load(block, scx.entries[s].Size, amx))
				continue;
			string temp = TRAODLI_IO.folder_output + base + ".p";			// Decompilazione dell'AMX originale in un file temporaneo
			if (!AMX_Decompile(amx, temp) || !ReadFileText(temp, baseline))
			{
				msg(msg::TGT::FILE_CONS, msg::TYP::WARN) << base << ".p: the original script cannot be decompiled, it is not rebuilt.";
				DeleteFileA(temp.c_str());
				continue;
			}
			DeleteFileA(temp.c_str());
		}
		if (Normalize(text) == Normalize(baseline))
			continue;
		msg(msg::TGT::FILE_CONS, msg::TYP::LOG) << base << ".p differs from " << (from_project && have_file ? "the exported file" : "the decompiled original") << ".";

		SM_PROGRAM program;
		string error;
		vector <char> amx;
		if (!SMALL_Parse(text, program, error) || !SMALL_Compile(program, amx, error))
		{
			msg(msg::TGT::FILE_CONS, msg::TYP::ERR) << base << ".p: " << error;
			return false;
		}
		AMX_HEADER header;
		memcpy(&header, amx.data(), sizeof(AMX_HEADER));
		blocks[s] = amx;
		blocks[s].resize((size_t)header.size + header.stp, 0);			// Dopo l'AMX il builder originale scriveva la memoria della VM (spazzatura)
		modified = true;
		msg(msg::TGT::FILE_CONS, msg::TYP::LOG) << base << ".p modified: rebuilt " << amx.size() << " bytes (original " << scx.entries[s].Size << ").";
	}
	if (!modified)
	{
		data = original;
		return true;
	}

	// Archivio: entry allineate a 4 bytes, dati a 16, padding 0xDEADBEEF, poi simboli e riempimento a 2048
	data.clear();
	auto Append = [&](const void *p, size_t n) { data.insert(data.end(), (const char*)p, (const char*)p + n); };
	auto Align = [&](size_t a)
	{
		static const unsigned char pad[4] = {0xEF, 0xBE, 0xAD, 0xDE};
		while (data.size() % a)
			data.push_back((char)pad[data.size() % 4]);
	};
	Append(&scx.header, sizeof(SCX_HEADER));
	for (size_t s = 0; s < scx.entries.size(); s++)
	{
		Align(4);
		SCX_ENTRY e = scx.entries[s];
		e.Size = (uint32_t)blocks[s].size();
		Append(&e, sizeof(SCX_ENTRY));
		Align(16);
		Append(blocks[s].data(), blocks[s].size());
	}
	Align(4);
	Append(original.data() + scx.symbols_pos, 4 + (size_t)scx.nSymbols * sizeof(SCX_SYMBOL));
	while (data.size() % 2048)
		data.push_back(0);
	return true;
}


/*------------------------------------------------------------------------------------------------------------------
Confronto con l'originale: stessi script (numero e hash) e stessa tabella dei simboli; gli script ricompilati
possono differire (vengono segnalati).
------------------------------------------------------------------------------------------------------------------*/
bool SCX_Compare (const string &filename, const vector <char> &original, const vector <char> &rebuilt)
{
	SCX_PARSED a, b;
	if (!ParseSCX(original, a) || !ParseSCX(rebuilt, b))
	{
		msg(msg::TGT::FILE_CONS, msg::TYP::ERR) << filename << ": invalid SCX file.";
		return false;
	}
	if (a.entries.size() != b.entries.size() || a.nSymbols != b.nSymbols)
	{
		msg(msg::TGT::FILE_CONS, msg::TYP::ERR) << filename << ": different number of scripts or symbols.";
		return false;
	}
	bool ok = true;
	for (size_t s = 0; s < a.entries.size(); s++)
	{
		if (a.entries[s].Hash != b.entries[s].Hash)
		{
			msg(msg::TGT::FILE_CONS, msg::TYP::ERR) << filename << ": script " << s << " has a different hash.";
			ok = false;
		}
		else if (a.entries[s].Size != b.entries[s].Size || memcmp(original.data() + a.offsets[s], rebuilt.data() + b.offsets[s], a.entries[s].Size))
			msg(msg::TGT::FILE_CONS, msg::TYP::LOG) << filename << ": script " << s << " rebuilt from its source (" << a.entries[s].Size << " -> " << b.entries[s].Size << " bytes).";
	}
	if (memcmp(original.data() + a.symbols_pos, rebuilt.data() + b.symbols_pos, 4 + (size_t)a.nSymbols * sizeof(SCX_SYMBOL)))
	{
		msg(msg::TGT::FILE_CONS, msg::TYP::ERR) << filename << ": different symbol table.";
		ok = false;
	}
	return ok;
}


// True se il livello ha sorgenti .p (file in Scripts o sezioni del progetto): l'SCX si puo' creare anche senza l'originale
bool SCX_HasSourceScripts (const string &level)
{
	return !SourceScripts(TRAODLI_IO.folder_level + "Scripts\\", level).empty();
}
