#include "stdafx.h"
#include "MA/MA_Scene.h"


string MA_NODE::Str (const string &a, const string &def) const
{
	auto it = attr.find(a);
	return it == attr.end() || it->second.empty() ? def : it->second[0];
}


int MA_NODE::Int (const string &a, int def) const
{
	auto it = attr.find(a);
	if (it == attr.end() || it->second.empty())
		return def;
	return (int)strtoll(it->second[0].c_str(), nullptr, 10);
}


float MA_NODE::Float (const string &a, float def) const
{
	auto it = attr.find(a);
	if (it == attr.end() || it->second.empty())
		return def;
	return strtof(it->second[0].c_str(), nullptr);
}


bool MA_NODE::Vec3 (const string &a, float &x, float &y, float &z) const
{
	auto it = attr.find(a);
	if (it == attr.end() || it->second.size() < 3)
		return false;
	x = strtof(it->second[0].c_str(), nullptr);
	y = strtof(it->second[1].c_str(), nullptr);
	z = strtof(it->second[2].c_str(), nullptr);
	return true;
}


vector <float> MA_NODE::Floats (const string &a) const
{
	vector <float> values;
	auto it = attr.find(a);
	if (it == attr.end())
		return values;
	for (const string &v : it->second)
	{
		stringstream ss(v);
		string w;
		while (ss >> w)
			values.push_back(strtof(w.c_str(), nullptr));
	}
	return values;
}


vector <float> MA_NODE::Array (const string &base) const
{
	map <long, const vector <string>*> parts;
	string prefix = base + "[";
	for (auto &it : attr)
		if (it.first.compare(0, prefix.size(), prefix) == 0)
			parts[strtol(it.first.c_str() + prefix.size(), nullptr, 10)] = &it.second;
	vector <float> values;
	for (auto &p : parts)
		for (const string &v : *p.second)
			values.push_back(strtof(v.c_str(), nullptr));
	return values;
}


vector <string> MA_NODE::Tokens (const string &base) const
{
	map <long, const vector <string>*> parts;
	string prefix = base + "[";
	for (auto &it : attr)
		if (it.first.compare(0, prefix.size(), prefix) == 0)
			parts[strtol(it.first.c_str() + prefix.size(), nullptr, 10)] = &it.second;
	vector <string> tokens;
	for (auto &p : parts)
		tokens.insert(tokens.end(), p.second->begin(), p.second->end());
	return tokens;
}


// Divide un'istruzione MA in parole: le stringhe tra virgolette diventano una parola senza virgolette (\" \\ \n risolti)
static vector <string> MA_Tokens (const string &statement)
{
	vector <string> tokens;
	size_t i = 0, n = statement.size();
	while (i < n)
	{
		while (i < n && isspace((unsigned char)statement[i]))
			i++;
		if (i >= n)
			break;
		string token;
		if (statement[i] == '"')
		{
			for (i++; i < n && statement[i] != '"'; i++)
			{
				if (statement[i] == '\\' && i + 1 < n)
				{
					i++;
					token.push_back(statement[i] == 'n' ? '\n' : statement[i] == 't' ? '\t' : statement[i]);
				}
				else
					token.push_back(statement[i]);
			}
			i++;
		}
		else
			while (i < n && !isspace((unsigned char)statement[i]))
				token.push_back(statement[i++]);
		tokens.push_back(token);
	}
	return tokens;
}


/*------------------------------------------------------------------------------------------------------------------
Legge il file: le istruzioni terminano con ';' fuori dalle virgolette, le righe che iniziano con "//" sono commenti.
------------------------------------------------------------------------------------------------------------------*/
bool MA_SCENE::Load (const string &filename)
{
	ifstream in(filename, ios::binary);
	if (!in.is_open())
		return false;
	string text((istreambuf_iterator<char>(in)), istreambuf_iterator<char>());
	nodes.clear();
	connections.clear();
	index.clear();
	indexed = false;
	children.clear();
	from.clear();
	to.clear();

	MA_NODE *current = nullptr;							// Nodo a cui si applicano i setAttr
	string statement;
	bool quoted = false, line_start = true;
	for (size_t i = 0; i < text.size(); i++)
	{
		char c = text[i];
		if (!quoted && line_start && c == '/' && i + 1 < text.size() && text[i + 1] == '/' && statement.find_first_not_of(" \t\r\n") == string::npos)
		{
			while (i < text.size() && text[i] != '\n')	// Commento fino a fine riga
				i++;
			continue;
		}
		line_start = c == '\n';
		if (quoted && c == '\\' && i + 1 < text.size())
		{
			statement.push_back(c);
			statement.push_back(text[++i]);
			continue;
		}
		if (c == '"')
			quoted = !quoted;
		if (c != ';' || quoted)
		{
			statement.push_back(c);
			continue;
		}

		vector <string> t = MA_Tokens(statement);
		statement.clear();
		if (t.empty())
			continue;
		if (t[0] == "createNode" && t.size() >= 2)
		{
			MA_NODE node;
			node.type = t[1];
			for (size_t k = 2; k + 1 < t.size(); k++)
			{
				if (t[k] == "-n")
					node.name = t[++k];
				else if (t[k] == "-p")
					node.parent = t[++k];
			}
			index[node.name] = nodes.size();
			nodes.push_back(node);
			current = &nodes.back();
		}
		else if (t[0] == "setAttr" && current)
		{
			size_t k = 1;
			string name;
			vector <string> values;
			for (; k < t.size(); k++)
			{
				const string &w = t[k];
				if (name.empty() && (w == "-l" || w == "-k" || w == "-cb" || w == "-s" || w == "-type" || w == "-ch"))
					k++;										// Flag con argomento
				else if (name.empty() && (w == "-av" || w == "-ca" || w == "-c"))
					;											// Flag senza argomento
				else if (name.empty())
					name = w;
				else if (w == "-type" && k + 1 < t.size())
					k++;
				else
					values.push_back(w);
			}
			if (!name.empty() && name[0] == '.')
				name.erase(0, 1);
			current->attr[name] = values;
		}
		else if (t[0] == "connectAttr")
		{
			vector <string> plugs;
			for (size_t k = 1; k < t.size(); k++)
				if (t[k][0] != '-')
					plugs.push_back(t[k]);
			if (plugs.size() >= 2)
				connections.push_back(make_pair(plugs[0], plugs[1]));
		}
		else if (t[0] == "select" || t[0] == "file" || t[0] == "requires")
			current = nullptr;									// I setAttr che seguono non sono di un nodo creato qui
	}
	return true;
}


