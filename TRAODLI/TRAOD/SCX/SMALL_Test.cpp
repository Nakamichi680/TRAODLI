#include "stdafx.h"
#include "TRAOD/SCX/SMALL_Compiler.h"
#include "TRAOD/SCX/SCX_Functions.h"
#include "hash_Functions.h"


/*------------------------------------------------------------------------------------------------------------------
Prova del compilatore Small su un sorgente .p scritto da AMX_Decompile (TRAODLI.exe <file>.p):
1. compila il .p;
2. confronta tabelle, dati e codice con il .amx accanto (stesso nome): i dati devono essere identici byte per byte, il codice
   istruzione per istruzione (stampa la prima differenza con il contesto se TRAODLI_SMALL_VERBOSE e' impostata);
3. decompila il .amx prodotto e confronta il testo con il .p di partenza (stesse funzioni, stesse espressioni): e' la prova che
   il codice generato e' equivalente a quello originale anche dove le istruzioni differiscono.
------------------------------------------------------------------------------------------------------------------*/


// Nomi degli hash per AMX_Decompile: le costanti "const NOME = 0x...;" del .p di partenza (con gli stessi nomi la decompilazione
// del file ricompilato scrive le stesse costanti)
static map <int32_t, string> test_names;

string AMX_HashName (int32_t value)
{
	auto it = test_names.find(value);
	return it == test_names.end() ? "" : it->second;
}


static string ReadFile (const string &path)
{
	ifstream in(path, ios::binary);
	return string((istreambuf_iterator <char> (in)), istreambuf_iterator <char> ());
}


static string Hex (uint32_t v)
{
	char b[16];
	snprintf(b, sizeof(b), "%X", v);
	return b;
}


// Parametri di un'istruzione con gli indirizzi di salto / chiamata convertiti nell'indice dell'istruzione di destinazione
static vector <int32_t> Normalized (const AMX_SCRIPT &a, const AMX_INSTRUCTION &ins)
{
	vector <int32_t> p = ins.param;
	auto Index = [&](int32_t addr) { int k = a.FindInstruction((uint32_t)addr); return k; };
	bool jump = ins.opcode == OP_JUMP || (ins.opcode >= OP_JZER && ins.opcode <= OP_JSGEQ) || ins.opcode == OP_CALL || ins.opcode == OP_SWITCH;
	if (jump && !p.empty())
		p[0] = Index(p[0]);
	if (ins.opcode == OP_CASETBL && p.size() >= 2)
	{
		p[1] = Index(p[1]);
		for (size_t k = 3; k < p.size(); k += 2)
			p[k] = Index(p[k]);
	}
	return p;
}


static string Describe (const AMX_SCRIPT &a, size_t i)
{
	const AMX_INSTRUCTION &ins = a.code[i];
	string s = Hex(ins.address) + ": " + (ins.opcode < OP_NUM_OPCODES ? AMX_Opcodes[ins.opcode].name : "?");
	for (int32_t p : ins.param)
		s += " " + to_string(p);
	return s;
}


// Nomi degli hash (AMX_HashName) dalle costanti del sorgente: "const NOME = 0x...;"
void SMALL_LoadNames (const string &source)
{
	test_names.clear();
	istringstream in(source);
	string line;
	while (getline(in, line))
		if (line.compare(0, 6, "const ") == 0)
		{
			size_t eq = line.find(" = 0x");
			if (eq != string::npos)
				test_names[(int32_t)strtoul(line.c_str() + eq + 5, nullptr, 16)] = line.substr(6, eq - 6);
		}
}


