#include "stdafx.h"
#include "Classes.h"
#include "TRAOD/GMX/GMX_Functions.h"


static string GMX_FileLabel (const GMX_FILE &f)
{
	stringstream ss;
	if (!f.name.empty())
		ss << f.name;
	else
		ss << "0x" << hex << uppercase << setw(8) << setfill('0') << f.hash;
	return ss.str();
}


/*------------------------------------------------------------------------------------------------------------------
Confronta due GMX file per file tramite l'hash del nome (l'ordine dei file nel GMX non conta): versione, file mancanti
o in piu', contenuto (con il padding a 2048 bytes) e flag residente. Il reGMX_filelist non viene confrontato.
I file in equivalent (hash) hanno byte diversi ma sono gia' stati verificati campo per campo (LEVEL_FORMAT.compare).
OUTPUT: true se i due archivi sono equivalenti
------------------------------------------------------------------------------------------------------------------*/
bool GMX_Compare (const GMX_ARCHIVE &original, const GMX_ARCHIVE &rebuilt, const set <uint32_t> &equivalent)
{
	unsigned int nErrors = 0, nIdentical = 0, nEquivalent = 0;
	if (original.version != rebuilt.version)
	{
		msg(msg::TGT::FILE_CONS, msg::TYP::WARN) << "GMX version: original " << original.version << ", rebuilt " << rebuilt.version;
		nErrors++;
	}

	map <uint32_t, const GMX_FILE*> rebuilt_files;
	for (const GMX_FILE &f : rebuilt.files)
		rebuilt_files[f.hash] = &f;

	for (const GMX_FILE &o : original.files)
	{
		auto it = rebuilt_files.find(o.hash);
		if (it == rebuilt_files.end())
		{
			msg(msg::TGT::FILE_CONS, msg::TYP::WARN) << "Missing in the rebuilt GMX: " << GMX_FileLabel(o);
			nErrors++;
			continue;
		}
		const GMX_FILE &r = *it->second;
		rebuilt_files.erase(it);
		string label = GMX_FileLabel(r.name.empty() ? o : r);

		size_t osize = (o.data.size() + 2047) / 2048 * 2048;
		size_t rsize = (r.data.size() + 2047) / 2048 * 2048;
		size_t first_diff = string::npos, nDiff = 0;
		for (size_t i = 0; i < max(osize, rsize); i++)
		{
			char a = i < o.data.size() ? o.data[i] : 0;
			char b = i < r.data.size() ? r.data[i] : 0;
			if (a != b)
			{
				if (first_diff == string::npos)
					first_diff = i;
				nDiff++;
			}
		}
		bool ok = true;
		bool same_bytes = osize == rsize && first_diff == string::npos;
		if (!same_bytes && equivalent.count(o.hash))
			nEquivalent++;
		else if (!same_bytes)
		{
			msg(msg::TGT::FILE_CONS, msg::TYP::WARN) << label << ": size " << osize << " -> " << rsize << ", " << nDiff
													<< " different bytes, first at offset 0x" << hex << uppercase << first_diff << dec;
			ok = false;
		}
		if (o.resident != r.resident)
		{
			msg(msg::TGT::FILE_CONS, msg::TYP::WARN) << label << ": resident " << o.resident << " -> " << r.resident;
			ok = false;
		}
		if (!ok)
			nErrors++;
		else if (same_bytes)
			nIdentical++;
	}
	for (auto &it : rebuilt_files)
	{
		msg(msg::TGT::FILE_CONS, msg::TYP::WARN) << "Not in the original GMX: " << GMX_FileLabel(*it.second);
		nErrors++;
	}

	msg(msg::TGT::FILE_CONS, msg::TYP::LOG) << "GMX comparison: " << nIdentical << " of " << original.files.size() << " files identical, " << nEquivalent << " equivalent, "
											<< nErrors << " difference(s).";
	return nErrors == 0;
}
