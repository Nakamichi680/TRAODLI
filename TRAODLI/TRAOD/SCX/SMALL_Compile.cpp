#include "stdafx.h"
#include <deque>
#include "TRAOD/SCX/SMALL_Compiler.h"
#include "TRAOD/SCX/SCX_Functions.h"


/*------------------------------------------------------------------------------------------------------------------
Compilatore Small 2.x: tipi, dati, codice, ottimizzazione peephole e immagine AMX.

Registri e stack come nel compilatore originale (sc3.c / sc4.c / sc7.c di Small 2.x): le espressioni lasciano il risultato in PRI;
negli operatori binari l'operando sinistro e' in ALT e il destro in PRI (con una costante a sinistra il destro si calcola per primo
e la costante va in ALT); le chiamate mettono gli argomenti sullo stack da destra a sinistra. Il codice naive viene poi ridotto
da un peephole con le stesse regole di Small (push.c, push.s, push.adr, eq.c.pri, add.c, jneq al posto di eq + jzer, ...).
Operatori float: i tipi int / float non si leggono nel .p (il decompilatore scrive + - * / e i confronti float come operatori), si
ricavano per unificazione dei tipi di variabili, costanti, argomenti e risultati; un operatore con operandi float diventa la
chiamata della nativa floatadd / floatsub / floatmul / floatdiv / floatcmp.
------------------------------------------------------------------------------------------------------------------*/


namespace {

struct SM_ERROR { string text; };

const int P_LABEL = 1000, P_BARRIER = 1001;					// Pseudo-istruzioni (nessun codice)


struct INS {
	int op = 0;
	int32_t a = 0;												// Operando
	int label = -1;												// Operando = indirizzo di un'etichetta
	int func = -1;												// Operando = indirizzo di una funzione dello script
	vector <int32_t> table;										// casetbl: coppie (valore, etichetta) dopo il default
	int defLabel = -1;											// casetbl: etichetta di default
};


struct SYM {
	string name;
	enum { GLOBAL, LOCAL, ARG } scope = GLOBAL;
	int32_t addr = 0;											// GLOBAL: indirizzo nei dati; LOCAL: offset nel frame (negativo); ARG: 12 + 4 * indice
	bool isArray = false;
	vector <int> dims;
	bool isRef = false;											// Argomento per riferimento (&arg)
	bool argArray = false;										// Argomento usato come array (puntatore)
	int tv = -1;												// Tipo degli elementi / della variabile (union-find)
	int cells = 1;
};


const char *FLOAT_NATIVES[] = {"floatadd", "floatsub", "floatmul", "floatdiv", "floatcmp", nullptr};


class COMPILER {
public:
	SM_PROGRAM &P;
	vector <int> tvParent;
	vector <char> tvFloat;
	deque <SYM> pool;
	map <string, SYM*> globals;
	map <string, int> funcIndex, nativeIndex;
	vector <int> funcRet;
	vector <vector <SYM*>> funcParams;
	vector <int> opKind;										// Per funzione: 0 normale, 1 operatore stock aritmetico, 2 operatore stock relazionale
	vector <int> usedNative;									// Ordine di primo utilizzo delle native: indice nella tabella finale
	vector <int> nativeOut;										// Per ogni nativa dichiarata: indice nella tabella AMX (-1 = non usata)
	vector <SM_NATIVE> nativeTable;

	vector <int32_t> data;										// Celle del blocco dati
	vector <INS> code;
	int labelCount = 0;
	vector <uint32_t> labelAddr;
	vector <vector <int>> scopeStack;							// (non usato dal codegen: i simboli sono gia' risolti)

	// stato della funzione in compilazione
	int frame = 0;												// Byte di variabili locali allocati
	vector <int> breakLabels;
	int nextNativeIndex = 0;
	bool callStyle = false;										// Corpo di un operatore stock: le native float si chiamano con gli argomenti da destra a sinistra
	bool skipFill = false;										// Dichiarazione di un array subito riempito da una copia: niente fill

	COMPILER (SM_PROGRAM &program) : P(program) {}

	[[noreturn]] void Fail (int line, const string &m)
	{
		SM_ERROR e;
		e.text = "line " + to_string(line) + ": " + m;
		throw e;
	}

	// ---- Tipi (union-find)
	int NewTV (bool isFloat = false)
	{
		tvParent.push_back((int)tvParent.size());
		tvFloat.push_back(isFloat);
		return (int)tvParent.size() - 1;
	}
	int Find (int a)
	{
		while (tvParent[a] != a)
			a = tvParent[a] = tvParent[tvParent[a]];
		return a;
	}
	void Unify (int a, int b)
	{
		a = Find(a);
		b = Find(b);
		if (a == b)
			return;
		tvParent[b] = a;
		tvFloat[a] = tvFloat[a] || tvFloat[b];
	}
	bool IsFloatTV (int a) { return tvFloat[Find(a)] != 0; }

	// ---- Simboli e inferenza dei tipi
	vector <map <string, SYM*>> scopes;

	SYM *Lookup (const string &name, int line)
	{
		for (size_t i = scopes.size(); i-- > 0;)
		{
			auto it = scopes[i].find(name);
			if (it != scopes[i].end())
				return it->second;
		}
		auto g = globals.find(name);
		if (g != globals.end())
			return g->second;
		Fail(line, "undefined symbol " + name);
	}

	SYM *NewSym (const string &name)
	{
		pool.emplace_back();
		pool.back().name = name;
		return &pool.back();
	}

	int curFunc = -1;

	int InferCall (SM_E e)
	{
		auto f = funcIndex.find(e->name);
		vector <int> args;
		for (SM_E &a : e->args)
			args.push_back(Infer(a));
		if (f != funcIndex.end())
		{
			e->func = f->second;
			if (e->args.size() != funcParams[f->second].size())
				Fail(e->line, "wrong number of arguments for " + e->name);
			for (size_t i = 0; i < args.size(); i++)
				if (!funcParams[f->second][i]->isArray && !funcParams[f->second][i]->isRef)
					Unify(args[i], funcParams[f->second][i]->tv);
			return funcRet[f->second];
		}
		auto n = nativeIndex.find(e->name);
		if (n == nativeIndex.end())
			Fail(e->line, "undefined function " + e->name);
		e->native = n->second;
		const string &name = e->name;
		bool isF = false, argsF = false;
		for (int k = 0; FLOAT_NATIVES[k]; k++)
			if (name == FLOAT_NATIVES[k])
				argsF = true;
		isF = name == "float" || name == "floatadd" || name == "floatsub" || name == "floatmul" || name == "floatdiv";
		if (argsF)
			for (int a : args)
				tvFloat[Find(a)] = 1;
		return NewTV(isF);
	}

