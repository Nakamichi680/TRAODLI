#include "stdafx.h"
#include "TRAOD/SCX/SMALL_Compiler.h"


/*------------------------------------------------------------------------------------------------------------------
Lexer e parser del dialetto .p di AMX_Decompile: sintassi Small / Pawn con le sole costruzioni che il decompilatore scrive.
Precedenza degli operatori come in C (Small): ?:, ||, &&, |, ^, &, == !=, < <= > >=, << >>, + -, * / %, unari ! ~ - ++ --.
------------------------------------------------------------------------------------------------------------------*/


namespace {

struct SM_ERROR { string text; };

enum TOK { T_EOF, T_IDENT, T_INT, T_FLOAT, T_STRING, T_PUNCT };

struct TOKEN {
	TOK type = T_EOF;
	string text;										// Identificatore / simbolo / stringa (senza escape)
	int32_t value = 0;									// INT: valore; FLOAT: bit
	bool packed = false;
	int line = 0;
};


vector <TOKEN> Lex (const string &s)
{
	vector <TOKEN> out;
	char ctrl = '^';											// #pragma ctrlchar '^' cambia l'escape delle stringhe
	size_t i = 0;
	int line = 1;
	auto Error = [&](const string &m) { SM_ERROR e; e.text = "line " + to_string(line) + ": " + m; throw e; };
	while (i < s.size())
	{
		char c = s[i];
		if (c == '\n')
		{
			line++;
			i++;
		}
		else if (isspace((unsigned char)c))
			i++;
		else if (c == '/' && i + 1 < s.size() && s[i + 1] == '/')
		{
			while (i < s.size() && s[i] != '\n')
				i++;
		}
		else if (c == '/' && i + 1 < s.size() && s[i + 1] == '*')
		{
			i += 2;
			while (i + 1 < s.size() && !(s[i] == '*' && s[i + 1] == '/'))
			{
				line += s[i] == '\n';
				i++;
			}
			i += 2;
		}
		else if (c == '#')																// Direttive: solo #pragma ctrlchar '^'
		{
			size_t e = s.find('\n', i);
			string l = s.substr(i, e == string::npos ? string::npos : e - i);
			size_t q = l.find("ctrlchar");
			if (q != string::npos)
			{
				size_t a = l.find('\'', q), b = a == string::npos ? a : l.find('\'', a + 1);
				if (a != string::npos && b == a + 2)
					ctrl = l[a + 1];
			}
			i = e == string::npos ? s.size() : e;
		}
		else if (isalpha((unsigned char)c) || c == '_')
		{
			size_t a = i;
			while (i < s.size() && (isalnum((unsigned char)s[i]) || s[i] == '_'))
				i++;
			TOKEN t;
			t.type = T_IDENT;
			t.text = s.substr(a, i - a);
			t.line = line;
			out.push_back(t);
		}
		else if (isdigit((unsigned char)c))
		{
			TOKEN t;
			t.line = line;
			size_t a = i;
			if (c == '0' && i + 1 < s.size() && (s[i + 1] == 'x' || s[i + 1] == 'X'))
			{
				i += 2;
				while (i < s.size() && isxdigit((unsigned char)s[i]))
					i++;
				t.type = T_INT;
				t.value = (int32_t)strtoul(s.substr(a + 2, i - a - 2).c_str(), nullptr, 16);
			}
			else
			{
				while (i < s.size() && isdigit((unsigned char)s[i]))
					i++;
				bool isFloat = false;
				if (i + 1 < s.size() && s[i] == '.' && isdigit((unsigned char)s[i + 1]))
				{
					isFloat = true;
					i++;
					while (i < s.size() && isdigit((unsigned char)s[i]))
						i++;
				}
				if (i < s.size() && (s[i] == 'e' || s[i] == 'E') && i + 1 < s.size() && (isdigit((unsigned char)s[i + 1]) || ((s[i + 1] == '-' || s[i + 1] == '+') && i + 2 < s.size() && isdigit((unsigned char)s[i + 2]))))
				{
					isFloat = true;
					i += 2;
					while (i < s.size() && isdigit((unsigned char)s[i]))
						i++;
				}
				string num = s.substr(a, i - a);
				if (isFloat)
				{
					float f = strtof(num.c_str(), nullptr);
					t.type = T_FLOAT;
					memcpy(&t.value, &f, 4);
				}
				else
				{
					t.type = T_INT;
					t.value = (int32_t)strtoul(num.c_str(), nullptr, 10);
				}
			}
			out.push_back(t);
		}
		else if (c == '"' || (c == '!' && i + 1 < s.size() && s[i + 1] == '"'))
		{
			TOKEN t;
			t.type = T_STRING;
			t.line = line;
			t.packed = c == '!';
			i += t.packed ? 2 : 1;
			while (i < s.size() && s[i] != '"')
			{
				char ch = s[i++];
				if (ch == ctrl && i < s.size())
				{
					char e = s[i++];
					switch (e)
					{
					case 'a': ch = 7; break;
					case 'b': ch = 8; break;
					case 'e': ch = 27; break;
					case 'f': ch = 12; break;
					case 'n': ch = 10; break;
					case 'r': ch = 13; break;
					case 't': ch = 9; break;
					case 'v': ch = 11; break;
					case 'x':
					{
						int v = 0;
						while (i < s.size() && isxdigit((unsigned char)s[i]))
							v = v * 16 + (isdigit((unsigned char)s[i]) ? s[i] - '0' : (tolower(s[i]) - 'a' + 10)), i++;
						if (i < s.size() && s[i] == ';')
							i++;
						ch = (char)v;
						break;
					}
					default:
						if (isdigit((unsigned char)e))
						{
							int v = e - '0';
							while (i < s.size() && isdigit((unsigned char)s[i]))
								v = v * 10 + (s[i++] - '0');
							if (i < s.size() && s[i] == ';')
								i++;
							ch = (char)v;
						}
						else
							ch = e;											// ^" ^' ^^ ^;
					}
				}
				else if (ch == '\n')
					line++;
				t.text += ch;
			}
			if (i >= s.size())
				Error("unterminated string");
			i++;
			out.push_back(t);
		}
		else
		{
			static const char *ops[] = {"<<=", ">>=", "++", "--", "==", "!=", "<=", ">=", "&&", "||", "<<", ">>", "+=", "-=", "*=", "/=", "%=", "&=", "|=", "^=", nullptr};
			TOKEN t;
			t.type = T_PUNCT;
			t.line = line;
			bool found = false;
			for (int k = 0; ops[k] && !found; k++)
				if (s.compare(i, strlen(ops[k]), ops[k]) == 0)
				{
					t.text = ops[k];
					i += strlen(ops[k]);
					found = true;
				}
			if (!found)
			{
				if (!strchr("(){}[];,:?=+-*/%&|^~!<>@", c))
					Error(string("unexpected character '") + c + "'");
				t.text = string(1, c);
				i++;
			}
			out.push_back(t);
		}
	}
	TOKEN eof;
	eof.line = line;
	out.push_back(eof);
	return out;
}


class PARSER {
public:
	vector <TOKEN> t;
	size_t p = 0;
	SM_PROGRAM &prog;
	map <string, int32_t> consts;

