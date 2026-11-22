#include "stdafx.h"
#include "Classes.h"
#include "hash_Functions.h"
#include "TRAOD/GMX/GMX_Struct.h"
#include "TRAOD/GMX/GMX_Functions.h"


/*------------------------------------------------------------------------------------------------------------------
Scrive un GMX. Ordine dei file: prima i residenti (contigui dall'offset 0, come richiede sysWadLoadResident), poi gli
altri nell'ordine di gmx.files, infine il file nascosto reGMX_filelist con gmx.strings (se non vuoto).
Ogni file e' allineato a 2048 bytes con padding a zero e la sua Size e' arrotondata a 2048 come nei GMX originali
(i file estratti da TRAODLE includono gia' il padding); solo il reGMX_filelist ha la Size esatta.
------------------------------------------------------------------------------------------------------------------*/
bool GMX_Write (const string &filename, const GMX_ARCHIVE &gmx)
{
	vector <const GMX_FILE*> order;
	for (const GMX_FILE &f : gmx.files)
		if (f.resident)
			order.push_back(&f);
	unsigned int nResident = order.size();
	for (const GMX_FILE &f : gmx.files)
		if (!f.resident)
			order.push_back(&f);

	string filelist;
	for (const string &s : gmx.strings)
		filelist += s + "\n";
	for (size_t j = 0; j < filelist.size(); j++)
		filelist[j] = (char)(filelist[j] ^ GMX_FILELIST_KEY[j % sizeof(GMX_FILELIST_KEY)]);

	unsigned int nFiles = order.size() + (filelist.empty() ? 0 : 1);
	if (nFiles > GMX_MAX_FILES)
	{
		msg(msg::TGT::FILE_CONS, msg::TYP::ERR) << filename << ": " << nFiles << " files, the GMX directory holds at most " << GMX_MAX_FILES << ".";
		return false;
	}
	if (nFiles == 0)
	{
		msg(msg::TGT::FILE_CONS, msg::TYP::ERR) << filename << ": no files to write.";
		return false;
	}

	vector <GMX_LIST> list;
	uint64_t offset = 0;
	for (const GMX_FILE *f : order)
	{
		GMX_LIST entry;
		entry.Filename = f->hash;
		entry.Offset = (uint32_t)offset;
		entry.Size = (uint32_t)((f->data.size() + 2047) / 2048 * 2048);
		offset += entry.Size;
		list.push_back(entry);
	}
	if (!filelist.empty())
	{
		GMX_LIST entry;
		entry.Filename = (uint32_t)GetHashValue(GMX_FILELIST_NAME);
		entry.Offset = (uint32_t)offset;
		entry.Size = filelist.size();
		offset += (filelist.size() + 2047) / 2048 * 2048;
		list.push_back(entry);
	}
	if (offset > 0xFFFFFFFFull)
	{
		msg(msg::TGT::FILE_CONS, msg::TYP::ERR) << filename << ": the GMX exceeds 4 GB.";
		return false;
	}

	ofstream out(filename, ios::binary);
	if (!out.is_open())
	{
		msg(msg::TGT::FILE_CONS, msg::TYP::ERR) << "Unable to create " << filename;
		return false;
	}
	GMX_HEADER header;
	header.GMX_Version = gmx.version;
	header.nFiles = (uint16_t)nFiles;
	header.Unknown = (uint16_t)nResident;
	vector <char> directory(2048, 0);
	memcpy(directory.data(), &header, sizeof(header));
	memcpy(directory.data() + sizeof(header), list.data(), list.size() * sizeof(GMX_LIST));
	out.write(directory.data(), directory.size());

	const vector <char> zeros(2048, 0);
	for (const GMX_FILE *f : order)
	{
		if (!f->data.empty())
			out.write(f->data.data(), f->data.size());
		out.write(zeros.data(), (2048 - f->data.size() % 2048) % 2048);
	}
	if (!filelist.empty())
	{
		out.write(filelist.data(), filelist.size());
		out.write(zeros.data(), (2048 - filelist.size() % 2048) % 2048);
	}
	if (!out)
	{
		msg(msg::TGT::FILE_CONS, msg::TYP::ERR) << "Error writing " << filename;
		return false;
	}
	msg(msg::TGT::FILE_CONS, msg::TYP::LOG) << filename << " written: " << order.size() << " files (" << nResident << " resident)"
											<< (filelist.empty() ? "" : " + reGMX_filelist (") << (filelist.empty() ? "" : to_string(gmx.strings.size()) + " strings)");
	return true;
}
