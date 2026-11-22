#include "stdafx.h"
#include "Classes.h"
#include "Misc_Functions.h"


bool TRAODLI_IO_Init (char **argv)
{
	if (argv[1] == NULL)							// Se manca l'input utente il programma mostra un avviso e termina
	{
		msg(msg::TGT::CONS, msg::TYP::FATAL) << "ARGV[1] missing: specify an MA file and retry.";
		return false;
	}

	/////////////////////// PREPARAZIONE STRINGHE CARTELLE EXE/CLZ/GMX
	string input(argv[1]);
	if (TRAODLI_IO_InitLevel(input))				// Cartella di un livello estratto da TRAODLE o file GMX
	{
		GetModuleFileName(NULL, TRAODLI_IO.folder_exe_lpwstr, MAX);
		TRAODLI_IO_InitConsole();
		return true;
	}
	if (input.find("\\") == string::npos)			// Se non trova "\" nella stringa in ingresso significa che l'EXE e il MA sono nella stessa cartella
	{
		GetCurrentDirectory(MAX, TRAODLI_IO.folder_exe_lpwstr);											/*		C:\Cartella_EXE_MA				*/
		TRAODLI_IO.folder_ma_lpwstr = TRAODLI_IO.folder_exe_lpwstr;										/*		C:\Cartella_EXE_MA				*/
		TRAODLI_IO.folder_ma = CW2A(TRAODLI_IO.folder_exe_lpwstr);										/*      C:\Cartella_EXE_MA				*/
		if (TRAODLI_IO.folder_ma.back() != '\\')	// Aggiunge "\" se assente alla fine del percorso (i files nel root dell'unità ce l'hanno già)
			TRAODLI_IO.folder_ma.append("\\");															/*		C:\Cartella_EXE_MA\				*/
		TRAODLI_IO.file_ma = input;																		/*		Nome_file_MA(.MA)				*/
	}
	else											// Se trova "\" allora salva il percorso attuale dell'EXE e ricava da "input" il percorso del MA
	{
		GetModuleFileName(NULL, TRAODLI_IO.folder_exe_lpwstr, MAX);										/*		C:\Cartella_EXE\TRAODLI.EXE		*/
		string temp = string(CW2A(TRAODLI_IO.folder_exe_lpwstr));
		temp = temp.substr(0, temp.find_last_of("\\"));													/*      C:\Cartella_EXE	(o C:)			*/
		if (temp.find("\\") == string::npos)					// Aggiunge "\" se non ne trova nemmeno uno (per il root dell'unità)
			temp.append("\\");
		std::mbstowcs(TRAODLI_IO.folder_exe_lpwstr, temp.c_str(), MAX);									/*		C:\Cartella_EXE	(o C:\)			*/
		temp = input.substr(0, input.find_last_of("\\"));												/*      C:\Cartella_MA (o C:)			*/
		if (temp.find("\\") == string::npos)					// Aggiunge "\" se non ne trova nemmeno uno (per il root dell'unità)
			temp.append("\\");
		std::mbstowcs(TRAODLI_IO.folder_ma_lpwstr, temp.c_str(), MAX);									/*		C:\Cartella_MA (o C:\)			*/
		TRAODLI_IO.folder_ma = input.substr(0, input.find_last_of("\\") + 1);							/*		C:\Cartella_MA\					*/
		TRAODLI_IO.file_ma = input.substr(input.find_last_of("\\") + 1);								/*		Nome_file_MA(.MA)				*/
	}

	/////////////////////// PREPARAZIONE NOME FILE DI INPUT (MA)
	transform(TRAODLI_IO.file_ma.begin(), TRAODLI_IO.file_ma.end(), TRAODLI_IO.file_ma.begin(), ::toupper);		// Converte in maiuscolo il nome del file in ingresso
	unsigned int sz = TRAODLI_IO.file_ma.size();
	if (TRAODLI_IO.file_ma[sz - 3] == '.' && TRAODLI_IO.file_ma[sz - 2] == 'M' && TRAODLI_IO.file_ma[sz - 1] == 'A')		// File in ingresso: MA
		TRAODLI_IO.ma_name = TRAODLI_IO.file_ma.substr(0, sz - 3);			// Vengono saltati gli ultimi 3 caratteri dell'estensione .MA
	else					// Se il file in ingresso non ha estensione si aggiunge .MA e si vede se esiste
	{
		SetCurrentDirectory(TRAODLI_IO.folder_ma_lpwstr);
		TRAODLI_IO.ma_name = TRAODLI_IO.file_ma;
		TRAODLI_IO.file_ma.append(".MA");
		ifstream TestIfExists(TRAODLI_IO.file_ma, std::ios::binary);
		if (!TestIfExists.is_open())	// Se il file MA non viene trovato allora viene mostrato l'errore di file mancante ed il programma termina
		{
			msg(msg::TGT::FILE_CONS, msg::TYP::FATAL) << TRAODLI_IO.ma_name << ".MA not found.";
			return false;
		}
		TestIfExists.close();
	}

	/////////////////////// PREPARAZIONE NOME CARTELLA OUTPUT
	TRAODLI_IO.folder_output = TRAODLI_IO.folder_ma;
	TRAODLI_IO.folder_output.append(TRAODLI_IO.ma_name);
	{
		// Scena in una sottocartella di un livello estratto da TRAODLE (<LEVEL>\Collisions\<LEVEL>_collisions.MA, ...):
		// l'output va in <LEVEL>_TRAODLI accanto alla cartella del livello, come per l'importazione del livello intero
		string folder = TRAODLI_IO.folder_ma.substr(0, TRAODLI_IO.folder_ma.size() - 1);			// ...\<LEVEL>\Sottocartella
		size_t s1 = folder.find_last_of("\\");
		size_t s2 = s1 == string::npos || s1 == 0 ? string::npos : folder.find_last_of("\\", s1 - 1);
		if (s2 != string::npos)
		{
			string level = toUpper(folder.substr(s2 + 1, s1 - s2 - 1));
			string level_folder = folder.substr(0, s1 + 1);
			if (TRAODLI_IO.ma_name.compare(0, level.size(), level) == 0 &&
				(GetFileAttributesA((level_folder + level + ".RMX").c_str()) != INVALID_FILE_ATTRIBUTES ||
				 GetFileAttributesA((level_folder + level + ".CLN").c_str()) != INVALID_FILE_ATTRIBUTES))
				TRAODLI_IO.folder_output = folder.substr(0, s2 + 1) + level + "_TRAODLI";
		}
	}
	std::mbstowcs(TRAODLI_IO.folder_output_lpwstr, TRAODLI_IO.folder_output.c_str(), MAX);
	TRAODLI_IO.folder_output.append("\\");

	TRAODLI_IO_InitConsole();
	return true;
}


