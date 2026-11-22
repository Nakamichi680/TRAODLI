#pragma once


/*------------------------------------------------------------------------------------------------------------------
Compilatore Small 2.x per i sorgenti .p scritti da AMX_Decompile (TRAODLE). Legge il dialetto del decompilatore (native, const,
new globali con i valori esatti di ogni cella, funzioni func_XXXX / public, if / else / switch / for / while / return,
float come +, -, *, /, confronti) e produce un file AMX (file version 6, flags 4 = codice e dati compressi) con lo stesso formato
del compilatore originale: dati identici byte per byte, codice generato come Small (stesse sequenze di istruzioni e stessa
ottimizzazione peephole, dove il dialetto lo permette).
Passi: SMALL_Parse (lexer + parser -> AST), SMALL_Compile (tipi int / float, dati, codice, peephole, immagine AMX).
------------------------------------------------------------------------------------------------------------------*/


struct SM_EXPR;
struct SM_STMT;
typedef shared_ptr <SM_EXPR> SM_E;
typedef shared_ptr <SM_STMT> SM_S;


enum SM_EKIND { EK_INT, EK_FLOAT, EK_STR, EK_VAR, EK_INDEX, EK_CALL, EK_UNARY, EK_BINARY, EK_LOGICAL, EK_ASSIGN, EK_INCDEC, EK_COND };


struct SM_EXPR {
	SM_EKIND kind = EK_INT;
	string op;											// Operatore (BINARY, UNARY, LOGICAL, ASSIGN, INCDEC)
	int32_t value = 0;									// INT: valore; FLOAT: bit del float
	bool packed = false;								// STR: stringa packed (!"...")
	string text;										// STR: caratteri (gia' senza escape)
	string name;										// VAR, CALL
	bool paren = false;										// Scritta tra parentesi: un && / || annidato non si fonde nella catena
	bool prefix = false;								// INCDEC: ++x / --x
	vector <SM_E> args;									// Operandi (INDEX: array e indici; CALL: argomenti)
	int line = 0;
	bool isFloat = false;								// Risultato float (inferenza dei tipi)
	int tv = -1;										// Variabile di tipo (union-find) dell'espressione
	void *sym = nullptr;									// VAR / INDEX: simbolo risolto (SYM)
	int func = -1;										// CALL: funzione dello script (indice), -1 nativa
	int native = -1;									// CALL: nativa (indice nella tabella)
};


struct SM_DECL {										// new [Float:]nome[n][m] [= valore]
	string name;
	bool isFloat = false;								// Tag Float:
	vector <int> dims;									// Dimensioni (vuoto = variabile semplice)
	int address = -1;									// Indirizzo nei dati scritto dopo il nome (nome @0x0008): la variabile globale rinominata resta dov'e'
	bool hasInit = false;
	vector <SM_E> init;									// Valori della lista (gli array 2D: righe appiattite)
	vector <int> rowLengths;							// Array 2D: celle per riga
	SM_E scalar;										// Inizializzazione di una variabile semplice (o stringa)
	int line = 0;
	void *sym = nullptr;									// Simbolo creato dalla dichiarazione
};


enum SM_SKIND { SK_BLOCK, SK_DECL, SK_EXPR, SK_IF, SK_WHILE, SK_DO, SK_FOR, SK_SWITCH, SK_BREAK, SK_RETURN, SK_EMPTY };


struct SM_CASE {
	vector <SM_E> values;								// Vuoto = default
	bool isDefault = false;
	SM_S body;
};


struct SM_STMT {
	SM_SKIND kind = SK_EMPTY;
	SM_E expr;											// Espressione / condizione / valore di return
	vector <SM_S> list;									// BLOCK
	SM_S a, b;											// IF: ramo then / else; WHILE, DO, FOR: corpo (a); FOR: inizializzazione (b)
	SM_E incr;											// FOR: incremento
	vector <SM_CASE> cases;
	vector <SM_DECL> decls;								// DECL
	int line = 0;
};


struct SM_PARAM {
	string name;
	bool isRef = false;									// &argN
};


struct SM_FUNC {
	string name;
	bool isPublic = false;
	vector <SM_PARAM> params;
	SM_S body;
	int line = 0;
	uint32_t address = 0;								// Indirizzo nel codice (dopo la generazione)
};


struct SM_NATIVE {
	string name;
	int nargs = 0;
	vector <bool> refs;									// Parametri per riferimento (&aN): indirizzo della variabile o cella sull'heap
};


struct SM_PROGRAM {
	vector <SM_NATIVE> natives;
	vector <pair <string, int32_t>> consts;
	vector <SM_DECL> globals;
	vector <SM_FUNC> funcs;
};


bool SMALL_Parse (const string &source, SM_PROGRAM &program, string &error);

// Compila il programma in un file AMX; error ha il motivo se fallisce
bool SMALL_Compile (SM_PROGRAM &program, vector <char> &amx, string &error);

// Prova su un file .p: compila, confronta dati e codice con il .amx accanto e ridecompila per confrontare con il .p
bool SMALL_TestFile (const string &path);

// Riscrive il .p di un .amx con il decompilatore (sovrascrive <nome>.p)
bool SMALL_RegenerateSource (const string &path);

// Nomi degli hash dalle costanti del sorgente (per AMX_HashName durante la decompilazione)
void SMALL_LoadNames (const string &source);

// Archivio SCX del livello: ricompila gli script modificati (SCX_Write.cpp), writer e confronto del formato
bool SCX_Write (const string &filename, vector <char> &data);
bool SCX_HasSourceScripts (const string &level);						// Ci sono .p in Scripts o nel progetto: l'SCX si crea anche senza il file originale
bool SCX_Compare (const string &filename, const vector <char> &original, const vector <char> &rebuilt);
