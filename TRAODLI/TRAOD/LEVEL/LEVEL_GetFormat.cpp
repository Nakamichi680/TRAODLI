#include "stdafx.h"
#include "Classes.h"
#include "TRAOD/LEVEL/LEVEL_Functions.h"
#include "TRAOD/CSS/CSS_Functions.h"
#include "TRAOD/CAM/CAM_Functions.h"
#include "TRAOD/EVX/EVX_Functions.h"
#include "TRAOD/CLN/CLN_Functions.h"
#include "TRAOD/RMX/RMX_Functions.h"
#include "TRAOD/CHR/CHR_Functions.h"
#include "TRAOD/ZONE/ZONE_Functions.h"
#include "TRAOD/SCX/SMALL_Compiler.h"


/*------------------------------------------------------------------------------------------------------------------
Tabella dei formati per estensione. Ogni formato viene aggiunto qui quando il suo writer e' validato dal round trip
(TRAODLE -> TRAODLI -> confronto con il file originale); i file senza writer vengono copiati dal livello estratto.
------------------------------------------------------------------------------------------------------------------*/
LEVEL_FORMAT LEVEL_GetFormat (const string &filename)
{
	size_t dot = filename.find_last_of('.');
	string ext = dot == string::npos ? "" : filename.substr(dot + 1);
	LEVEL_FORMAT format;
	if (ext == "TXT")							// Switch dei filmati (Cameras\<FILMATO>_SWITCHES.txt)
	{
		format.write = TXT_Write;
		format.compare = TXT_Compare;
	}
	else if (ext == "CSS")						// Sottotitoli dei filmati (Subtitles\<FILMATO>.txt)
	{
		format.write = CSS_Write;
		format.compare = CSS_Compare;
	}
	else if (ext == "CBH")						// Telecamere di gioco (Cameras\<LIVELLO>_GAME_CAMERAS.MA)
	{
		format.write = CBH_Write;
		format.compare = CBH_Compare;
	}
	else if (ext == "EVX")						// Gruppi di eventi e template (Scripts\<LIVELLO>_EVENTS.txt, _TEMPLATES.txt)
	{
		format.write = EVX_Write;
		format.compare = EVX_Compare;
	}
	else if (ext == "CLN")						// Collisioni (Collisions\<LIVELLO>_collisions.MA): octree ricostruito
	{
		format.write = CLN_Write;
		format.compare = CLN_Compare;
	}
	else if (ext == "RMX")						// Stanze e nodi della mappa (Rooms\<LIVELLO>.MA)
	{
		format.write = RMX_Write;
		format.compare = RMX_Compare;
	}
	else if (ext == "CHR")						// Oggetti animati "NODE" e personaggi (Characters\<NOME>.MA)
	{
		format.write = CHR_Write;
		format.compare = CHR_Compare;
	}
	else if (ext.size() == 3 && ext[0] == 'Z' && isdigit((unsigned char)ext[1]) && isdigit((unsigned char)ext[2]))	// Zone (fase 1: senza geometria PS2)
	{
		format.write = ZONE_Write;
		format.compare = ZONE_Compare;
	}
	else if (ext == "SCX")						// Script del livello: ricompila quelli modificati (Scripts\*.p o sezioni script del progetto)
	{
		format.write = SCX_Write;
		format.compare = SCX_Compare;
	}
	else if (ext == "TMT")						// Blend shapes del volto (Characters\<NOME>.MA, Animations\<FILMATO>\*.ma)
	{
		format.write = TMT_Write;
		format.compare = TMT_Compare;
	}

	// Opzioni di debug (variabili d'ambiente, per isolare un problema nel gioco): TRAODLI_ONLY = ricostruisce solo le
	// estensioni elencate, TRAODLI_SKIP = non ricostruisce quelle elencate (separate da virgole, "Z" = tutte le zone)
	auto Listed = [&](const char *variable) -> int					// -1 variabile assente, 1 estensione elencata, 0 no
	{
		const char *value = getenv(variable);
		if (!value || !*value)
			return -1;
		stringstream ss(value);
		string item;
		while (getline(ss, item, ','))
		{
			for (char &c : item)
				c = (char)toupper((unsigned char)c);
			if (item == ext || (item == "Z" && ext.size() == 3 && ext[0] == 'Z' && isdigit((unsigned char)ext[1])))
				return 1;
		}
		return 0;
	};
	if (Listed("TRAODLI_ONLY") == 0 || Listed("TRAODLI_SKIP") == 1)
		format = LEVEL_FORMAT();
	return format;
}
