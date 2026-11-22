#include "stdafx.h"
#include "Classes.h"
#include "TRAOD/CSS/CSS_Struct.h"
#include "TRAOD/CSS/CSS_Functions.h"


/*------------------------------------------------------------------------------------------------------------------
Sottotitoli di un filmato (<FILMATO>.CSS, formato in CSS_Struct.h) dal testo Subtitles\<FILMATO>.txt di TRAODLE:
una riga per sottotitolo con N, Start, Length, End, tempi mm:ss.mmm e Text ID (0x...), seguiti eventualmente da
"(no text assigned)" e "flags 0x..."; la riga di commento "// File flags: 0x.. 0x.." contiene i flag del file.
Valgono Start, Length, Text ID e i flag: End e i tempi sono solo informativi (End diverso da Start + Length viene
segnalato). File allineato a 2048 bytes con padding a zero (negli originali il padding contiene residui di memoria).
------------------------------------------------------------------------------------------------------------------*/
bool CSS_Write (const string &filename, vector <char> &data)
{
	string cutscene = filename.substr(0, filename.find('.'));
	string path = TRAODLI_IO.folder_level + "Subtitles\\" + cutscene + ".txt";
	ifstream in(path, ios::binary);
	if (!in.is_open())
	{
		msg(msg::TGT::FILE_CONS, msg::TYP::WARN) << filename << ": " << path << " not found.";
		return false;
	}
	CSS_HEADER header = {};
	header.Magic = CSS_MAGIC;
	vector <CSS_LINE> lines;
	string line;
	unsigned int linenumber = 0;
	while (getline(in, line))
	{
		linenumber++;
		if (!line.empty() && line.back() == '\r')
			line.pop_back();
		if (line.compare(0, 14, "// File flags:") == 0)
		{
			stringstream ss(line.substr(14));
			string f1, f2;
			ss >> f1 >> f2;
			header.Flags1 = strtoul(f1.c_str(), nullptr, 16);
			header.Flags2 = strtoul(f2.c_str(), nullptr, 16);
			continue;
		}
		stringstream ss(line);
		vector <string> w;
		string word;
		while (ss >> word)
			w.push_back(word);
		if (w.empty() || line.compare(0, 2, "//") == 0 || w[0] == "N")		// Riga vuota, commento o intestazione delle colonne
			continue;
		if (w.size() < 7 || !isdigit((unsigned char)w[0][0]))
		{
			msg(msg::TGT::FILE_CONS, msg::TYP::ERR) << path << " line " << linenumber << ": invalid subtitle line.";
			return false;
		}
		CSS_LINE l = {};
		l.StartFrame = strtoul(w[1].c_str(), nullptr, 10);
		l.nFrames = strtoul(w[2].c_str(), nullptr, 10);
		l.TextID = strtoul(w[6].c_str(), nullptr, 16);
		if (strtoul(w[3].c_str(), nullptr, 10) != l.StartFrame + l.nFrames)
			msg(msg::TGT::FILE_CONS, msg::TYP::WARN) << path << " line " << linenumber << ": End is not Start + Length, Start and Length are used.";
		for (size_t k = 7; k + 1 < w.size(); k++)
			if (w[k] == "flags")
				l.Flags = strtoul(w[k + 1].c_str(), nullptr, 16);
		lines.push_back(l);
	}
	header.nLines = lines.size();

	data.assign(sizeof(CSS_HEADER) + lines.size() * sizeof(CSS_LINE), 0);
	memcpy(data.data(), &header, sizeof(header));
	if (!lines.empty())
		memcpy(data.data() + sizeof(header), lines.data(), lines.size() * sizeof(CSS_LINE));
	data.resize((data.size() + 2047) / 2048 * 2048, 0);
	return true;
}


/*------------------------------------------------------------------------------------------------------------------
Confronto di intestazione e righe dei sottotitoli: il padding fino a 2048 bytes degli originali contiene residui di
memoria del tool (Vegas EDL Parser) e viene ignorato.
------------------------------------------------------------------------------------------------------------------*/
bool CSS_Compare (const string &filename, const vector <char> &original, const vector <char> &rebuilt)
{
	if (original.size() < sizeof(CSS_HEADER) || rebuilt.size() < sizeof(CSS_HEADER))
		return false;
	CSS_HEADER a, b;
	memcpy(&a, original.data(), sizeof(a));
	memcpy(&b, rebuilt.data(), sizeof(b));
	size_t used = sizeof(CSS_HEADER) + (size_t)a.nLines * sizeof(CSS_LINE);
	if (a.nLines != b.nLines || used > original.size() || used > rebuilt.size())
	{
		msg(msg::TGT::FILE_CONS, msg::TYP::WARN) << filename << ": " << a.nLines << " subtitles in the original, " << b.nLines << " rebuilt.";
		return false;
	}
	for (size_t i = 0; i < used; i++)
		if (original[i] != rebuilt[i])
		{
			if (i < sizeof(CSS_HEADER))
				msg(msg::TGT::FILE_CONS, msg::TYP::WARN) << filename << ": header differs.";
			else
				msg(msg::TGT::FILE_CONS, msg::TYP::WARN) << filename << ": subtitle " << (i - sizeof(CSS_HEADER)) / sizeof(CSS_LINE) + 1 << " differs.";
			return false;
		}
	return original.size() == rebuilt.size();
}
