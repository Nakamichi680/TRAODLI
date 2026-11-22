#include "stdafx.h"
#include "Classes.h"
#include "Misc_Functions.h"
#include "AOD_HashNames.h"
#include "TRAOD/GMX/GMX_Functions.h"
#include "TRAOD/LEVEL/LEVEL_Functions.h"
#include "TRAOD/CLZ/CLZ_Functions.h"
#include "TRAOD/PRJ/PRJ_Project.h"
#include "TRAOD/CHR/CHR_Functions.h"
#include "TRAOD/SCX/SMALL_Compiler.h"


static bool Import_ReadFile (const string &filename, vector <char> &data)
{
	ifstream in(filename, ios::binary);
	if (!in.is_open())
		return false;
	in.seekg(0, ios::end);
	data.resize((size_t)in.tellg());
	in.seekg(0);
	if (!data.empty())
		in.read(data.data(), data.size());
	return (bool)in;
}


/*------------------------------------------------------------------------------------------------------------------
Importa un livello dalla cartella <LEVEL>\ scritta da TRAODLE: ogni file del gioco presente nella cartella viene
ricostruito dal suo writer (LEVEL_GetWriter) oppure, se il writer non esiste ancora, copiato cosi' com'e'. I file
ricostruiti vengono salvati anche in <LEVEL>_TRAODLI\ per il confronto; il GMX contiene tutti i file, con i residenti
scelti da GMX_IsResident e il reGMX_filelist con tutte le stringhe convertite in hash (nomi dei file compresi).
Se esiste il GMX originale (<LEVEL>.GMX accanto alla cartella) i due archivi vengono confrontati.
------------------------------------------------------------------------------------------------------------------*/
bool Import_Level (const string &build_output)
{
	bool build = !build_output.empty();							// Costruzione per l'editor: nessun confronto, nessuna cartella <LIVELLO>_TRAODLI
	msg(msg::TGT::FILE_CONS, msg::TYP::LOG) << "Importing level " << TRAODLI_IO.level << " from " << TRAODLI_IO.folder_level;

	// File del gioco nella cartella del livello (le sottocartelle contengono le scene e i testi di TRAODLE)
	vector <string> files;
	WIN32_FIND_DATAA fd;
	HANDLE h = FindFirstFileA((TRAODLI_IO.folder_level + "*").c_str(), &fd);
	if (h == INVALID_HANDLE_VALUE)
	{
		msg(msg::TGT::FILE_CONS, msg::TYP::ERR) << "Unable to read " << TRAODLI_IO.folder_level;
		return false;
	}
	do
	{
		if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)
			continue;
		string name = toUpper(fd.cFileName);
		if (name.find("_RMXDEBUG.") != string::npos)		// Testo di debug di TRAODLE, non e' un file del gioco
			continue;
		if (name.size() > 3 && name.compare(name.size() - 3, 3, ".MA") == 0)	// Scena master del livello di TRAODLE (vecchi livelli)
			continue;
		if (name.size() > 4 && (name.compare(name.size() - 4, 4, ".BAK") == 0 || name.compare(name.size() - 4, 4, ".TMP") == 0))	// Copie di sicurezza del level editor
			continue;
		if (name.size() > 4 && name.compare(name.size() - 4, 4, ".PRJ") == 0)	// Progetto del level editor (eventi, template, script, scene), non e' un file del gioco
			continue;
		files.push_back(name);
	} while (FindNextFileA(h, &fd));
	FindClose(h);
	if (build)													// Zone e collisioni associate nel progetto si costruiscono dalle scene anche senza un file originale
	{
		const PRJ_PROJECT *project = PRJ_Level(TRAODLI_IO.folder_level, TRAODLI_IO.level);
		auto Add = [&](const string &name)
		{
			if (find(files.begin(), files.end(), name) == files.end())
				files.push_back(name);
		};
		if (project)
		{
			for (const PRJ_LINK &l : project->zones)
				if (l.Assigned() && l.id >= 0 && l.id < 100)
				{
					char ext[16];
					snprintf(ext, sizeof(ext), ".Z%02d", l.id);
					Add(toUpper(TRAODLI_IO.level + ext));
				}
			for (const PRJ_LINK &l : project->col_sets)
				if (l.Assigned())
				{
					Add(toUpper(TRAODLI_IO.level + ".CLN"));
					break;
				}
		}
		if (project && !project->zones.empty())					// Il progetto ha le zone: tutto cio' che viene scritto passa per il PRJ, una zona senza scena associata non entra nel livello
			files.erase(remove_if(files.begin(), files.end(), [&](const string &name)
			{
				if (name.size() < 5 || name[name.size() - 4] != '.' || toupper((unsigned char)name[name.size() - 3]) != 'Z' || !isdigit((unsigned char)name[name.size() - 2]) || !isdigit((unsigned char)name[name.size() - 1]))
					return false;
				const PRJ_LINK *l = project->Zone(atoi(name.c_str() + name.size() - 2));
				return !l || !l->Assigned();
			}), files.end());
		if (SCX_HasSourceScripts(TRAODLI_IO.level))				// Script del progetto (.p in Scripts o nel PRJ): l'SCX si crea anche senza il file originale
			Add(toUpper(TRAODLI_IO.level + ".SCX"));
		WIN32_FIND_DATAA cd;									// Personaggi del progetto (level editor): il CHR si costruisce dalla scena Characters\<NOME>.MA anche senza il file
		HANDLE hc = FindFirstFileA((TRAODLI_IO.folder_level + "Characters\\*.MA").c_str(), &cd);
		if (hc != INVALID_HANDLE_VALUE)
		{
			do
			{
				string scene = toUpper(cd.cFileName);
				if (!(cd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) && scene.size() > 3)
					Add(scene.substr(0, scene.size() - 3) + ".CHR");
			} while (FindNextFileA(hc, &cd));
			FindClose(hc);
		}
	}
	sort(files.begin(), files.end());
	if (files.empty())
	{
		msg(msg::TGT::FILE_CONS, msg::TYP::ERR) << "No game files in " << TRAODLI_IO.folder_level;
		return false;
	}

	if (!build)
		CreateDirectory(TRAODLI_IO.folder_output_lpwstr, NULL);
	GMX_ARCHIVE gmx;
	set <uint32_t> equivalent;									// Ricostruiti diversi nei byte ma equivalenti per il gioco
	unsigned int nRebuilt = 0, nCopied = 0, nIdentical = 0, nEquivalent = 0, nDifferent = 0;
	bool ok = true;
	for (const string &name : files)
	{
		GMX_FILE file;
		file.name = name;
		file.hash = AOD_Hash(name, true);
		file.resident = GMX_IsResident(name, TRAODLI_IO.level, files);

		vector <char> extracted;								// File estratto da TRAODLE (originale del GMX)
		bool has_extracted = Import_ReadFile(TRAODLI_IO.folder_level + name, extracted);
		LEVEL_FORMAT format = LEVEL_GetFormat(name);
		if (format.write && format.write(name, file.data))
		{
			if (!build)
			{
				ofstream out(TRAODLI_IO.folder_output + name, ios::binary);
				out.write(file.data.data(), file.data.size());
			}
			nRebuilt++;
			string result = "no original to compare";
			if (has_extracted && !build)
			{
				if (file.data == extracted)
				{
					result = "identical to the original";
					nIdentical++;
				}
				else if (format.compare && format.compare(name, extracted, file.data))
				{
					result = "equivalent to the original (same game data, field comparison)";
					equivalent.insert(file.hash);
					nEquivalent++;
				}
				else
				{
					result = "DIFFERENT from the original";
					nDifferent++;
				}
			}
			msg(msg::TGT::FILE_CONS, msg::TYP::LOG) << name << " rebuilt (" << file.data.size() << " bytes): " << result;
		}
		else
		{
			if (format.write)
			{
				string ext = name.substr(name.find_last_of('.') + 1);
				if (build && (ext == "RMX" || ext == "EVX"))			// Costruiti dalle scene e dal progetto: senza non c'e' livello
				{
					msg(msg::TGT::FILE_CONS, msg::TYP::ERR) << name << " cannot be built from the project (see the messages above).";
					ok = false;
					continue;
				}
				msg(msg::TGT::FILE_CONS, msg::TYP::WARN) << name << ": rebuild failed, the extracted file is used.";
			}
			if (!has_extracted)
			{
				msg(msg::TGT::FILE_CONS, msg::TYP::ERR) << "Unable to read " << TRAODLI_IO.folder_level + name;
				ok = false;
				continue;
			}
			file.data = move(extracted);
			nCopied++;
			msg(msg::TGT::FILE, msg::TYP::LOG) << name << " copied";
		}
		gmx.files.push_back(move(file));
	}
	msg(msg::TGT::FILE_CONS, msg::TYP::LOG) << files.size() << " files: " << nRebuilt << " rebuilt (" << nIdentical << " identical, " << nEquivalent
											<< " equivalent, " << nDifferent << " different), " << nCopied << " copied from the extracted level.";
	if (nDifferent)
		ok = false;

	gmx.strings = AOD_HashedStrings();
	if (build)
	{
		bool clz = build_output.size() > 4 && _stricmp(build_output.c_str() + build_output.size() - 4, ".CLZ") == 0;
		string path = clz ? build_output + ".tmp" : build_output;
		if (!GMX_Write(path, gmx))
			return false;
		if (clz)												// .GMX.CLZ: il GMX compresso
		{
			vector <char> raw, packed;
			bool good = Import_ReadFile(path, raw) && CLZ_Compress(raw, packed);
			remove(path.c_str());
			ofstream out(build_output, ios::binary);
			if (!good || !out.write(packed.data(), packed.size()))
			{
				msg(msg::TGT::FILE_CONS, msg::TYP::ERR) << "Unable to write " << build_output;
				return false;
			}
			msg(msg::TGT::FILE_CONS, msg::TYP::LOG) << build_output << " written (" << raw.size() << " -> " << packed.size() << " bytes).";
		}
		else
			msg(msg::TGT::FILE_CONS, msg::TYP::LOG) << build_output << " written.";
		return ok;
	}
	string output = TRAODLI_IO.folder_output + TRAODLI_IO.level + ".GMX";
	if (!GMX_Write(output, gmx))
		return false;

	GMX_ARCHIVE original, rebuilt;
	if (GetFileAttributesA(TRAODLI_IO.file_gmx.c_str()) == INVALID_FILE_ATTRIBUTES)
	{
		msg(msg::TGT::FILE_CONS, msg::TYP::LOG) << "Original GMX not found (" << TRAODLI_IO.file_gmx << "): no comparison.";
		return ok;
	}
	msg(msg::TGT::FILE_CONS, msg::TYP::LOG) << "Comparing with " << TRAODLI_IO.file_gmx;
	if (!GMX_Read(TRAODLI_IO.file_gmx, original) || !GMX_Read(output, rebuilt))
		return false;
	return GMX_Compare(original, rebuilt, equivalent) && ok;
}