	int Infer (SM_E e)
	{
		int tv = -1;
		switch (e->kind)
		{
		case EK_INT:	tv = NewTV(); break;
		case EK_FLOAT:	tv = NewTV(true); break;
		case EK_STR:	tv = NewTV(); break;
		case EK_VAR:
		{
			SYM *s = Lookup(e->name, e->line);
			e->sym = s;
			tv = s->tv;
			break;
		}
		case EK_INDEX:
		{
			SYM *s = Lookup(e->args[0]->name, e->line);
			e->sym = s;
			e->args[0]->sym = s;
			if (s->scope == SYM::ARG && !s->isRef)
				s->argArray = true;
			for (size_t i = 1; i < e->args.size(); i++)
				Infer(e->args[i]);
			tv = s->tv;
			break;
		}
		case EK_CALL:
			tv = InferCall(e);
			break;
		case EK_UNARY:
		{
			int a = Infer(e->args[0]);
			tv = e->op == "-" ? a : NewTV();
			break;
		}
		case EK_BINARY:
		{
			int a = Infer(e->args[0]), b = Infer(e->args[1]);
			const string &op = e->op;
			bool arith = op == "+" || op == "-" || op == "*" || op == "/";
			bool cmp = op == "==" || op == "!=" || op == "<" || op == ">" || op == "<=" || op == ">=";
			if (arith || cmp)
				Unify(a, b);
			tv = arith ? a : NewTV();
			break;
		}
		case EK_LOGICAL:
			Infer(e->args[0]);
			Infer(e->args[1]);
			tv = NewTV();
			break;
		case EK_ASSIGN:
		{
			int l = Infer(e->args[0]), r = Infer(e->args[1]);
			if (!(e->args[0]->kind == EK_VAR && ((SYM*)e->args[0]->sym)->isArray))
				Unify(l, r);
			tv = l;
			break;
		}
		case EK_INCDEC:
			tv = Infer(e->args[0]);
			break;
		case EK_COND:
		{
			Infer(e->args[0]);
			int a = Infer(e->args[1]), b = Infer(e->args[2]);
			Unify(a, b);
			tv = a;
			break;
		}
		}
		e->tv = tv;
		return tv;
	}

	void InferDecl (SM_DECL &d, bool global)
	{
		SYM *s = NewSym(d.name);
		d.sym = s;
		s->scope = global ? SYM::GLOBAL : SYM::LOCAL;
		s->dims = d.dims;
		s->isArray = !d.dims.empty();
		s->tv = NewTV(d.isFloat);
		int cells = 1;
		if (d.dims.size() == 1)
			cells = d.dims[0];
		else if (d.dims.size() == 2)
			cells = d.dims[0] + d.dims[0] * d.dims[1];
		s->cells = cells;
		if (d.scalar)
		{
			int v = Infer(d.scalar);
			if (!s->isArray)
				Unify(s->tv, v);
		}
		for (SM_E &e : d.init)
			Unify(s->tv, Infer(e));
		if (global)
			globals[d.name] = s;
		else
			scopes.back()[d.name] = s;
	}

	void InferStmt (SM_S s)
	{
		if (!s)
			return;
		switch (s->kind)
		{
		case SK_BLOCK:
			scopes.emplace_back();
			for (SM_S &c : s->list)
				InferStmt(c);
			scopes.pop_back();
			break;
		case SK_DECL:
			for (SM_DECL &d : s->decls)
				InferDecl(d, false);
			break;
		case SK_EXPR:
			Infer(s->expr);
			break;
		case SK_IF:
			Infer(s->expr);
			InferStmt(s->a);
			InferStmt(s->b);
			break;
		case SK_WHILE:
		case SK_DO:
			Infer(s->expr);
			InferStmt(s->a);
			break;
		case SK_FOR:
			scopes.emplace_back();
			InferStmt(s->b);
			if (s->expr)
				Infer(s->expr);
			if (s->incr)
				Infer(s->incr);
			InferStmt(s->a);
			scopes.pop_back();
			break;
		case SK_SWITCH:
			Infer(s->expr);
			for (SM_CASE &c : s->cases)
			{
				for (SM_E &v : c.values)
					Infer(v);
				InferStmt(c.body);
			}
			break;
		case SK_RETURN:
			if (s->expr)
				Unify(funcRet[curFunc], Infer(s->expr));
			break;
		default:
			break;
		}
	}

	// Funzione che il compilatore originale ha generato da un operatore stock di float.inc: corpo = un solo return di un'operazione float tra
	// argomenti e float(argomento). I suoi chiamanti hanno usato l'operatore (valori in ALT / PRI), non una chiamata normale
	int OperatorKind (SM_FUNC &f)
	{
		if (f.isPublic || f.params.size() != 2 || !f.body || f.body->list.size() != 1 || f.body->list[0]->kind != SK_RETURN || !f.body->list[0]->expr)
			return 0;
		SM_E e = f.body->list[0]->expr;
		if (e->kind != EK_BINARY)
			return 0;
		auto Operand = [&](SM_E x)
		{
			if (x->kind == EK_CALL && x->name == "float" && x->args.size() == 1)
				x = x->args[0];
			return x->kind == EK_VAR && (x->name == f.params[0].name || x->name == f.params[1].name);
		};
		if (!Operand(e->args[0]) || !Operand(e->args[1]))
			return 0;
		const string &op = e->op;
		if (op == "+" || op == "-" || op == "*" || op == "/")
			return 1;
		return op == "==" || op == "!=" || op == "<" || op == ">" || op == "<=" || op == ">=" ? 2 : 0;
	}

	void InferAll ()
	{
		for (SM_FUNC &f : P.funcs)
			opKind.push_back(OperatorKind(f));
		for (size_t n = 0; n < P.natives.size(); n++)
			nativeIndex[P.natives[n].name] = (int)n;
		for (size_t f = 0; f < P.funcs.size(); f++)
		{
			funcIndex[P.funcs[f].name] = (int)f;
			funcRet.push_back(NewTV());
			vector <SYM*> params;
			for (size_t a = 0; a < P.funcs[f].params.size(); a++)
			{
				SYM *s = NewSym(P.funcs[f].params[a].name);
				s->scope = SYM::ARG;
				s->addr = 12 + 4 * (int)a;
				s->isRef = P.funcs[f].params[a].isRef;
				s->tv = NewTV();
				params.push_back(s);
			}
			funcParams.push_back(params);
		}
		for (SM_DECL &d : P.globals)
			InferDecl(d, true);
		for (size_t f = 0; f < P.funcs.size(); f++)
		{
			curFunc = (int)f;
			scopes.clear();
			scopes.emplace_back();
			for (SYM *s : funcParams[f])
				scopes.back()[s->name] = s;
			InferStmt(P.funcs[f].body);
		}
		// Argomenti usati come array: il tipo degli elementi
		for (SM_NATIVE &n : P.natives)
			(void)n;
	}

	// ---- Dati
	// Le variabili globali del decompilatore si chiamano g_XXXX con XXXX = indirizzo esadecimale nei dati: stanno li' (le stringhe
	// del codice riempiono i vuoti, nell'ordine di apparizione; le variabili con un altro nome vanno dopo)
	struct REGION { int32_t from, to; };
	vector <REGION> regions;

	static int DeclCells (const SM_DECL &d)
	{
		if (d.dims.empty())
			return 1;
		if (d.dims.size() == 1)
			return d.dims[0];
		return d.dims[0] + d.dims[0] * d.dims[1];
	}

