#include "stdafx.h"
#include "Classes.h"
#include "TRAOD/CSS/CSS_Functions.h"


/*------------------------------------------------------------------------------------------------------------------
Switch dei filmati (<FILMATO>.TXT, letto dal gioco con CS_Initialise): righe "#MAP <nome> <stato>" o
"#CHAR <attore> <stato>", il numero di voci e una voce per riga. TRAODLE scrive il testo pulito in
Cameras\<FILMATO>_SWITCHES.txt dopo 2 righe di commento. I file originali sono lunghi 2048 bytes: dopo il testo
contengono righe vuote e residui di memoria dell'editor (non riproducibili), quindi il confronto con l'originale
avviene sul contenuto letto come lo legge il gioco (TXT_Compare).
------------------------------------------------------------------------------------------------------------------*/
bool TXT_Write (const string &filename, vector <char> &data)
{
	string cutscene = filename.substr(0, filename.find('.'));
	string path = TRAODLI_IO.folder_level + "Cameras\\" + cutscene + "_SWITCHES.txt";
	ifstream in(path, ios::binary);
	if (!in.is_open())
	{
		msg(msg::TGT::FILE_CONS, msg::TYP::WARN) << filename << ": " << path << " not found.";
		return false;
	}
	string text, line;
	while (getline(in, line))
	{
		if (!line.empty() && line.back() == '\r')
			line.pop_back();
		if (line.compare(0, 2, "//") == 0)				// Commenti di TRAODLE
			continue;
		text += line + "\r\n";
	}
	data.assign(text.begin(), text.end());
	data.resize((data.size() / 2048 + 1) * 2048, 0);	// Almeno un carattere nullo dopo il testo (il gioco si ferma li')
	return true;
}


class TXT_BLOCK {
public:
	string head, name, state;
	vector <string> items;
	bool operator== (const TXT_BLOCK &o) const { return head == o.head && name == o.name && state == o.state && items == o.items; }
};


// Lettura come CS_Initialise: fino al primo carattere nullo o non testuale, blocchi di intestazione + numero + voci
static vector <TXT_BLOCK> TXT_Parse (const vector <char> &data)
{
	string text;
	for (char c : data)
	{
		if (c == 0 || (unsigned char)c > 126 || ((unsigned char)c < 32 && c != '\r' && c != '\n' && c != '\t'))
			break;
		text.push_back(c);
	}
	vector <vector <string>> lines;
	stringstream ss(text);
	string line;
	while (getline(ss, line))
	{
		stringstream ls(line);
		vector <string> words;
		string w;
		while (ls >> w)
			words.push_back(w);
		if (!words.empty())
			lines.push_back(words);
	}
	vector <TXT_BLOCK> blocks;
	size_t i = 0;
	while (i < lines.size())
	{
		TXT_BLOCK b;
		b.head = lines[i][0];
		for (char &c : b.head)
			c = (char)toupper((unsigned char)c);
		if ((b.head != "#MAP" && b.head != "#CHAR") || lines[i].size() < 2 || i + 1 >= lines.size())
			break;
		b.name = lines[i][1];
		b.state = lines[i].size() > 2 ? lines[i][2] : "";
		int count = atoi(lines[i + 1][0].c_str());
		i += 2;
		for (int k = 0; k < count && i < lines.size(); k++, i++)
			b.items.push_back(lines[i][0]);
		blocks.push_back(b);
	}
	return blocks;
}


bool TXT_Compare (const string &filename, const vector <char> &original, const vector <char> &rebuilt)
{
	vector <TXT_BLOCK> a = TXT_Parse(original), b = TXT_Parse(rebuilt);
	if (a == b)
		return true;
	msg(msg::TGT::FILE_CONS, msg::TYP::WARN) << filename << ": " << a.size() << " switch blocks in the original, " << b.size() << " rebuilt.";
	for (size_t i = 0; i < min(a.size(), b.size()); i++)
		if (!(a[i] == b[i]))
			msg(msg::TGT::FILE_CONS, msg::TYP::WARN) << filename << ": block " << i << " (" << a[i].head << " " << a[i].name << ") differs.";
	return false;
}