const MA_NODE *MA_SCENE::Find (const string &name) const
{
	auto it = index.find(name);
	return it == index.end() ? nullptr : &nodes[it->second];
}


MA_NODE *MA_SCENE::FindW (const string &name)
{
	auto it = index.find(name);
	return it == index.end() ? nullptr : &nodes[it->second];
}


void MA_SCENE::Remove (const set <string> &names)
{
	MA_STEP step;
	step.kind = 1;
	vector <MA_NODE> kept;
	for (size_t i = 0; i < nodes.size(); i++)
		if (!names.count(nodes[i].name))
			kept.push_back(move(nodes[i]));
		else if (journal)
			step.nodes.push_back(make_pair(i, move(nodes[i])));
	nodes.swap(kept);
	vector <pair <string, string>> links;
	for (size_t i = 0; i < connections.size(); i++)
	{
		const pair <string, string> &c = connections[i];
		if (!names.count(c.first.substr(0, c.first.find('.'))) && !names.count(c.second.substr(0, c.second.find('.'))))
			links.push_back(c);
		else if (journal)
			step.links.push_back(make_pair(i, c));
	}
	connections.swap(links);
	if (journal && (!step.nodes.empty() || !step.links.empty()))
		journal->push_back(step);
	index.clear();
	for (size_t i = 0; i < nodes.size(); i++)
		index[nodes[i].name] = i;
	indexed = false;
	children.clear();
	from.clear();
	to.clear();
}


void MA_SCENE::Insert (const vector <MA_NODE> &added, const vector <pair <string, string>> &links)
{
	MA_STEP step;
	step.kind = 0;
	for (const MA_NODE &n : added)
	{
		index[n.name] = nodes.size();
		if (journal)
			step.nodes.push_back(make_pair(nodes.size(), n));
		nodes.push_back(n);
	}
	if (journal)
		for (size_t k = 0; k < links.size(); k++)
			step.links.push_back(make_pair(connections.size() + k, links[k]));
	connections.insert(connections.end(), links.begin(), links.end());
	if (journal && (!step.nodes.empty() || !step.links.empty()))
		journal->push_back(step);
	indexed = false;
	children.clear();
	from.clear();
	to.clear();
}


void MA_SCENE::SetParent (const string &name, const string &parent)
{
	MA_NODE *n = FindW(name);
	if (!n || n->parent == parent)
		return;
	if (journal)
	{
		MA_STEP step;
		step.kind = 2;
		step.name = name;
		step.from = n->parent;
		step.to = parent;
		journal->push_back(step);
	}
	n->parent = parent;
	indexed = false;
	children.clear();
}


void MA_SCENE::SetLink (size_t i, const pair <string, string> &link)
{
	if (i >= connections.size() || connections[i] == link)
		return;
	if (journal)
	{
		MA_STEP step;
		step.kind = 3;
		step.links.push_back(make_pair(i, connections[i]));
		step.links.push_back(make_pair(i, link));
		journal->push_back(step);
	}
	connections[i] = link;
	indexed = false;
	from.clear();
	to.clear();
}