	void CollectStrings (SM_E e, vector <SM_E> &list)
	{
		if (!e)
			return;
		if (e->kind == EK_STR)
			list.push_back(e);
		for (SM_E &a : e->args)
			CollectStrings(a, list);
	}

	void CollectStringsStmt (SM_S s, vector <SM_E> &list)
	{
		if (!s)
			return;
		switch (s->kind)
		{
		case SK_BLOCK:
			for (SM_S &c : s->list)
				CollectStringsStmt(c, list);
			break;
		case SK_DECL:
			for (SM_DECL &d : s->decls)
			{
				CollectStrings(d.scalar, list);
				for (SM_E &e : d.init)
					CollectStrings(e, list);
			}
			break;
		case SK_EXPR:
		case SK_RETURN:
			CollectStrings(s->expr, list);
			break;
		case SK_IF:
			CollectStrings(s->expr, list);
			CollectStringsStmt(s->a, list);
			CollectStringsStmt(s->b, list);
			break;
		case SK_WHILE:
			CollectStrings(s->expr, list);
			CollectStringsStmt(s->a, list);
			break;
		case SK_DO:
			CollectStringsStmt(s->a, list);
			CollectStrings(s->expr, list);
			break;
		case SK_FOR:
			CollectStringsStmt(s->b, list);
			CollectStrings(s->expr, list);
			CollectStrings(s->incr, list);
			CollectStringsStmt(s->a, list);
			break;
		case SK_SWITCH:
			CollectStrings(s->expr, list);
			for (SM_CASE &c : s->cases)
			{
				for (SM_E &v : c.values)
					CollectStrings(v, list);
				CollectStringsStmt(c.body, list);
			}
			break;
		default:
			break;
		}
	}

	static int StringCells (const SM_E &e)
	{
		return e->packed ? (int)e->text.size() / 4 + 1 : (int)e->text.size() + 1;
	}

	void LayoutGlobals ()
	{
		int32_t end = 0;
		vector <SM_DECL*> loose;
		for (SM_DECL &d : P.globals)
		{
			SYM *s = (SYM*)d.sym;
			bool pinned = d.address >= 0 || (d.name.size() > 2 && d.name.compare(0, 2, "g_") == 0 && d.name.find_first_not_of("0123456789ABCDEF", 2) == string::npos);
			if (!pinned)
			{
				loose.push_back(&d);
				continue;
			}
			s->addr = d.address >= 0 ? d.address : (int32_t)strtoul(d.name.c_str() + 2, nullptr, 16);
			regions.push_back({s->addr, s->addr + DeclCells(d) * 4});
			end = max(end, s->addr + DeclCells(d) * 4);
		}
		sort(regions.begin(), regions.end(), [](const REGION &a, const REGION &b) { return a.from < b.from; });

		// Stringhe: nei vuoti tra le variabili con indirizzo, poi in fondo
		vector <SM_E> strings;
		for (SM_FUNC &f : P.funcs)
			CollectStringsStmt(f.body, strings);
		int32_t cursor = 0;
		size_t region = 0;
		for (SM_E &e : strings)
		{
			int32_t size = StringCells(e) * 4;
			for (;;)
			{
				while (region < regions.size() && regions[region].to <= cursor)
					region++;
				if (region < regions.size() && regions[region].from < cursor + size)
					cursor = regions[region].to;						// Non entra: dopo la variabile
				else
					break;
			}
			e->value = cursor;											// Indirizzo della stringa
			cursor += size;
			end = max(end, cursor);
		}
		for (SM_DECL *d : loose)
		{
			SYM *s = (SYM*)d->sym;
			s->addr = end;
			end += DeclCells(*d) * 4;
		}
		data.assign((size_t)end / 4, 0);

		// Valori
		for (SM_DECL &d : P.globals)
		{
			SYM *s = (SYM*)d.sym;
			size_t at = (size_t)s->addr / 4;
			auto Value = [&](SM_E e) -> int32_t
			{
				if (e->kind == EK_INT || e->kind == EK_FLOAT)
					return e->value;
				Fail(e->line, "constant expected in the initializer of " + d.name);
			};
			if (d.dims.empty())
				data[at] = d.scalar ? Value(d.scalar) : 0;
			else if (d.dims.size() == 1)
			{
				for (size_t k = 0; k < d.init.size() && k < (size_t)d.dims[0]; k++)
					data[at + k] = Value(d.init[k]);
			}
			else
			{
				// Array 2D: tabella degli offset delle righe seguita dalle righe
				int rows = d.dims[0], cols = d.dims[1];
				for (int r = 0; r < rows; r++)
					data[at + r] = (rows - r + r * cols) * 4;
				size_t k = 0;
				for (int r = 0; r < rows; r++)
					for (int col = 0; col < cols; col++)
						data[at + rows + (size_t)r * cols + col] = k < d.init.size() ? Value(d.init[k++]) : 0;
			}
		}
		for (SM_E &e : strings)
			WriteString(e);
	}

	void WriteString (SM_E &e)
	{
		size_t at = (size_t)e->value / 4;
		if (e->packed)
		{
			size_t n = e->text.size() / 4 + 1;
			for (size_t c = 0; c < n; c++)
			{
				uint32_t cell = 0;
				for (int k = 0; k < 4; k++)
				{
					size_t i = c * 4 + k;
					cell = (cell << 8) | (i < e->text.size() ? (unsigned char)e->text[i] : 0);
				}
				data[at + c] = (int32_t)cell;
			}
		}
		else
			for (size_t i = 0; i < e->text.size(); i++)
				data[at + i] = (unsigned char)e->text[i];
	}

	// ---- Generazione del codice
	int NewLabel () { return labelCount++; }
	void Emit (int op, int32_t a = 0)
	{
		INS i;
		i.op = op;
		i.a = a;
		code.push_back(i);
	}
	void EmitLabelRef (int op, int label)
	{
		INS i;
		i.op = op;
		i.label = label;
		code.push_back(i);
	}
	void PlaceLabel (int label)
	{
		INS i;
		i.op = P_LABEL;
		i.a = label;
		code.push_back(i);
	}
	void Barrier () { Emit(P_BARRIER); }

	void LoadConst (int32_t v, bool alt)
	{
		if (v == 0)
			Emit(alt ? OP_ZERO_ALT : OP_ZERO_PRI);
		else
			Emit(alt ? OP_CONST_ALT : OP_CONST_PRI, v);
	}

	static bool IsConst (const SM_E &e) { return e->kind == EK_INT || e->kind == EK_FLOAT; }

	bool IsFloatOp (const SM_E &e)
	{
		return Find(e->tv) >= 0 && IsFloatTV(e->tv);
	}

	// Indirizzo dell'array / variabile in un registro
	void AddrOf (SYM *s, bool alt)
	{
		if (s->scope == SYM::GLOBAL)
			Emit(alt ? OP_CONST_ALT : OP_CONST_PRI, s->addr);
		else if (s->scope == SYM::LOCAL)
			Emit(alt ? OP_ADDR_ALT : OP_ADDR_PRI, s->addr);
		else if (s->isRef || s->argArray)
			Emit(alt ? OP_LOAD_S_ALT : OP_LOAD_S_PRI, s->addr);
		else
			Emit(alt ? OP_ADDR_ALT : OP_ADDR_PRI, s->addr);
	}

