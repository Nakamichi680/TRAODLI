#include "stdafx.h"
#include <set>
#include "hash_Functions.h"
#include "AOD_HashNames.h"


static set <string> &AOD_HashRegistry ()
{
	static set <string> registry;
	return registry;
}


uint32_t AOD_Hash (const string &name, bool uppercase)
{
	string s = name;
	if (uppercase)
		for (char &c : s)
			c = (char)toupper((unsigned char)c);
	AOD_HashRegistry().insert(s);
	return (uint32_t)GetHashValue(s.c_str());
}


vector <string> AOD_HashedStrings ()
{
	return vector <string> (AOD_HashRegistry().begin(), AOD_HashRegistry().end());
}


bool AOD_RegisterName (const string &name, uint32_t hash)
{
	if (name.empty())
		return false;
	if ((uint32_t)GetHashValue(name.c_str()) == hash)
	{
		AOD_HashRegistry().insert(name);
		return true;
	}
	string upper = name;
	for (char &c : upper)
		c = (char)toupper((unsigned char)c);
	if ((uint32_t)GetHashValue(upper.c_str()) == hash)
	{
		AOD_HashRegistry().insert(upper);
		return true;
	}
	return false;
}


/*------------------------------------------------------------------------------------------------------------------
Hash di un'etichetta scritta da TRAODLE: "nome (0x<hash>)", "NOME(0x<hash>)", "0x<hash>" o solo "nome".
Se c'e' l'esadecimale vale quello (il nome viene registrato se il suo hash coincide); con il solo nome l'hash e'
GetHashValue del nome (in maiuscolo se uppercase). "" e "0" -> 0.
------------------------------------------------------------------------------------------------------------------*/
uint32_t AOD_LabelHash (const string &label, bool uppercase)
{
	string text = label;
	while (!text.empty() && isspace((unsigned char)text.back()))
		text.pop_back();
	while (!text.empty() && isspace((unsigned char)text[0]))
		text.erase(0, 1);
	if (text.empty() || text == "0")
		return 0;
	size_t hex = text.find("0x");
	if (hex != string::npos && hex + 2 < text.size() && isxdigit((unsigned char)text[hex + 2]))
	{
		uint32_t hash = (uint32_t)strtoul(text.c_str() + hex + 2, nullptr, 16);
		string name = text.substr(0, hex);
		while (!name.empty() && (isspace((unsigned char)name.back()) || name.back() == '('))
			name.pop_back();
		AOD_RegisterName(name, hash);
		return hash;
	}
	return AOD_Hash(text, uppercase);
}


/*------------------------------------------------------------------------------------------------------------------
Hash di un nodo RMX (trigger, ...) scritto da TRAODLE con RMX_NodeLabel: "0x<8 cifre>" se il nome non e' noto,
altrimenti il nome, di cui l'hash e' GetHashValue cosi' com'e' (minuscole comprese). "" -> 0.
------------------------------------------------------------------------------------------------------------------*/
uint32_t AOD_NodeHash (const string &label)
{
	return AOD_LabelHash(label, false);
}