// Rinomina simultanea (vecchio -> nuovo): il nome dei nodi, il padre dei figli e le connessioni che li nominano (testo 'nodo.attributo')
static void RenameBatchRaw (MA_SCENE &scene, const map <string, string> &renames)
{
	auto Mapped = [&](const string &s) { auto it = renames.find(s); return it == renames.end() ? s : it->second; };
	for (MA_NODE &n : scene.nodes)
	{
		n.name = Mapped(n.name);
		if (!n.parent.empty())
			n.parent = Mapped(n.parent);
	}
	auto Fix = [&](string &c)
	{
		size_t dot = c.find('.');
		string node = c.substr(0, dot), mapped = Mapped(node);
		if (mapped != node)
			c.replace(0, node.size(), mapped);
	};
	for (auto &l : scene.connections)
	{
		Fix(l.first);
		Fix(l.second);
	}
}


void MA_SCENE::Apply (const MA_STEP &s, bool forward)
{
	if (s.kind == 2)
	{
		MA_NODE *n = FindW(s.name);
		if (n)
			n->parent = forward ? s.to : s.from;
	}
	else if (s.kind == 3)
	{
		if (s.links.size() == 2 && s.links[0].first < connections.size())
			connections[s.links[0].first] = (forward ? s.links[1] : s.links[0]).second;
	}
	else if (s.kind == 6)
	{
		map <string, string> renames;
		for (const auto &l : s.links)
			if (forward)
				renames[l.second.first] = l.second.second;
			else
				renames[l.second.second] = l.second.first;
		RenameBatchRaw(*this, renames);
	}
	else if (s.kind == 5)
	{
		MA_NODE *n = FindW(s.name);
		if (n)
			n->attr[s.from] = forward ? s.after : s.before;
	}
	else if ((s.kind == 0) == forward)											// Inserisce agli indici registrati (crescenti)
	{
		for (const auto &n : s.nodes)
			nodes.insert(nodes.begin() + min(n.first, nodes.size()), n.second);
		for (const auto &l : s.links)
			connections.insert(connections.begin() + min(l.first, connections.size()), l.second);
	}
	else																		// Toglie dagli indici registrati (dall'ultimo)
	{
		for (size_t k = s.nodes.size(); k-- > 0;)
			if (s.nodes[k].first < nodes.size())
				nodes.erase(nodes.begin() + s.nodes[k].first);
		for (size_t k = s.links.size(); k-- > 0;)
			if (s.links[k].first < connections.size())
				connections.erase(connections.begin() + s.links[k].first);
	}
	index.clear();
	for (size_t i = 0; i < nodes.size(); i++)
		index[nodes[i].name] = i;
	indexed = false;
	children.clear();
	from.clear();
	to.clear();
}


void MA_SCENE::BuildIndex () const
{
	if (indexed)
		return;
	indexed = true;
	for (size_t i = 0; i < nodes.size(); i++)
		children[nodes[i].parent].push_back(i);
	for (size_t i = 0; i < connections.size(); i++)
	{
		from[connections[i].first.substr(0, connections[i].first.find('.'))].push_back(i);
		to[connections[i].second.substr(0, connections[i].second.find('.'))].push_back(i);
	}
}


vector <const MA_NODE*> MA_SCENE::Children (const string &parent) const
{
	BuildIndex();
	vector <const MA_NODE*> out;
	auto it = children.find(parent);
	if (it != children.end())
		for (size_t i : it->second)
			out.push_back(&nodes[i]);
	return out;
}


const vector <size_t> &MA_SCENE::ConnectionsFrom (const string &node) const
{
	static const vector <size_t> none;
	BuildIndex();
	auto it = from.find(node);
	return it == from.end() ? none : it->second;
}


const vector <size_t> &MA_SCENE::ConnectionsTo (const string &node) const
{
	static const vector <size_t> none;
	BuildIndex();
	auto it = to.find(node);
	return it == to.end() ? none : it->second;
}


bool MA_SCENE::RenameMany (const vector <pair <string, string>> &pairs)
{
	map <string, string> renames;
	for (const auto &p : pairs)
		if (p.first != p.second && !p.second.empty() && FindW(p.first))
			renames[p.first] = p.second;
	if (renames.empty())
		return false;
	set <string> names;												// Nomi finali: nessun duplicato
	for (const MA_NODE &n : nodes)
	{
		auto it = renames.find(n.name);
		if (!names.insert(it == renames.end() ? n.name : it->second).second)
			return false;
	}
	if (journal)
	{
		MA_STEP step;
		step.kind = 6;
		for (const auto &r : renames)
			step.links.push_back(make_pair((size_t)0, r));
		journal->push_back(step);
	}
	RenameBatchRaw(*this, renames);
	index.clear();
	for (size_t i = 0; i < nodes.size(); i++)
		index[nodes[i].name] = i;
	indexed = false;
	children.clear();
	from.clear();
	to.clear();
	return true;
}


void MA_SCENE::SetValues (const string &name, const string &attr, const vector <string> &values)
{
	MA_NODE *n = FindW(name);
	if (!n)
		return;
	auto it = n->attr.find(attr);
	vector <string> before = it == n->attr.end() ? vector <string> () : it->second;
	if (before == values)
		return;
	if (journal)
	{
		MA_STEP step;
		step.kind = 5;
		step.name = name;
		step.from = attr;
		step.before = before;
		step.after = values;
		journal->push_back(step);
	}
	n->attr[attr] = values;
}
