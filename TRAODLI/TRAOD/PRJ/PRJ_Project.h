#pragma once


/*------------------------------------------------------------------------------------------------------------------
File di progetto del livello (<LIVELLO>\Project\<LIVELLO>.PRJ), scritto da TRAODLE, aperto e salvato dal level editor, letto da
TRAODLI. E' il file attorno a cui ruota tutto il progetto. Contiene tutto tranne le mesh e le texture, che restano nelle scene
Maya (e nei file DDS/TGA): l'elenco delle scene con lo stato di caricamento, le impostazioni dell'editor e le sezioni di testo
con i dati che non stanno nelle scene (eventi, template, script). Gli attributi dei nodi restano nelle scene Maya.

Formato (testo, righe terminate da CRLF, lette anche con LF):
	TRAODPRJ 1
	level <LIVELLO>
	scene <percorso>|<namespace>|<1 caricata, 0 no>		percorso relativo alla cartella del livello (quella che contiene Project)
	zone <ID zona>|<scena>|<gruppo>|<1 caricata, 0 no>		zona: scena Maya (percorso come "scene") e gruppo che contiene le stanze
	colset <ID set>|<scena>|<gruppo>|<1 caricato, 0 no>	set di collisioni: scena Maya e gruppo con le mesh figlie
	slot <ID slot>|<scena>|<gruppo>			slot di oggetto (indice nelle tabelle PS2_OBJ delle zone, uguale in tutte): scena Maya della zona e gruppo con la
										geometria (gruppo radice dell'oggetto, mesh figlie), da cui il level editor mostra l'oggetto nella libreria
	fake <indice>|<ID zona>|<slot>|<x> <y> <z>|<sx> <sy> <sz>|<1 segue la telecamera, 0 no>|<etichetta>	Fake: sfondo lontano (posizione e scala nel mondo), mesh = slot
	set <chiave> <valore>						impostazioni dell'editor
	@@ <nome sezione>						inizio di una sezione di testo, fino alla riga "@@ end" o alla sezione seguente
	  ...righe di testo (quelle che iniziano con "@@" hanno una "@" in piu')...
Sezioni: "events" (testo di Scripts\<LIVELLO>_EVENTS.txt), "templates" (_TEMPLATES.txt), "script <nome>.p" (sorgente
decompilato di uno script, il nome senza spazi).
------------------------------------------------------------------------------------------------------------------*/
struct PRJ_SCENE {
	string path, ns;									// Percorso relativo al file di progetto (con /), namespace
	bool loaded = true;
};

// Associazione ID -> gruppo di una scena Maya (zone e set di collisioni). Il nome del gruppo e' libero (non si deduce dall'ID); le
// scene e i gruppi non associati a nessun ID non entrano nel livello. Il gruppo di una zona contiene le stanze e gli oggetti della
// zona, quello di un set le mesh figlie (di solito una)
struct PRJ_LINK {
	int id = 0;
	string path, group;									// Scena (percorso relativo come PRJ_SCENE) e nome del gruppo
	bool loaded = true;									// Associato ma non caricato nell'editor se false
	bool Assigned () const { return !path.empty() && !group.empty(); }		// Senza scena e gruppo l'ID resta in elenco (riga dell'editor) ma non entra nel livello
};

// Slot di oggetto: dove si trova la geometria dell'oggetto (nome del file Maya con il percorso, nome del gruppo radice). Se lo slot e' presente in
// piu' zone la geometria e' la stessa (verificato su tutti i livelli originali con piu' zone): se ne elenca una sola
struct PRJ_SLOT {
	int id = 0;
	string path, group;
};

// Fake (sfondo lontano disegnato in base alla maschera FakeVisibility della stanza): non e' un nodo di nessuna scena, vive solo nel progetto. index = bit della
// maschera delle stanze, zone = ID della zona che lo contiene, slot = oggetto (geometria) della libreria degli slot, posizione e scala nel mondo
struct PRJ_FAKE {
	int index = 0, zone = 0, slot = 0;
	float pos[3] = {0, 0, 0}, scale[3] = {1, 1, 1};
	bool follow = false;								// Si sposta seguendo la telecamera (NodeFlags bit 8)
	string hash;										// Etichetta del nodo "nome (0xHASH)" o "0xHASH" (non letta dal gioco)
};

class PRJ_PROJECT {
public:
	string level;
	vector <PRJ_SCENE> scenes;
	vector <PRJ_LINK> zones, col_sets;					// Ordinati per ID al salvataggio
	vector <PRJ_SLOT> slots;							// Ordinati per ID al salvataggio
	vector <PRJ_FAKE> fakes;								// Ordinati per indice al salvataggio
	vector <pair <string, string>> settings;
	vector <pair <string, string>> sections;			// (nome, testo con righe terminate da \n)

	bool Load (const string &filename, string &error);
	bool Save (const string &filename, string &error) const;
	const string *Section (const string &name) const;	// nullptr se manca
	void SetSection (const string &name, const string &text);
	const string *Setting (const string &key) const;
	void SetSetting (const string &key, const string &value);
	const PRJ_LINK *Zone (int id) const;				// nullptr se l'ID non e' associato
	const PRJ_LINK *ColSet (int id) const;
};

// Testo di una sezione del progetto <cartella del livello>\Project\<LIVELLO>.PRJ (letto una volta e tenuto); false se il progetto o la
// sezione mancano
// Progetto <cartella del livello>\Project\<LIVELLO>.PRJ letto una volta e tenuto (zone e set di collisioni associati a scene e gruppi);
// nullptr se manca o non si legge
const PRJ_PROJECT *PRJ_Level (const string &folder_level, const string &level);

bool PRJ_LevelSection (const string &folder_level, const string &level, const string &section, string &text);
