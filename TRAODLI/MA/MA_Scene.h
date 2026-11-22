#pragma once
#include <set>


/*------------------------------------------------------------------------------------------------------------------
Lettore generico dei file Maya ASCII scritti da TRAODLE (e da Maya): ogni nodo "createNode" con tipo, nome, parent e
tutti i suoi "setAttr" (valori come testo, senza i flag -l/-k/-type/...), piu' la lista delle connectAttr.
Gli attributi personalizzati di TRAODLE (int, float con testo esatto, string) si leggono con Int/Float/Str.
------------------------------------------------------------------------------------------------------------------*/


class MA_NODE {
public:
	string type;										// Tipo del nodo (transform, camera, mesh, ...)
	string name;
	string parent;										// "" se il nodo e' alla radice
	map <string, vector <string>> attr;					// Nome dell'attributo senza il punto iniziale -> valori

	bool Has (const string &a) const { return attr.find(a) != attr.end(); }
	string Str (const string &a, const string &def = "") const;			// Primo valore (stringhe senza virgolette)
	int Int (const string &a, int def = 0) const;
	float Float (const string &a, float def = 0) const;					// strtof: testo esatto -> stesso float
	bool Vec3 (const string &a, float &x, float &y, float &z) const;	// Attributi double3 (.t, .r, .s, ...)
	vector <float> Floats (const string &a) const;						// Valori di un attributo (anche stringa: "1 2 3") come float
	vector <string> Tokens (const string &base) const;					// Parole di un array multi-istruzione (.fc[0:499] polyFaces, ...) nell'ordine degli indici
	vector <float> Array (const string &base) const;					// Array multi-istruzione (.vt[0:7], .vt[8:15], ...) nell'ordine degli indici
};


// Passo del registro delle modifiche di una scena (level editor: annulla / ripeti senza copiare la scena)
struct MA_STEP {
	int kind = 0;										// 0 nodi / connessioni aggiunti, 1 tolti, 2 padre cambiato, 3 connessione sostituita, 6 nodi rinominati insieme, 5 valori di un attributo cambiati
	vector <pair <size_t, MA_NODE>> nodes;				// Con l'indice che avevano (o avranno) nel vettore dei nodi, in ordine crescente
	vector <pair <size_t, pair <string, string>>> links;	// Idem per le connessioni (kind 3: [0] vecchia, [1] nuova; kind 6: (vecchio nome, nuovo nome) di ogni nodo rinominato)
	string name, from, to;							// kind 2: nodo, padre prima, padre dopo; kind 5: nodo (name), attributo (from)
	vector <string> before, after;					// kind 5: valori dell'attributo prima e dopo
};


class MA_SCENE {
public:
	vector <MA_NODE> nodes;								// In ordine di file
	vector <pair <string, string>> connections;			// connectAttr sorgente -> destinazione

	bool Load (const string &filename);
	const MA_NODE *Find (const string &name) const;		// nullptr se non esiste
	void Remove (const set <string> &names);			// Toglie i nodi e le connessioni che li riguardano (level editor)
	void Insert (const vector <MA_NODE> &added, const vector <pair <string, string>> &links);	// Aggiunge nodi e connessioni (level editor)
	// Registro: con journal impostato Remove / Insert / SetParent / SetLink aggiungono un passo; Apply lo applica (forward) o lo
	// annulla (senza registrarlo)
	vector <MA_STEP> *journal = nullptr;
	void Apply (const MA_STEP &step, bool forward);
	void SetParent (const string &name, const string &parent);
	void SetLink (size_t i, const pair <string, string> &link);
	bool RenameMany (const vector <pair <string, string>> &renames);	// Rinomina piu' nodi insieme (vecchio, nuovo): i figli (parent) e le connessioni seguono; nessuna collisione tra i nuovi nomi e quelli che restano (level editor, un solo passo registrato)
	void SetValues (const string &name, const string &attr, const vector <string> &values);	// Cambia i valori di un attributo (level editor, registrato)
	MA_NODE *FindW (const string &name);
	vector <const MA_NODE*> Children (const string &parent) const;
	const vector <size_t> &ConnectionsFrom (const string &node) const;	// Indici in connections con sorgente "node.*"
	const vector <size_t> &ConnectionsTo (const string &node) const;	// Indici in connections con destinazione "node.*"

private:
	map <string, size_t> index;
	mutable bool indexed = false;						// Indici dei figli e delle connessioni, costruiti alla prima richiesta
	mutable map <string, vector <size_t>> children, from, to;
	void BuildIndex () const;
};