	void NativeCall (int idx, int nargs)
	{
		Emit(OP_PUSH_C, nargs * 4);
		Emit(OP_SYSREQ_C, NativeSlot(idx));
		Emit(OP_STACK, nargs * 4 + 4);
	}

	int NativeSlot (int declared)
	{
		if (nativeOut[declared] < 0)
		{
			nativeOut[declared] = nextNativeIndex++;
			nativeTable.push_back(P.natives[declared]);
		}
		return nativeOut[declared];
	}

	int NativeByName (const string &name, int line)
	{
		auto n = nativeIndex.find(name);
		if (n == nativeIndex.end())
			Fail(line, "the native " + name + " is needed by the code but it is not declared");
		return n->second;
	}

	// Indirizzo di una riga di un array 2D in PRI: cella del vettore di indirezione + il suo contenuto (offset relativo alla cella)
	void RowAddress (SYM *s, SM_E row)
	{
		AddrOf(s, false);
		if (IsConst(row))
		{
			if (row->value)
				Emit(OP_ADD_C, row->value * 4);
		}
		else
		{
			Emit(OP_PUSH_PRI);
			Expr(row);
			Emit(OP_POP_ALT);
			Emit(OP_IDXADDR);
			Barrier();
			Emit(OP_MOVE_ALT);
			Emit(OP_LOAD_I);
			Emit(OP_ADD);
			return;
		}
		Barrier();
		Emit(OP_PUSH_PRI);
		Emit(OP_LOAD_I);
		Emit(OP_POP_ALT);
		Emit(OP_ADD);
	}

	// Elemento di un array: indirizzo in PRI
	void ElementAddress (SM_E e)
	{
		SYM *s = (SYM*)e->sym;
		if (s->dims.size() == 2 || e->args.size() == 3)															// Array 2D: riga (e colonna)
		{
			RowAddress(s, e->args[1]);
			if (e->args.size() == 3)
			{
				SM_E col = e->args[2];
				if (IsConst(col))
				{
					if (col->value)
						Emit(OP_ADD_C, col->value * 4);
				}
				else
				{
					Emit(OP_PUSH_PRI);
					Barrier();
					Expr(col);
					Emit(OP_POP_ALT);
					Emit(OP_IDXADDR);
				}
			}
			return;
		}
		SM_E ix = e->args[1];
		if (IsConst(ix))
		{
			AddrOf(s, false);
			if (ix->value)
				Emit(OP_ADD_C, ix->value * 4);
		}
		else
		{
			AddrOf(s, false);
			Emit(OP_PUSH_PRI);
			Expr(ix);
			Emit(OP_POP_ALT);
			Emit(OP_IDXADDR);
		}
	}

	SM_E preloaded;														// Operando il cui valore e' gia' in PRI

	void Expr (SM_E e)
	{
		if (e == preloaded)
		{
			preloaded = nullptr;
			return;
		}
		switch (e->kind)
		{
		case EK_INT:
		case EK_FLOAT:
			LoadConst(e->value, false);
			break;
		case EK_STR:
			Emit(OP_CONST_PRI, e->value);									// Indirizzo assegnato da LayoutGlobals
			break;
		case EK_VAR:
		{
			SYM *s = (SYM*)e->sym;
			if (s->isArray || s->argArray)
				AddrOf(s, false);
			else if (s->scope == SYM::GLOBAL)
				Emit(OP_LOAD_PRI, s->addr);
			else if (s->isRef)
				Emit(OP_LREF_S_PRI, s->addr);
			else
				Emit(OP_LOAD_S_PRI, s->addr);
			break;
		}
		case EK_INDEX:
		{
			SYM *s = (SYM*)e->sym;
			SM_E ix = e->args[1];
			if (s->dims.size() == 2 && e->args.size() == 2)
			{
				RowAddress(s, ix);
				break;
			}
			if (e->args.size() == 2 && !IsConst(ix))
			{
				AddrOf(s, false);
				Emit(OP_PUSH_PRI);
				Expr(ix);
				Emit(OP_POP_ALT);
				Emit(OP_IDXADDR);
				Emit(OP_LOAD_I);
			}
			else
			{
				ElementAddress(e);
				Emit(OP_LOAD_I);
			}
			break;
		}
		case EK_CALL:
			Call(e);
			break;
		case EK_UNARY:
			Expr(e->args[0]);
			if (e->op == "!" && e->args[0]->kind == EK_LOGICAL)						// !(a && b): 0 / 1 con salti, non not
			{
				int lt = NewLabel(), le = NewLabel();
				EmitLabelRef(OP_JZER, lt);
				Emit(OP_ZERO_PRI);
				EmitLabelRef(OP_JUMP, le);
				PlaceLabel(lt);
				Emit(OP_CONST_PRI, 1);
				PlaceLabel(le);
				break;
			}
			Emit(e->op == "-" ? OP_NEG : e->op == "!" ? OP_NOT : OP_INVERT);
			break;
		case EK_BINARY:
			Binary(e);
			break;
		case EK_LOGICAL:
			Logical(e);
			break;
		case EK_ASSIGN:
			Assign(e);
			break;
		case EK_INCDEC:
			IncDec(e);
			break;
		case EK_COND:
		{
			int lf = NewLabel(), le = NewLabel();
			Expr(e->args[0]);
			EmitLabelRef(OP_JZER, lf);
			Expr(e->args[1]);
			EmitLabelRef(OP_JUMP, le);
			PlaceLabel(lf);
			Expr(e->args[2]);
			PlaceLabel(le);
			break;
		}
		}
	}

	void Call (SM_E e)
	{
		if (e->func >= 0 && opKind[e->func] && e->args.size() == 2)
		{
			// Operatore stock chiamato come operatore: operandi in ALT (sinistro) e PRI (destro); i relazionali salvano PRI e lo ripristinano in ALT
			Operands(e->args[0], e->args[1], false);
			Barrier();
			if (opKind[e->func] == 2)
				Emit(OP_PUSH_PRI);
			Emit(OP_PUSH_PRI);
			Emit(OP_PUSH_ALT);
			Emit(OP_PUSH_C, 8);
			INS c;
			c.op = OP_CALL;
			c.func = e->func;
			code.push_back(c);
			if (opKind[e->func] == 2)
				Emit(OP_POP_ALT);
			return;
		}
		int heapCells = 0;
		for (size_t i = e->args.size(); i-- > 0;)
		{
			if (e->func < 0 && i < P.natives[e->native].refs.size() && P.natives[e->native].refs[i])
			{
				RefArgument(e->args[i], heapCells);
				continue;
			}
			Expr(e->args[i]);
			Emit(OP_PUSH_PRI);
		}
		if (e->func >= 0)
		{
			Emit(OP_PUSH_C, (int32_t)e->args.size() * 4);
			INS c;
			c.op = OP_CALL;
			c.func = e->func;
			code.push_back(c);
		}
		else
		{
			NativeCall(e->native, (int)e->args.size());
			if (heapCells)
				Emit(OP_HEAP, -heapCells * 4);
		}
	}