void TRAODLI_IO_InitConsole ()
{
	/////////////////////// AVVIO INTERFACCIA GRAFICA UTENTE
	GetConsoleTitle(TRAODLI_IO.Console_OldTitle, MAX_PATH);		// Legge il nome iniziale dalla barra della console. Serve per ripristinarlo quando il programma termina
	SetConsoleTitle(TRAODLI_IO.Console_NewTitle);				// Imposta il nome del programma nella barra della console di Windows
	CONSOLE_FONT_INFOEX cfi;									// Struttura per la gestione della console di Windows
	cfi.cbSize = sizeof cfi;
	cfi.nFont = 0;
	cfi.dwFontSize.X = 8;										// Dimensione caratteri
	cfi.dwFontSize.Y = 14;										// Dimensione caratteri
	cfi.FontFamily = FF_DONTCARE;
	cfi.FontWeight = FW_NORMAL;
	std::wcscpy(cfi.FaceName, L"Lucida Console");				// Seleziona il carattere Lucida Console (in questo momento non è ancora impostato!!!)
	SetCurrentConsoleFontEx(GetStdHandle(STD_OUTPUT_HANDLE), FALSE, &cfi);		// Imposta dimensione caratteri e font
	std::system("chcp 437 >nul");												// Imposta il codepage americano
}
