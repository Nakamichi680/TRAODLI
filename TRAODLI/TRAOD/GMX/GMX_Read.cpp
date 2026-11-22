#include "stdafx.h"
#include "Classes.h"
#include "hash_Functions.h"
#include "Misc_Functions.h"
#include "TRAOD/GMX/GMX_Struct.h"
#include "TRAOD/GMX/GMX_Functions.h"


/*------------------------------------------------------------------------------------------------------------------
Legge un GMX: directory, contenuto dei file (Size bytes dall'offset indicato) e stringhe del file reGMX_filelist.
I nomi dei file sono noti solo se compaiono nel reGMX_filelist, altrimenti resta l'hash.
------------------------------------------------------------------------------------------------------------------*/
bool GMX_Read (const string &filename, GMX_ARCHIVE &gmx)
{
	ifstream in(filename, ios::binary);
	if (!in.is_open())
	{
		msg(msg::TGT::FILE_CONS, msg::TYP::ERR) << filename << " not found.";
		return false;
	}
	in.seekg(0, ios::end);
	uint64_t filesize = (uint64_t)in.tellg();
	in.seekg(0);

	GMX_HEADER header;
	in.read(reinterpret_cast<char*>(&header), sizeof(header));
	if (!in || header.nFiles > GMX_MAX_FILES || header.Unknown > header.nFiles)
	{
		msg(msg::TGT::FILE_CONS, msg::TYP::ERR) << filename << ": invalid GMX header.";
		return false;
	}
	vector <GMX_LIST> list(header.nFiles);
	if (header.nFiles)
		in.read(reinterpret_cast<char*>(list.data()), header.nFiles * sizeof(GMX_LIST));

	gmx.version = header.GMX_Version;
	gmx.files.clear();
	gmx.strings.clear();
	const uint32_t filelist_hash = (uint32_t)GetHashValue(GMX_FILELIST_NAME);
	for (unsigned int i = 0; i < header.nFiles; i++)
	{
		if (2048 + (uint64_t)list[i].Offset + list[i].Size > filesize)
		{
			msg(msg::TGT::FILE_CONS, msg::TYP::ERR) << filename << ": file " << i << " exceeds the end of the GMX.";
			return false;
		}
		vector <char> data(list[i].Size);
		in.seekg(2048 + (uint64_t)list[i].Offset);
		if (list[i].Size)
			in.read(data.data(), list[i].Size);

		if (list[i].Filename == filelist_hash)					// Stringhe degli hash (una per riga, XOR con "GMXReGMX")
		{
			string text(data.size(), '\0');
			for (size_t j = 0; j < data.size(); j++)
				text[j] = (char)(data[j] ^ GMX_FILELIST_KEY[j % sizeof(GMX_FILELIST_KEY)]);
			stringstream ss(text);
			string line;
			while (getline(ss, line))
			{
				if (!line.empty() && line.back() == '\r')
					line.pop_back();
				if (!line.empty())
					gmx.strings.push_back(line);
			}
			continue;
		}

		GMX_FILE file;
		file.hash = list[i].Filename;
		file.resident = i < header.Unknown;
		file.data = move(data);
		gmx.files.push_back(move(file));
	}

	for (GMX_FILE &f : gmx.files)								// Nomi dei file dalle stringhe del reGMX_filelist
		for (const string &s : gmx.strings)
			if ((uint32_t)GetHashValue(toUpper(s).c_str()) == f.hash)
			{
				f.name = toUpper(s);
				break;
			}
	return true;
}