	PARSER (vector <TOKEN> tokens, SM_PROGRAM &program) : t(move(tokens)), prog(program)
	{
		consts["true"] = 1;
		consts["false"] = 0;
	}

	[[noreturn]] void Fail (const string &m)
	{
		SM_ERROR e;
		e.text = "line " + to_string(t[p].line) + ": " + m + (t[p].type == T_EOF ? " (end of file)" : " near '" + t[p].text + "'");
		throw e;
	}
	const TOKEN &Cur () const { return t[p]; }
	bool Is (const char *s) const { return (t[p].type == T_PUNCT || t[p].type == T_IDENT) && t[p].text == s; }
	bool IsAt (size_t k, const char *s) const { return p + k < t.size() && (t[p + k].type == T_PUNCT || t[p + k].type == T_IDENT) && t[p + k].text == s; }
	bool Accept (const char *s)
	{
		if (!Is(s))
			return false;
		p++;
		return true;
	}
	void Expect (const char *s)
	{
		if (!Accept(s))
			Fail(string("expected '") + s + "'");
	}
	string Ident ()
	{
		if (Cur().type != T_IDENT)
			Fail("identifier expected");
		return t[p++].text;
	}

	// ---- Espressioni
	SM_E Make (SM_EKIND k, int line)
	{
		SM_E e = make_shared <SM_EXPR> ();
		e->kind = k;
		e->line = line;
		return e;
	}