/*------------------------------------------------------------------------------------------------------------------
Modi non interattivi usati dal level editor (TRAODLI.exe --build / --make):
- Build_Level: costruisce il GMX (o il .GMX.CLZ se output finisce per .CLZ) dalla cartella del livello, senza confronti;
- Make_LevelFiles: scrive nella cartella del livello i file del gioco indicati (es. "RMX" "EVX" = <LIVELLO>.RMX, .EVX)
  con i writer, dalle scene e dal progetto.
------------------------------------------------------------------------------------------------------------------*/
bool TRAODLI_IO_InitLevel (const string &input);

bool Build_Level (const string &folder, const string &output)
{
	if (!TRAODLI_IO_InitLevel(folder) || TRAODLI_IO.input != InputType::LEVEL)
	{
		msg(msg::TGT::FILE_CONS, msg::TYP::ERR) << folder << " is not a level folder.";
		return false;
	}
	return Import_Level(output);
}


bool Make_LevelFiles (const string &folder, const vector <string> &extensions)
{
	if (!TRAODLI_IO_InitLevel(folder) || TRAODLI_IO.input != InputType::LEVEL)
	{
		msg(msg::TGT::FILE_CONS, msg::TYP::ERR) << folder << " is not a level folder.";
		return false;
	}
	bool ok = true;
	for (const string &e : extensions)
	{
		string name = TRAODLI_IO.level + "." + toUpper(e);
		LEVEL_FORMAT format = LEVEL_GetFormat(name);
		vector <char> data;
		if (!format.write || !format.write(name, data))
		{
			msg(msg::TGT::FILE_CONS, msg::TYP::ERR) << name << " cannot be written.";
			ok = false;
			continue;
		}
		ofstream out(TRAODLI_IO.folder_level + name, ios::binary);
		out.write(data.data(), data.size());
		if (!out)
		{
			msg(msg::TGT::FILE_CONS, msg::TYP::ERR) << "Unable to write " << TRAODLI_IO.folder_level + name;
			ok = false;
		}
		else
			msg(msg::TGT::FILE_CONS, msg::TYP::LOG) << name << " written (" << data.size() << " bytes).";
	}
	return ok;
}


/*------------------------------------------------------------------------------------------------------------------
TRAODLI.exe --chr <cartella livello> <NOME> <file CHR>: scrive il CHR di Characters\<NOME>.MA (stesso writer della build) nel file indicato.
Il level editor lo usa per dare a TRAODLE lo scheletro del personaggio quando esporta le animazioni di un CAL.
------------------------------------------------------------------------------------------------------------------*/
bool Write_CharacterFile (const string &folder, const string &name, const string &output)
{
	if (!TRAODLI_IO_InitLevel(folder) || TRAODLI_IO.input != InputType::LEVEL)
	{
		msg(msg::TGT::FILE_CONS, msg::TYP::ERR) << folder << " is not a level folder.";
		return false;
	}
	vector <char> data;
	if (!CHR_Write(toUpper(name) + ".CHR", data))
	{
		msg(msg::TGT::FILE_CONS, msg::TYP::ERR) << name << ".CHR cannot be written from Characters\\" << name << ".MA.";
		return false;
	}
	ofstream out(output, ios::binary);
	out.write(data.data(), data.size());
	if (!out)
	{
		msg(msg::TGT::FILE_CONS, msg::TYP::ERR) << "Unable to write " << output;
		return false;
	}
	return true;
}
