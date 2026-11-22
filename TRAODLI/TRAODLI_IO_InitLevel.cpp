#include "stdafx.h"
#include "Classes.h"
#include "Misc_Functions.h"


/*------------------------------------------------------------------------------------------------------------------
Riconosce gli input diversi dal file MA:
- cartella di un livello estratto da TRAODLE (<LEVEL>\ con i file del gioco e le scene): importazione del livello;
- file <LEVEL>.GMX: test di lettura/riscrittura del GMX.
L'output va nella cartella <LEVEL>_TRAODLI accanto all'input; il GMX originale atteso e' <LEVEL>.GMX accanto alla
cartella del livello (come in TRAODLE\Release).
INPUT: input (argv[1])
OUTPUT: true se l'input e' una cartella di livello o un GMX (TRAODLI_IO impostato)
------------------------------------------------------------------------------------------------------------------*/
bool TRAODLI_IO_InitLevel (const string &input)
{
	char fullpath[MAX_PATH];
	if (!GetFullPathNameA(input.c_str(), MAX_PATH, fullpath, NULL))
		return false;
	string path(fullpath);
	while (path.size() > 3 && path.back() == '\\')
		path.pop_back();
	DWORD attributes = GetFileAttributesA(path.c_str());
	if (attributes == INVALID_FILE_ATTRIBUTES)
		return false;

	size_t slash = path.find_last_of('\\');
	if (slash == string::npos)
		return false;
	string parent = path.substr(0, slash + 1);
	string name = toUpper(path.substr(slash + 1));

	if (attributes & FILE_ATTRIBUTE_DIRECTORY)
	{
		TRAODLI_IO.input = InputType::LEVEL;
		TRAODLI_IO.level = name;
		TRAODLI_IO.folder_level = path + "\\";
	}
	else if (name.size() > 4 && name.substr(name.size() - 4) == ".GMX")
	{
		TRAODLI_IO.input = InputType::GMX;
		TRAODLI_IO.level = name.substr(0, name.size() - 4);
	}
	else
		return false;

	TRAODLI_IO.file_gmx = parent + TRAODLI_IO.level + ".GMX";
	TRAODLI_IO.folder_output = parent + TRAODLI_IO.level + "_TRAODLI";
	mbstowcs(TRAODLI_IO.folder_output_lpwstr, TRAODLI_IO.folder_output.c_str(), MAX);
	TRAODLI_IO.folder_output.append("\\");
	return true;
}
