#pragma once


/*------------------------------------------------------------------------------------------------------------------
Registro delle stringhe convertite in hash durante l'importazione. I file del gioco contengono solo gli hash
(GetHashValue) di nomi di file, stanze, nodi, mesh, gruppi di eventi, template, ...: ogni stringa trasformata in hash
viene registrata qui e salvata nel file nascosto reGMX_filelist del GMX (GMX_Write), cosi' TRAODLE puo' recuperare i
nomi in fase di riesportazione. Viene registrata la stringa esatta di cui si calcola l'hash (gia' in maiuscolo quando
la regola del formato lo richiede): per ritrovarla basta confrontare GetHashValue(stringa) con l'hash del file.
------------------------------------------------------------------------------------------------------------------*/


uint32_t AOD_Hash (const string &name, bool uppercase);		// GetHashValue di name (in maiuscolo se uppercase) e registrazione della stringa
vector <string> AOD_HashedStrings ();						// Stringhe registrate, ordinate e senza duplicati
uint32_t AOD_NodeHash (const string &label);				// Hash di un nodo RMX scritto da TRAODLE come nome o "0x<hash>"
uint32_t AOD_LabelHash (const string &label, bool uppercase);	// Hash di "nome (0x<hash>)", "NOME(0x<hash>)", "0x<hash>" o "nome"
bool AOD_RegisterName (const string &name, uint32_t hash);		// Registra name (o il suo maiuscolo) se il suo hash e' hash
