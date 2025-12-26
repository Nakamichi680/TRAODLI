/*------------------------------------------------------------------------------------------------------------------
Inizializza l'interfaccia di output su console e su file
INPUT: 
OUTPUT:
------------------------------------------------------------------------------------------------------------------*/

#include "stdafx.h"


void msgInit ()
{
	concolinit();
	time_t rawtime;
	struct tm timeinfo;
	char filename[40];
	time (&rawtime);
	localtime_s(&timeinfo, &rawtime);
	strftime (filename, 40, "TRAODLI %F %H-%M-%S.log", &timeinfo);
	msg_file_stream.open(filename);
}