	// Argomento per riferimento: indirizzo della variabile / elemento, altrimenti cella temporanea sull'heap con il valore
	void RefArgument (SM_E a, int &heapCells)
	{
		if (a->kind == EK_VAR && !((SYM*)a->sym)->isArray)
		{
			AddrOf((SYM*)a->sym, false);
			Emit(OP_PUSH_PRI);
			return;
		}
		if (a->kind == EK_INDEX)
		{
			ElementAddress(a);
			Emit(OP_PUSH_PRI);
			return;
		}
		Expr(a);
		Emit(OP_HEAP, 4);
		Emit(OP_STOR_I);
		Emit(OP_PUSH_ALT);
		heapCells++;
	}

	// Operatore binario con gli operandi in ALT (sinistro) e PRI (destro)
	void Operands (SM_E l, SM_E r, bool commutative)
	{
		bool lc = IsConst(l), rc = IsConst(r);
		if (lc)
		{
			Expr(r);
			LoadConst(l->value, true);
		}
		else if (rc && commutative)
		{
			Expr(l);
			LoadConst(r->value, true);
		}
		else
		{
			Expr(l);
			Emit(OP_PUSH_PRI);
			Expr(r);
			Emit(OP_POP_ALT);
		}
	}

	void Binary (SM_E e)
	{
		const string &op = e->op;
		SM_E l = e->args[0], r = e->args[1];
		bool cmp = op == "==" || op == "!=" || op == "<" || op == ">" || op == "<=" || op == ">=";
		bool arith = op == "+" || op == "-" || op == "*" || op == "/";
		bool commutative = op == "+" || op == "*" || op == "&" || op == "|" || op == "^" || op == "==" || op == "!=";
		bool isF = (arith || cmp) && IsFloatTV(l->tv);
		if (IsConst(l) && IsConst(r) && !isF)
		{
			int32_t a = l->value, b = r->value, v = 0;
			if (op == "+") v = a + b; else if (op == "-") v = a - b; else if (op == "*") v = a * b; else if (op == "/") v = b ? a / b : 0;
			else if (op == "%") v = b ? a % b : 0; else if (op == "&") v = a & b; else if (op == "|") v = a | b; else if (op == "^") v = a ^ b;
			else if (op == "<<") v = a << b; else if (op == ">>") v = a >> b;
			else if (op == "==") v = a == b; else if (op == "!=") v = a != b; else if (op == "<") v = a < b; else if (op == ">") v = a > b;
			else if (op == "<=") v = a <= b; else if (op == ">=") v = a >= b;
			LoadConst(v, false);
			return;
		}
		if (isF)
		{
			// Chiamata della nativa float: argomenti (sinistro, destro) = push.pri (destro), push.alt (sinistro)
			const char *fn = arith ? (op == "+" ? "floatadd" : op == "-" ? "floatsub" : op == "*" ? "floatmul" : "floatdiv") : "floatcmp";
			int native = NativeByName(fn, e->line);
			if (callStyle || (IsConst(l) && IsConst(r)))
			{
				Expr(r);
				Emit(OP_PUSH_PRI);
				Expr(l);
				Emit(OP_PUSH_PRI);
			}
			else
			{
				Operands(l, r, op == "+" || op == "*");
				Barrier();
				Emit(OP_PUSH_PRI);
				Emit(OP_PUSH_ALT);
			}
			NativeCall(native, 2);
			if (cmp)
			{
				Emit(OP_MOVE_ALT);
				Emit(OP_ZERO_PRI);
				CompareOp(op);
			}
			return;
		}
		if (cmp && !commutative && IsConst(l) && !IsConst(r))
		{
			Expr(r);
			Emit(OP_PUSH_PRI);
			LoadConst(l->value, false);
			Emit(OP_POP_ALT);
			Emit(OP_XCHG);
			CompareOp(op);
			return;
		}
		Operands(l, r, commutative);
		if (op == "+") Emit(OP_ADD);
		else if (op == "-") Emit(OP_SUB_ALT);
		else if (op == "*") Emit(OP_SMUL);
		else if (op == "/") Emit(OP_SDIV_ALT);
		else if (op == "%") { Emit(OP_SDIV_ALT); Emit(OP_MOVE_PRI); }
		else if (op == "&") Emit(OP_AND);
		else if (op == "|") Emit(OP_OR);
		else if (op == "^") Emit(OP_XOR);
		else if (op == "<<") { Emit(OP_XCHG); Emit(OP_SHL); }
		else if (op == ">>") { Emit(OP_XCHG); Emit(OP_SSHR); }
		else
			CompareOp(op);
	}

	// Confronto con ALT = sinistro e PRI = destro
	void CompareOp (const string &op)
	{
		if (op == "==") Emit(OP_EQ);
		else if (op == "!=") Emit(OP_NEQ);
		else if (op == "<") Emit(OP_SGRTR);
		else if (op == ">") Emit(OP_SLESS);
		else if (op == "<=") Emit(OP_SGEQ);
		else if (op == ">=") Emit(OP_SLEQ);
	}

	void Logical (SM_E e)
	{
		// a || b || c  (catena): ogni operando con jnz a "vero"; a && b: jzer a "falso"; il valore 0 / 1 si materializza
		bool isOr = e->op == "||";
		vector <SM_E> operands;
		function <void (SM_E)> Flatten = [&](SM_E x)
		{
			if (x->kind == EK_LOGICAL && x->op == e->op && (x == e || !x->paren))
			{
				Flatten(x->args[0]);
				Flatten(x->args[1]);
			}
			else
				operands.push_back(x);
		};
		Flatten(e);
		int lt = NewLabel(), le = NewLabel();
		for (SM_E &o : operands)
		{
			Expr(o);
			EmitLabelRef(isOr ? OP_JNZ : OP_JZER, lt);
		}
		if (isOr)
		{
			Emit(OP_ZERO_PRI);
			EmitLabelRef(OP_JUMP, le);
			PlaceLabel(lt);
			Emit(OP_CONST_PRI, 1);
		}
		else
		{
			Emit(OP_CONST_PRI, 1);
			EmitLabelRef(OP_JUMP, le);
			PlaceLabel(lt);
			Emit(OP_ZERO_PRI);
		}
		PlaceLabel(le);
	}

	// Memorizza PRI nella variabile / elemento (il valore resta in PRI)
	// Stesso elemento di array (stesso array, indici costanti uguali o stessa variabile)
	static bool SameElement (SM_E a, SM_E b)
	{
		if (a->kind != EK_INDEX || b->kind != EK_INDEX || a->sym != b->sym || a->args.size() != b->args.size())
			return false;
		for (size_t k = 1; k < a->args.size(); k++)
		{
			SM_E x = a->args[k], y = b->args[k];
			bool same = IsConst(x) ? IsConst(y) && x->value == y->value : x->kind == EK_VAR && y->kind == EK_VAR && x->sym == y->sym;
			if (!same)
				return false;
		}
		return true;
	}

