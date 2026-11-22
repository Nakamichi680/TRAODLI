#include "stdafx.h"
#include "Classes.h"
#include "TRAOD/GMX/GMX_Functions.h"


/*------------------------------------------------------------------------------------------------------------------
Regola dei file residenti ricavata dai GMX originali (stessa scelta per tutti i livelli non modificati):
- residenti: <LEVEL>.RMX/.SCX/.CLN/.EVX/.CBH e i CAL/TMT dei personaggi e degli oggetti animati;
- non residenti: CHR, ZONE, file delle cutscene (CAM, POS, XXX, CSS, TXT, TMS e i CAL/TMT <ACTOR>_<CUTSCENE>),
  dialoghi (<ACTOR>_DLG.CAL, <ACTOR>.<n>), <ACTOR>.3 e ogni altro file.
Una cutscene e' il nome di un file .CAM/.POS/.XXX del livello.
INPUT: filename (maiuscolo), level (maiuscolo), files (nomi in maiuscolo di tutti i file del livello)
------------------------------------------------------------------------------------------------------------------*/
bool GMX_IsResident (const string &filename, const string &level, const vector <string> &files)
{
	size_t dot = filename.find_last_of('.');
	if (dot == string::npos)
		return false;
	string base = filename.substr(0, dot);
	string ext = filename.substr(dot + 1);

	if (base == level)
		return ext == "RMX" || ext == "SCX" || ext == "CLN" || ext == "EVX" || ext == "CBH";

	if (ext != "CAL" && ext != "TMT")
		return false;
	if (base.size() > 4 && base.substr(base.size() - 4) == "_DLG")
		return false;
	for (const string &f : files)
	{
		size_t d = f.find_last_of('.');
		if (d == string::npos)
			continue;
		string fext = f.substr(d + 1);
		if (fext != "CAM" && fext != "POS" && fext != "XXX")
			continue;
		string cutscene = "_" + f.substr(0, d);
		if (base.size() > cutscene.size() && base.substr(base.size() - cutscene.size()) == cutscene)
			return false;
	}
	return true;
}