bool SMALL_TestFile (const string &path)
{
	string name = path.substr(path.find_last_of("/\\") + 1);
	string source = ReadFile(path);
	if (source.empty())
	{
		printf("%s: cannot read\n", name.c_str());
		return false;
	}
	bool verbose = getenv("TRAODLI_SMALL_VERBOSE") != nullptr;

	SMALL_LoadNames(source);

	SM_PROGRAM program;
	string error;
	if (!SMALL_Parse(source, program, error))
	{
		printf("%s: PARSE ERROR %s\n", name.c_str(), error.c_str());
		return false;
	}
	vector <char> amx;
	if (!SMALL_Compile(program, amx, error))
	{
		printf("%s: COMPILE ERROR %s\n", name.c_str(), error.c_str());
		return false;
	}
	string base = path.substr(0, path.size() - 2);
	{
		ofstream out(base + ".new.amx", ios::binary);
		out.write(amx.data(), amx.size());
	}

	AMX_SCRIPT mine;
	if (!AMX_Load(amx.data(), (uint32_t)amx.size(), mine))
	{
		printf("%s: the compiled AMX does not load\n", name.c_str());
		return false;
	}

	// Confronto con l'originale
	bool dataOk = false, codeOk = false, tablesOk = false;
	string original = ReadFile(base + ".amx");
	string detail;
	if (!original.empty())
	{
		AMX_SCRIPT ref;
		if (AMX_Load(original.data(), (uint32_t)original.size(), ref))
		{
			tablesOk = ref.publics.size() == mine.publics.size() && ref.natives.size() == mine.natives.size();
			for (size_t i = 0; tablesOk && i < ref.publics.size(); i++)
				tablesOk = ref.publics[i].name == mine.publics[i].name && ref.publics[i].address == mine.publics[i].address;
			for (size_t i = 0; tablesOk && i < ref.natives.size(); i++)
				tablesOk = ref.natives[i].name == mine.natives[i].name;
			dataOk = ref.data_size == mine.data_size;
			for (uint32_t a = 0; dataOk && a < ref.data_size; a += 4)
				dataOk = ref.GetDataCell(a) == mine.GetDataCell(a);
			if (!dataOk && ref.data_size != mine.data_size)
				detail += " data " + to_string(mine.data_size) + " vs " + to_string(ref.data_size) + " bytes";
			size_t n = min(ref.code.size(), mine.code.size()), first = n;
			auto IsAddr = [](int op) { return op == OP_JUMP || (op >= OP_JZER && op <= OP_JSGEQ) || op == OP_CALL || op == OP_SWITCH || op == OP_CASETBL; };
			for (size_t i = 0; i < n && first == n; i++)											// Prima differenza di istruzioni (gli indirizzi dei salti si confrontano dopo)
				if (ref.code[i].opcode != mine.code[i].opcode || (!IsAddr(ref.code[i].opcode) && ref.code[i].param != mine.code[i].param))
					first = i;
			for (size_t i = 0; i < n && first == n; i++)
				if (Normalized(ref, ref.code[i]) != Normalized(mine, mine.code[i]))
					first = i;
			codeOk = first == n && ref.code.size() == mine.code.size();
			if (!codeOk)
			{
				detail += " code differs at instruction " + to_string(first) + " of " + to_string(ref.code.size());
				if (first < n)
					detail += " [" + Describe(ref, first) + " vs " + Describe(mine, first) + "]";
				if (verbose)
				{
					detail += "\n";
					for (size_t i = first >= 6 ? first - 6 : 0; i < min(first + 6, n); i++)
						detail += "    orig " + Describe(ref, i) + (i == first ? "   <<<" : "") + "\n";
					for (size_t i = first >= 6 ? first - 6 : 0; i < min(first + 6, mine.code.size()); i++)
						detail += "    mine " + Describe(mine, i) + (i == first ? "   <<<" : "") + "\n";
				}
			}
		}
	}

	// Ridecompilazione
	bool roundTrip = false;
	{
		string rt = base + ".rt.p";
		if (AMX_Decompile(mine, rt))
		{
			string a = ReadFile(rt), b = source;
			auto Body = [](const string &s)
			{
				string out;
				istringstream in(s);
				string line;
				getline(in, line);																// Prima riga: nome del file
				while (getline(in, line))
				{
					if (!line.empty() && line.back() == '\r')
						line.pop_back();
					out += line + "\n";
				}
				return out;
			};
			a = Body(a);
			b = Body(b);
			roundTrip = a == b;
			if (!roundTrip && verbose)
			{
				istringstream ia(a), ib(b);
				string la, lb;
				int line = 1;
				while (true)
				{
					bool ga = (bool)getline(ia, la), gb = (bool)getline(ib, lb);
					if (!ga && !gb)
						break;
					if (la != lb || ga != gb)
					{
						detail += "\n    round trip line " + to_string(line) + ":\n      orig  " + lb + "\n      mine  " + la;
						break;
					}
					line++;
				}
			}
		}
		else
			detail += " (decompilation failed)";
		remove(rt.c_str());
	}
	printf("%s: tables=%s data=%s code=%s roundtrip=%s%s\n", name.c_str(), tablesOk ? "OK" : "DIFF", dataOk ? "OK" : "DIFF", codeOk ? "OK" : "DIFF", roundTrip ? "OK" : "DIFF", detail.c_str());
	return dataOk && roundTrip;
}


// Riscrive il .p di un .amx con il decompilatore (stessi nomi di hash del .p esistente accanto): serve ad aggiornare i sorgenti dopo una
// modifica del decompilatore senza rieseguire l'esportazione di TRAODLE. Sovrascrive <nome>.p
bool SMALL_RegenerateSource (const string &path)
{
	string base = path.substr(0, path.size() - 4);
	string original = ReadFile(path);
	AMX_SCRIPT amx;
	if (original.empty() || !AMX_Load(original.data(), (uint32_t)original.size(), amx))
	{
		printf("%s: cannot load\n", path.c_str());
		return false;
	}
	test_names.clear();
	{
		istringstream in(ReadFile(base + ".p"));
		string line;
		while (getline(in, line))
			if (line.compare(0, 6, "const ") == 0)
			{
				size_t eq = line.find(" = 0x");
				if (eq != string::npos)
					test_names[(int32_t)strtoul(line.c_str() + eq + 5, nullptr, 16)] = line.substr(6, eq - 6);
			}
	}
	size_t slash = base.find_last_of("/\\");
	string name = base.substr(slash + 1);
	SetCurrentDirectoryA(base.substr(0, slash).c_str());								// L'intestazione del .p e' il nome del file passato
	return AMX_Decompile(amx, name + ".p");
}