	SM_E Primary ()
	{
		const TOKEN &tk = Cur();
		int line = tk.line;
		if (tk.type == T_INT || tk.type == T_FLOAT)
		{
			SM_E e = Make(tk.type == T_INT ? EK_INT : EK_FLOAT, line);
			e->value = tk.value;
			p++;
			return e;
		}
		if (tk.type == T_STRING)
		{
			SM_E e = Make(EK_STR, line);
			e->text = tk.text;
			e->packed = tk.packed;
			p++;
			return e;
		}
		if (Accept("("))
		{
			SM_E e = Expression();
			Expect(")");
			e->paren = true;
			return e;
		}
		if (tk.type == T_IDENT)
		{
			string name = tk.text;
			p++;
			if (Is(":") && name == "Float")										// Float:valore (tag)
			{
				p++;
				return Unary();
			}
			if (Accept("("))
			{
				SM_E e = Make(EK_CALL, line);
				e->name = name;
				if (!Accept(")"))
				{
					do
						e->args.push_back(Assignment());
					while (Accept(","));
					Expect(")");
				}
				return e;
			}
			auto c = consts.find(name);
			if (c != consts.end())
			{
				SM_E e = Make(EK_INT, line);
				e->value = c->second;
				e->name = name;													// Costante con nome (per i messaggi)
				return e;
			}
			SM_E e = Make(EK_VAR, line);
			e->name = name;
			if (Is("["))
			{
				SM_E ix = Make(EK_INDEX, line);
				ix->args.push_back(e);
				while (Accept("["))
				{
					ix->args.push_back(Expression());
					Expect("]");
				}
				return ix;
			}
			return e;
		}
		Fail("expression expected");
	}

	SM_E Postfix ()
	{
		SM_E e = Primary();
		if (Is("++") || Is("--"))
		{
			SM_E x = Make(EK_INCDEC, Cur().line);
			x->op = t[p++].text;
			x->prefix = false;
			x->args.push_back(e);
			return x;
		}
		return e;
	}

	SM_E Unary ()
	{
		int line = Cur().line;
		if (Is("-") || Is("!") || Is("~"))
		{
			string op = t[p++].text;
			SM_E a = Unary();
			if (op == "-" && a->kind == EK_INT)								// -5: costante
			{
				a->value = -a->value;
				a->name.clear();
				return a;
			}
			if (op == "-" && a->kind == EK_FLOAT)
			{
				a->value ^= (int32_t)0x80000000;
				return a;
			}
			SM_E e = Make(EK_UNARY, line);
			e->op = op;
			e->args.push_back(a);
			return e;
		}
		if (Is("++") || Is("--"))
		{
			SM_E e = Make(EK_INCDEC, line);
			e->op = t[p++].text;
			e->prefix = true;
			e->args.push_back(Unary());
			return e;
		}
		return Postfix();
	}

	static int Prec (const string &op)
	{
		static const map <string, int> table = {{"||", 1}, {"&&", 2}, {"|", 3}, {"^", 4}, {"&", 5}, {"==", 6}, {"!=", 6}, {"<", 7}, {"<=", 7}, {">", 7}, {">=", 7},
			{"<<", 8}, {">>", 8}, {"+", 9}, {"-", 9}, {"*", 10}, {"/", 10}, {"%", 10}};
		auto it = table.find(op);
		return it == table.end() ? 0 : it->second;
	}

	SM_E Binary (int minPrec)
	{
		SM_E left = Unary();
		for (;;)
		{
			if (Cur().type != T_PUNCT)
				break;
			string op = Cur().text;
			int prec = Prec(op);
			if (!prec || prec < minPrec)
				break;
			int line = Cur().line;
			p++;
			SM_E right = Binary(prec + 1);
			SM_E e = Make(op == "&&" || op == "||" ? EK_LOGICAL : EK_BINARY, line);
			e->op = op;
			e->args = {left, right};
			left = e;
		}
		return left;
	}

	SM_E Conditional ()
	{
		SM_E c = Binary(1);
		if (Is("?"))
		{
			int line = Cur().line;
			p++;
			SM_E a = Assignment();
			Expect(":");
			SM_E b = Conditional();
			SM_E e = Make(EK_COND, line);
			e->args = {c, a, b};
			return e;
		}
		return c;
	}

	SM_E Assignment ()
	{
		SM_E l = Conditional();
		if (Cur().type == T_PUNCT && (Cur().text == "=" || Cur().text == "+=" || Cur().text == "-=" || Cur().text == "*=" || Cur().text == "/=" || Cur().text == "%=" ||
			Cur().text == "&=" || Cur().text == "|=" || Cur().text == "^=" || Cur().text == "<<=" || Cur().text == ">>="))
		{
			SM_E e = Make(EK_ASSIGN, Cur().line);
			e->op = t[p++].text;
			e->args = {l, Assignment()};
			return e;
		}
		return l;
	}

	SM_E Expression () { return Assignment(); }

	// ---- Dichiarazioni
	// Valore di una cella di un inizializzatore: costante, float o numero negativo
	SM_E InitValue ()
	{
		return Conditional();
	}