	void Assign (SM_E e)
	{
		SM_E l = e->args[0], r = e->args[1];
		if (e->op != "=")
			Fail(e->line, "compound assignment is not supported");
		SYM *s = (SYM*)l->sym;
		if (l->kind == EK_VAR && (s->isArray))											// Copia di array: const.pri origine; addr.alt destinazione; movs
		{
			SYM *src = (SYM*)r->sym;
			if (r->kind != EK_VAR || !src || !src->isArray)
				Fail(e->line, "array assignment needs an array");
			AddrOf(src, false);
			AddrOf(s, true);
			Emit(OP_MOVS, s->cells * 4);
			return;
		}
		if (l->kind == EK_VAR)
		{
			Expr(r);
			if (s->scope == SYM::GLOBAL)
				Emit(OP_STOR_PRI, s->addr);
			else if (s->isRef)
				Emit(OP_SREF_S_PRI, s->addr);
			else
				Emit(OP_STOR_S_PRI, s->addr);
			return;
		}
		// Elemento: indirizzo, valore, stor.i
		ElementAddress(l);
		Emit(OP_PUSH_PRI);
		if (r->kind == EK_BINARY)												// Elemento op costante (+=, -=, ...): il valore dell'elemento e' l'indirizzo gia' in PRI + load.i
		{
			for (int k = 0; k < 2; k++)
				if (IsConst(r->args[1 - k]) && SameElement(l, r->args[k]))
				{
					Emit(OP_LOAD_I);
					preloaded = r->args[k];
					break;
				}
		}
		Expr(r);
		Emit(OP_POP_ALT);
		Emit(OP_STOR_I);
	}

	void IncDec (SM_E e)
	{
		SM_E l = e->args[0];
		SYM *s = (SYM*)l->sym;
		bool inc = e->op == "++";
		if (l->kind == EK_VAR)
		{
			if (s->scope == SYM::GLOBAL)
				Emit(inc ? OP_INC : OP_DEC, s->addr);
			else
				Emit(inc ? OP_INC_S : OP_DEC_S, s->addr);
			return;
		}
		ElementAddress(l);
		Emit(inc ? OP_INC_I : OP_DEC_I);
	}

	// ---- Istruzioni
	bool Terminates (SM_S s)
	{
		if (!s)
			return false;
		if (s->kind == SK_RETURN)
			return true;
		if (s->kind == SK_BLOCK && !s->list.empty())
			return Terminates(s->list.back());
		return false;
	}

	void Stmt (SM_S s)
	{
		if (!s)
			return;
		switch (s->kind)
		{
		case SK_EMPTY:
			break;
		case SK_BLOCK:
		{
			int base = frame;
			for (size_t k = 0; k < s->list.size(); k++)
			{
				SM_S &c = s->list[k];
				skipFill = false;
				if (c->kind == SK_DECL && c->decls.size() == 1 && !c->decls[0].dims.empty() && !c->decls[0].hasInit && k + 1 < s->list.size())
				{
					SM_S &n = s->list[k + 1];
					skipFill = n->kind == SK_EXPR && n->expr->kind == EK_ASSIGN && n->expr->op == "=" && n->expr->args[0]->kind == EK_VAR && n->expr->args[0]->name == c->decls[0].name
						&& n->expr->args[1]->kind == EK_VAR && ((SYM*)n->expr->args[1]->sym)->isArray;
				}
				Stmt(c);
			}
			skipFill = false;
			if (frame > base)
			{
				if (!Terminates(s))
				{
					Barrier();
					Emit(OP_STACK, frame - base);
				}
				frame = base;
			}
			break;
		}
		case SK_DECL:
			for (SM_DECL &d : s->decls)
				Decl(d);
			break;
		case SK_EXPR:
			Barrier();
			Expr(s->expr);
			Barrier();
			break;
		case SK_IF:
		{
			int l1 = NewLabel();
			Barrier();
			Expr(s->expr);
			EmitLabelRef(OP_JZER, l1);
			Barrier();
			Stmt(s->a);
			if (s->b)
			{
				int l2 = NewLabel();
				EmitLabelRef(OP_JUMP, l2);
				PlaceLabel(l1);
				Stmt(s->b);
				PlaceLabel(l2);
			}
			else
				PlaceLabel(l1);
			break;
		}
		case SK_WHILE:
		{
			int l0 = NewLabel(), l1 = NewLabel();
			PlaceLabel(l0);
			if (!(IsConst(s->expr) && s->expr->value))						// while (true): nessun test
			{
				Expr(s->expr);
				EmitLabelRef(OP_JZER, l1);
			}
			breakLabels.push_back(l1);
			Stmt(s->a);
			breakLabels.pop_back();
			EmitLabelRef(OP_JUMP, l0);
			PlaceLabel(l1);
			break;
		}
		case SK_DO:
		{
			int l0 = NewLabel(), l1 = NewLabel();
			PlaceLabel(l0);
			breakLabels.push_back(l1);
			Stmt(s->a);
			breakLabels.pop_back();
			Barrier();
			Expr(s->expr);
			EmitLabelRef(OP_JZER, l1);
			EmitLabelRef(OP_JUMP, l0);
			PlaceLabel(l1);
			break;
		}
		case SK_FOR:
		{
			int base = frame;
			int lTest = NewLabel(), lIncr = NewLabel(), lExit = NewLabel();
			Stmt(s->b);
			Barrier();
			if (s->incr)
				EmitLabelRef(OP_JUMP, lTest);
			PlaceLabel(lIncr);
			if (s->incr)
			{
				Barrier();
				Expr(s->incr);
				Barrier();
			}
			PlaceLabel(lTest);
			if (s->expr)
			{
				Expr(s->expr);
				EmitLabelRef(OP_JZER, lExit);
			}
			breakLabels.push_back(lExit);
			Stmt(s->a);
			breakLabels.pop_back();
			EmitLabelRef(OP_JUMP, lIncr);
			PlaceLabel(lExit);
			if (frame > base)
			{
				Barrier();
				Emit(OP_STACK, frame - base);
				frame = base;
			}
			break;
		}
		case SK_SWITCH:
		{
			int lEnd = NewLabel(), lTable = NewLabel();
			Barrier();
			Expr(s->expr);
			EmitLabelRef(OP_SWITCH, lTable);
			vector <int> labels;
			int lDefault = -1;
			breakLabels.push_back(lEnd);
			for (SM_CASE &cs : s->cases)
			{
				int l = NewLabel();
				labels.push_back(l);
				if (cs.isDefault)
					lDefault = l;
				PlaceLabel(l);
				Stmt(cs.body);
				EmitLabelRef(OP_JUMP, lEnd);
			}
			breakLabels.pop_back();
			PlaceLabel(lTable);
			INS t;
			t.op = OP_CASETBL;
			t.defLabel = lDefault >= 0 ? lDefault : lEnd;
			vector <pair <int32_t, int>> entries;
			for (size_t k = 0; k < s->cases.size(); k++)
				for (SM_E &v : s->cases[k].values)
				{
					if (!IsConst(v))
						Fail(v->line, "case value must be constant");
					entries.push_back(make_pair(v->value, labels[k]));
				}
			stable_sort(entries.begin(), entries.end(), [](const pair <int32_t, int> &a, const pair <int32_t, int> &b) { return a.first < b.first; });
			for (const auto &en : entries)
			{
				t.table.push_back(en.first);
				t.table.push_back(en.second);
			}
			code.push_back(t);
			PlaceLabel(lEnd);
			break;
		}
		case SK_RETURN:
			Barrier();
			if (s->expr)
				Expr(s->expr);
			else
				Emit(OP_ZERO_PRI);
			if (frame)
				Emit(OP_STACK, frame);
			Emit(OP_RETN);
			break;
		case SK_BREAK:
			if (breakLabels.empty())
				Fail(s->line, "break outside a loop or switch");
			EmitLabelRef(OP_JUMP, breakLabels.back());
			break;
		default:
			Fail(s->line, "statement not supported yet");
		}
	}