	bool ParseDeclarator (SM_DECL &d)
	{
		d.line = Cur().line;
		if (Is("Float") && IsAt(1, ":"))
		{
			p += 2;
			d.isFloat = true;
		}
		d.name = Ident();
		if (Accept("@"))									// Indirizzo fisso dei dati: new nome @0x0008
		{
			if (Cur().type != T_INT)
				Fail("address expected after @");
			d.address = t[p++].value;
		}
		while (Accept("["))
		{
			if (Cur().type == T_INT)
			{
				d.dims.push_back(t[p++].value);
			}
			else if (Cur().type == T_IDENT && consts.count(Cur().text))
				d.dims.push_back(consts[t[p++].text]);
			else if (Is("]") && d.dims.empty())
				d.dims.push_back(0);							// Dimensione dall'inizializzatore
			else
				Fail("array size expected");
			Expect("]");
		}
		if (Accept("="))
		{
			d.hasInit = true;
			if (Is("{"))
			{
				p++;
				if (d.dims.size() == 2)
				{
					while (Is("{"))
					{
						p++;
						int n = 0;
						do
						{
							if (Is("}"))
								break;
							d.init.push_back(InitValue());
							n++;
						}
						while (Accept(","));
						Expect("}");
						d.rowLengths.push_back(n);
						if (!Accept(","))
							break;
					}
					Expect("}");
				}
				else
				{
					do
					{
						if (Is("}"))
							break;
						d.init.push_back(InitValue());
					}
					while (Accept(","));
					Expect("}");
				}
			}
			else
				d.scalar = Assignment();
		}
		if (d.dims.size() == 1 && d.dims[0] == 0)
		{
			if (d.scalar && d.scalar->kind == EK_STR)				// new x[] = !"...": le celle della stringa (packed: 4 caratteri per cella, primo carattere nel byte alto, piu' la cella terminatrice)
			{
				const string &s = d.scalar->text;
				size_t n = d.scalar->packed ? s.size() / 4 + 1 : s.size() + 1;
				for (size_t c = 0; c < n; c++)
				{
					uint32_t cell = 0;
					if (d.scalar->packed)
						for (int k = 0; k < 4; k++)
						{
							size_t i = c * 4 + k;
							cell = (cell << 8) | (i < s.size() ? (unsigned char)s[i] : 0);
						}
					else
						cell = c < s.size() ? (unsigned char)s[c] : 0;
					SM_E v = Make(EK_INT, d.scalar->line);
					v->value = (int32_t)cell;
					d.init.push_back(v);
				}
				d.scalar = nullptr;
			}
			d.dims[0] = (int)d.init.size();
		}
		return true;
	}

	// ---- Istruzioni
	SM_S MakeS (SM_SKIND k)
	{
		SM_S s = make_shared <SM_STMT> ();
		s->kind = k;
		s->line = Cur().line;
		return s;
	}

	SM_S Block ()
	{
		SM_S b = MakeS(SK_BLOCK);
		Expect("{");
		while (!Is("}"))
		{
			if (Cur().type == T_EOF)
				Fail("'}' expected");
			b->list.push_back(Statement());
		}
		Expect("}");
		// Variabile dichiarata subito prima di un for senza inizializzazione e usata nel suo test / incremento: e' la variabile del for
		// (for (new i = 0; ...)): il decompilatore la scrive prima del ciclo, il compilatore la libera alla fine del ciclo
		for (size_t k = 0; k + 1 < b->list.size(); k++)
		{
			SM_S &d = b->list[k], &f = b->list[k + 1];
			if (d->kind != SK_DECL || d->decls.size() != 1 || !d->decls[0].dims.empty() || f->kind != SK_FOR || f->b)
				continue;
			string name = d->decls[0].name;
			function <bool (SM_E)> Uses = [&](SM_E e)
			{
				if (!e)
					return false;
				if (e->kind == EK_VAR && e->name == name)
					return true;
				for (SM_E &a : e->args)
					if (Uses(a))
						return true;
				return false;
			};
			if (Uses(f->expr) || Uses(f->incr))
			{
				f->b = d;
				b->list.erase(b->list.begin() + k);
				k--;
			}
		}
		return b;
	}