	void Decl (SM_DECL &d)
	{
		SYM *s = (SYM*)d.sym;
		Barrier();
		if (s->isArray)
		{
			s->addr = -(frame + s->cells * 4);
			frame += s->cells * 4;
			Emit(OP_STACK, -s->cells * 4);
			if (!skipFill)
			{
				Emit(OP_ZERO_PRI);
				Emit(OP_ADDR_ALT, s->addr);
				Emit(OP_FILL, s->cells * 4);
			}
		}
		else
		{
			frame += 4;
			s->addr = -frame;
			Emit(OP_STACK, -4);
			if (d.scalar)
			{
				Barrier();
				Expr(d.scalar);
			}
			else
			{
				Emit(OP_ZERO_PRI);
				Barrier();
			}
			Emit(OP_STOR_S_PRI, s->addr);
		}
		Barrier();
	}

	void Function (SM_FUNC &f, int index)
	{
		frame = 0;
		breakLabels.clear();
		Barrier();
		INS fl;
		fl.op = P_LABEL;
		fl.a = -1 - index;													// Etichetta della funzione: numero negativo
		code.push_back(fl);
		Emit(OP_PROC);
		callStyle = opKind[index] != 0;
		Stmt(f.body);
		callStyle = false;
		if (!Terminates(f.body))
		{
			Barrier();
			Emit(OP_ZERO_PRI);
			Emit(OP_RETN);
		}
	}

	// ---- Peephole
	static bool IsPriLoad (const INS &i)
	{
		return i.label < 0 && i.func < 0 && (i.op == OP_CONST_PRI || i.op == OP_ZERO_PRI || i.op == OP_LOAD_S_PRI || i.op == OP_LOAD_PRI || i.op == OP_ADDR_PRI);
	}

	static int ToAlt (int op)
	{
		switch (op)
		{
		case OP_CONST_PRI: return OP_CONST_ALT;
		case OP_ZERO_PRI: return OP_ZERO_ALT;
		case OP_LOAD_S_PRI: return OP_LOAD_S_ALT;
		case OP_LOAD_PRI: return OP_LOAD_ALT;
		case OP_ADDR_PRI: return OP_ADDR_ALT;
		}
		return op;
	}

	static bool Real (const INS &i) { return i.op < P_LABEL; }

	void Peephole ()
	{
		bool changed = true;
		while (changed)
		{
			changed = false;
			for (size_t i = 0; i < code.size(); i++)
			{
				INS &a = code[i];
				if (!Real(a))
					continue;
				INS *b = i + 1 < code.size() && Real(code[i + 1]) ? &code[i + 1] : nullptr;
				INS *c = b && i + 2 < code.size() && Real(code[i + 2]) ? &code[i + 2] : nullptr;
				INS *d = c && i + 3 < code.size() && Real(code[i + 3]) ? &code[i + 3] : nullptr;
				// X.pri; push.pri; load.s.pri / load.pri; pop.alt -> X.alt; load.s.pri
				if (d && IsPriLoad(a) && b->op == OP_PUSH_PRI && IsPriLoad(*c) && c->op != OP_ZERO_PRI && c->op != OP_ADDR_PRI && d->op == OP_POP_ALT)
				{
					a.op = ToAlt(a.op);
					code.erase(code.begin() + i + 3);
					code.erase(code.begin() + i + 1);
					changed = true;
					break;
				}
				// X.alt; Y.pri; idxaddr; load.i -> X.alt; Y.pri; lidx (base gia' in ALT per la fusione push/pop)
				if (d && (a.op == OP_ADDR_ALT || a.op == OP_CONST_ALT || a.op == OP_LOAD_S_ALT || a.op == OP_LOAD_ALT) && IsPriLoad(*b) && c->op == OP_IDXADDR && d->op == OP_LOAD_I)
				{
					c->op = OP_LIDX;
					code.erase(code.begin() + i + 3);
					changed = true;
					break;
				}
				// push.pri; Y.pri; pop.alt -> move.alt; Y.pri
				if (c && a.op == OP_PUSH_PRI && IsPriLoad(*b) && c->op == OP_POP_ALT)
				{
					a.op = OP_MOVE_ALT;
					code.erase(code.begin() + i + 2);
					changed = true;
					break;
				}
				if (b && a.op == OP_ZERO_PRI && b->op == OP_PUSH_PRI) { a.op = OP_PUSH_C; a.a = 0; code.erase(code.begin() + i + 1); changed = true; break; }
				if (b && a.op == OP_CONST_PRI && b->op == OP_PUSH_PRI) { a.op = OP_PUSH_C; code.erase(code.begin() + i + 1); changed = true; break; }
				if (b && a.op == OP_LOAD_S_PRI && b->op == OP_PUSH_PRI) { a.op = OP_PUSH_S; code.erase(code.begin() + i + 1); changed = true; break; }
				if (b && a.op == OP_LOAD_PRI && b->op == OP_PUSH_PRI) { a.op = OP_PUSH; code.erase(code.begin() + i + 1); changed = true; break; }
				if (b && a.op == OP_ADDR_PRI && b->op == OP_PUSH_PRI) { a.op = OP_PUSHADDR; code.erase(code.begin() + i + 1); changed = true; break; }
				if (b && a.op == OP_ZERO_PRI && b->op == OP_STOR_S_PRI) { a.op = OP_ZERO_S; a.a = b->a; code.erase(code.begin() + i + 1); changed = true; break; }
				if (b && a.op == OP_ZERO_PRI && b->op == OP_STOR_PRI) { a.op = OP_ZERO; a.a = b->a; code.erase(code.begin() + i + 1); changed = true; break; }
				if (b && a.op == OP_CONST_ALT && b->op == OP_EQ) { a.op = OP_EQ_C_PRI; code.erase(code.begin() + i + 1); changed = true; break; }
				if (b && a.op == OP_CONST_ALT && b->op == OP_ADD) { a.op = OP_ADD_C; code.erase(code.begin() + i + 1); changed = true; break; }
				if (b && a.op == OP_CONST_ALT && b->op == OP_SMUL) { a.op = OP_SMUL_C; code.erase(code.begin() + i + 1); changed = true; break; }
				if (b && a.op == OP_ADDR_PRI && b->op == OP_LOAD_I) { a.op = OP_LOAD_S_PRI; code.erase(code.begin() + i + 1); changed = true; break; }
				if (b && a.op == OP_CONST_PRI && b->op == OP_LOAD_I) { a.op = OP_LOAD_PRI; code.erase(code.begin() + i + 1); changed = true; break; }
				if (b && (b->op == OP_JZER || ((a.op == OP_EQ || a.op == OP_NEQ) && b->op == OP_JNZ)) && b->label >= 0)	// eq / neq si fondono anche con jnz, i confronti con ordine solo con jzer
				{
					int fused = 0;
					bool z = b->op == OP_JZER;
					switch (a.op)
					{
					case OP_EQ: fused = z ? OP_JNEQ : OP_JEQ; break;
					case OP_NEQ: fused = z ? OP_JEQ : OP_JNEQ; break;
					case OP_SLESS: fused = z ? OP_JSGEQ : OP_JSLESS; break;
					case OP_SLEQ: fused = z ? OP_JSGRTR : OP_JSLEQ; break;
					case OP_SGRTR: fused = z ? OP_JSLEQ : OP_JSGRTR; break;
					case OP_SGEQ: fused = z ? OP_JSLESS : OP_JSGEQ; break;
					}
					if (fused)
					{
						b->op = fused;
						code.erase(code.begin() + i);
						changed = true;
						break;
					}
				}
			}
		}
	}

	// ---- Assemblaggio
	static int Params (const INS &i)
	{
		if (i.op >= P_LABEL)
			return -1;
		if (i.op == OP_CASETBL)
			return 2 + (int)i.table.size();
		return AMX_Opcodes[i.op].nParams;
	}

	bool Assemble (vector <char> &out, string &error)
	{
		// Indirizzi
		vector <uint32_t> funcAddr(P.funcs.size(), 0);
		labelAddr.assign(labelCount, 0);
		uint32_t pc = 8;												// halt 0
		for (INS &i : code)
		{
			if (i.op == P_LABEL)
			{
				if (i.a < 0)
					funcAddr[-1 - i.a] = pc;
				else
					labelAddr[i.a] = pc;
			}
			else if (i.op < P_LABEL)
				pc += 4 + 4 * Params(i);
		}
		while (pc % 16)
			pc += 4;
		vector <int32_t> cells;
		cells.push_back(OP_HALT);
		cells.push_back(0);
		for (INS &i : code)
		{
			if (i.op >= P_LABEL)
				continue;
			cells.push_back(i.op);
			if (i.op == OP_CASETBL)
			{
				cells.push_back((int32_t)(i.table.size() / 2));
				cells.push_back((int32_t)labelAddr[i.defLabel]);
				for (size_t k = 0; k < i.table.size(); k += 2)
				{
					cells.push_back(i.table[k]);
					cells.push_back((int32_t)labelAddr[i.table[k + 1]]);
				}
			}
			else if (Params(i) == 1)
				cells.push_back(i.label >= 0 ? (int32_t)labelAddr[i.label] : i.func >= 0 ? (int32_t)funcAddr[i.func] : i.a);
			else if (Params(i) == 2)
			{
				cells.push_back(i.a);
				cells.push_back(0);
			}
		}
		while (cells.size() * 4 % 16)
			cells.push_back(OP_NOP);
		for (size_t f = 0; f < P.funcs.size(); f++)
			P.funcs[f].address = funcAddr[f];
		uint32_t codeBytes = (uint32_t)cells.size() * 4;
		for (int32_t d : data)
			cells.push_back(d);
		uint32_t dataBytes = (uint32_t)data.size() * 4;

		// Tabelle
		vector <pair <string, uint32_t>> publics;
		for (size_t f = 0; f < P.funcs.size(); f++)
			if (P.funcs[f].isPublic)
				publics.push_back(make_pair(P.funcs[f].name, funcAddr[f]));
		sort(publics.begin(), publics.end(), [](const pair <string, uint32_t> &a, const pair <string, uint32_t> &b) { return a.first < b.first; });

		AMX_HEADER h = {};
		h.magic = 0xF1E0;
		h.file_version = 6;
		h.amx_version = 6;
		h.defsize = 64;
		h.cip = -1;
		h.publics = (int32_t)sizeof(AMX_HEADER);
		h.natives = h.publics + 64 * (int32_t)publics.size();
		h.libraries = h.natives + 64 * (int32_t)nativeTable.size();
		h.pubvars = h.libraries;
		h.tags = h.libraries;
		h.cod = h.libraries;
		h.dat = h.cod + (int32_t)codeBytes;
		h.hea = h.dat + (int32_t)dataBytes;
		h.stp = h.hea + 2048;

		vector <char> body;
		bool useCompact = compact;
		if (useCompact)
		{
			for (int32_t v : cells)
			{
				unsigned char t[5];
				int n = 1;
				// Numero minimo di gruppi da 7 bit con il segno nel bit 0x40 del primo
				for (; n < 5; n++)
				{
					int64_t lo = -((int64_t)1 << (7 * n - 1)), hi = ((int64_t)1 << (7 * n - 1)) - 1;
					if (v >= lo && v <= hi)
						break;
				}
				for (int k = 0; k < n; k++)
					t[k] = (unsigned char)(((uint32_t)v >> (7 * (n - 1 - k))) & 0x7F) | (k < n - 1 ? 0x80 : 0);
				body.insert(body.end(), t, t + n);
			}
			// Il caricatore del gioco espande la codifica compatta sul posto (la sposta in fondo alla memoria dell'immagine espansa): se
			// occupa piu' dell'immagine espansa (dati con molti float a 32 bit, es. le tracce delle camere) sovrascrive l'intestazione e lo
			// script non funziona. In quel caso si scrive l'immagine non compatta, come fanno gli originali (flags 0, size = hea)
			if (body.size() >= cells.size() * 4)
				useCompact = false;
		}
		if (!useCompact)
		{
			body.clear();
			for (int32_t v : cells)
				body.insert(body.end(), (char*)&v, (char*)&v + 4);
		}
		h.flags = useCompact ? 4 : 0;
		h.size = h.cod + (int32_t)body.size();

		out.assign((size_t)h.size, 0);
		memcpy(out.data(), &h, sizeof(h));
		auto Entry = [&](size_t at, uint32_t address, const string &name)
		{
			memcpy(&out[at], &address, 4);
			strncpy(&out[at + 4], name.c_str(), 59);
		};
		size_t at = (size_t)h.publics;
		for (const auto &p : publics)
		{
			Entry(at, p.second, p.first);
			at += 64;
		}
		for (const SM_NATIVE &n : nativeTable)
		{
			Entry(at, 0, n.name);
			at += 64;
		}
		memcpy(&out[h.cod], body.data(), body.size());
		return true;
	}

	bool compact = true;

	bool Run (vector <char> &out, string &error)
	{
		InferAll();
		nativeOut.assign(P.natives.size(), -1);
		LayoutGlobals();
		for (size_t f = 0; f < P.funcs.size(); f++)
			Function(P.funcs[f], (int)f);
		Peephole();
		return Assemble(out, error);
	}
};

}		// namespace


bool SMALL_Compile (SM_PROGRAM &program, vector <char> &amx, string &error)
{
	try
	{
		COMPILER c(program);
		return c.Run(amx, error);
	}
	catch (const SM_ERROR &e)
	{
		error = e.text;
		return false;
	}
}