	SM_S Statement ()
	{
		if (Is("{"))
			return Block();
		if (Accept(";"))
			return MakeS(SK_EMPTY);
		if (Is("new"))
		{
			SM_S s = MakeS(SK_DECL);
			p++;
			do
			{
				SM_DECL d;
				ParseDeclarator(d);
				s->decls.push_back(d);
			}
			while (Accept(","));
			Expect(";");
			return s;
		}
		if (Accept("if"))
		{
			SM_S s = MakeS(SK_IF);
			Expect("(");
			s->expr = Expression();
			Expect(")");
			s->a = Statement();
			if (Accept("else"))
				s->b = Statement();
			return s;
		}
		if (Accept("while"))
		{
			SM_S s = MakeS(SK_WHILE);
			Expect("(");
			s->expr = Expression();
			Expect(")");
			s->a = Statement();
			return s;
		}
		if (Accept("do"))
		{
			SM_S s = MakeS(SK_DO);
			s->a = Statement();
			Expect("while");
			Expect("(");
			s->expr = Expression();
			Expect(")");
			Expect(";");
			return s;
		}
		if (Accept("for"))
		{
			SM_S s = MakeS(SK_FOR);
			Expect("(");
			if (!Is(";"))
			{
				if (Is("new"))
				{
					s->b = make_shared <SM_STMT> ();
					s->b->kind = SK_DECL;
					p++;
					do
					{
						SM_DECL d;
						ParseDeclarator(d);
						s->b->decls.push_back(d);
					}
					while (Accept(","));
				}
				else
				{
					s->b = make_shared <SM_STMT> ();
					s->b->kind = SK_EXPR;
					s->b->expr = Expression();
				}
			}
			Expect(";");
			if (!Is(";"))
				s->expr = Expression();
			Expect(";");
			if (!Is(")"))
				s->incr = Expression();
			Expect(")");
			s->a = Statement();
			return s;
		}
		if (Accept("switch"))
		{
			SM_S s = MakeS(SK_SWITCH);
			Expect("(");
			s->expr = Expression();
			Expect(")");
			Expect("{");
			while (!Is("}"))
			{
				SM_CASE c;
				if (Accept("default"))
					c.isDefault = true;
				else
				{
					Expect("case");
					do
						c.values.push_back(Conditional());
					while (Accept(","));
				}
				Expect(":");
				c.body = Statement();
				s->cases.push_back(c);
			}
			Expect("}");
			return s;
		}
		if (Accept("break"))
		{
			SM_S s = MakeS(SK_BREAK);
			Expect(";");
			return s;
		}
		if (Accept("return"))
		{
			SM_S s = MakeS(SK_RETURN);
			if (!Is(";"))
				s->expr = Expression();
			Expect(";");
			return s;
		}
		SM_S s = MakeS(SK_EXPR);
		s->expr = Expression();
		Expect(";");
		return s;
	}

	// ---- Programma
	void Program ()
	{
		while (Cur().type != T_EOF)
		{
			if (Accept("native"))
			{
				SM_NATIVE n;
				n.name = Ident();
				Expect("(");
				if (!Accept(")"))
				{
					do
					{
						n.refs.push_back(Accept("&"));
						Ident();
						n.nargs++;
					}
					while (Accept(","));
					Expect(")");
				}
				Expect(";");
				prog.natives.push_back(n);
			}
			else if (Accept("const"))
			{
				string name = Ident();
				Expect("=");
				bool neg = Accept("-");
				if (Cur().type != T_INT && Cur().type != T_FLOAT)
					Fail("constant value expected");
				int32_t v = t[p++].value;
				Expect(";");
				consts[name] = neg ? (t[p - 2].type == T_FLOAT ? (v ^ (int32_t)0x80000000) : -v) : v;
				prog.consts.push_back(make_pair(name, consts[name]));
			}
			else if (Accept("new"))
			{
				do
				{
					SM_DECL d;
					ParseDeclarator(d);
					prog.globals.push_back(d);
				}
				while (Accept(","));
				Expect(";");
			}
			else
			{
				SM_FUNC f;
				f.line = Cur().line;
				if (Accept("public"))
					f.isPublic = true;
				else if (Accept("stock") || Accept("static"))
					;
				f.name = Ident();
				Expect("(");
				if (!Accept(")"))
				{
					do
					{
						SM_PARAM a;
						if (Accept("&"))
							a.isRef = true;
						a.name = Ident();
						f.params.push_back(a);
					}
					while (Accept(","));
					Expect(")");
				}
				f.body = Block();
				prog.funcs.push_back(f);
			}
		}
	}
};

}		// namespace


bool SMALL_Parse (const string &source, SM_PROGRAM &program, string &error)
{
	try
	{
		PARSER parser(Lex(source), program);
		parser.Program();
	}
	catch (const SM_ERROR &e)
	{
		error = e.text;
		return false;
	}
	return true;
}
