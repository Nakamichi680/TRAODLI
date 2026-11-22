#include "stdafx.h"
#include "TRAOD/PRJ/PRJ_Project.h"


static string PRJ_Trim (string s)
{
	while (!s.empty() && isspace((unsigned char)s.back()))
		s.pop_back();
	size_t a = 0;
	while (a < s.size() && isspace((unsigned char)s[a]))
		a++;
	return s.substr(a);
}


bool PRJ_PROJECT::Load (const string &filename, string &error)
{
	ifstream in(filename, ios::binary);
	if (!in.is_open())
	{
		error = "cannot open " + filename;
		return false;
	}
	level.clear();
	scenes.clear();
	zones.clear();
	col_sets.clear();
	slots.clear();
	fakes.clear();
	settings.clear();
	sections.clear();
	string line;
	if (!getline(in, line) || line.compare(0, 9, "TRAODPRJ ") != 0)
	{
		error = filename + " is not a TRAOD project file";
		return false;
	}
	if (atoi(line.c_str() + 9) != 1)
	{
		error = filename + ": unsupported project version " + PRJ_Trim(line.substr(9));
		return false;
	}
	string *text = nullptr;
	while (getline(in, line))
	{
		if (!line.empty() && line.back() == '\r')
			line.pop_back();
		if (line.compare(0, 2, "@@") == 0 && line.compare(0, 3, "@@@") != 0)
		{
			string name = PRJ_Trim(line.substr(2));
			text = nullptr;
			if (name != "end")
			{
				sections.push_back(make_pair(name, string()));
				text = &sections.back().second;
			}
			continue;
		}
		if (text)
		{
			*text += (line.compare(0, 3, "@@@") == 0 ? line.substr(1) : line) + "\n";
			continue;
		}
		if (line.compare(0, 6, "level ") == 0)
			level = PRJ_Trim(line.substr(6));
		else if (line.compare(0, 6, "scene ") == 0)
		{
			PRJ_SCENE s;
			string rest = line.substr(6);
			size_t a = rest.find('|'), b = a == string::npos ? a : rest.find('|', a + 1);
			if (b == string::npos)
				continue;
			s.path = rest.substr(0, a);
			s.ns = rest.substr(a + 1, b - a - 1);
			s.loaded = rest.compare(b + 1, 1, "0") != 0;
			scenes.push_back(s);
		}
		else if (line.compare(0, 5, "zone ") == 0 || line.compare(0, 7, "colset ") == 0)
		{
			bool zone = line[0] == 'z';
			PRJ_LINK l;
			string rest = line.substr(zone ? 5 : 7);
			size_t a = rest.find('|'), b = a == string::npos ? a : rest.find('|', a + 1);
			if (b == string::npos)
				continue;
			size_t c = rest.find('|', b + 1);
			l.id = atoi(rest.c_str());
			l.path = rest.substr(a + 1, b - a - 1);
			l.group = PRJ_Trim(rest.substr(b + 1, c == string::npos ? string::npos : c - b - 1));
			l.loaded = c == string::npos || rest.compare(c + 1, 1, "0") != 0;
			(zone ? zones : col_sets).push_back(l);
		}
		else if (line.compare(0, 5, "slot ") == 0)
		{
			PRJ_SLOT sl;
			string rest = line.substr(5);
			size_t a = rest.find('|'), b = a == string::npos ? a : rest.find('|', a + 1);
			if (b == string::npos)
				continue;
			sl.id = atoi(rest.c_str());
			sl.path = rest.substr(a + 1, b - a - 1);
			sl.group = PRJ_Trim(rest.substr(b + 1));
			slots.push_back(sl);
		}
		else if (line.compare(0, 5, "fake ") == 0)
		{
			// fake <indice>|<zona>|<slot>|<x> <y> <z>|<sx> <sy> <sz>|<segue>|<etichetta>
			vector <string> f;
			string rest = line.substr(5);
			size_t from = 0;
			for (int k = 0; k < 6; k++)
			{
				size_t bar = rest.find('|', from);
				if (bar == string::npos)
					break;
				f.push_back(rest.substr(from, bar - from));
				from = bar + 1;
			}
			if (f.size() < 6)
				continue;
			f.push_back(rest.substr(from));
			PRJ_FAKE fk;
			fk.index = atoi(f[0].c_str());
			fk.zone = atoi(f[1].c_str());
			fk.slot = atoi(f[2].c_str());
			istringstream p(f[3]), s(f[4]);
			p >> fk.pos[0] >> fk.pos[1] >> fk.pos[2];
			s >> fk.scale[0] >> fk.scale[1] >> fk.scale[2];
			fk.follow = atoi(f[5].c_str()) != 0;
			fk.hash = PRJ_Trim(f[6]);
			fakes.push_back(fk);
		}
		else if (line.compare(0, 4, "set ") == 0)
		{
			string rest = line.substr(4);
			size_t sp = rest.find(' ');
			settings.push_back(make_pair(rest.substr(0, sp), sp == string::npos ? "" : rest.substr(sp + 1)));
		}
	}
	return true;
}


bool PRJ_PROJECT::Save (const string &filename, string &error) const
{
	string tmp = filename + ".tmp";
	{
		ofstream out(tmp, ios::binary);
		if (!out.is_open())
		{
			error = "cannot write " + tmp;
			return false;
		}
		out << "TRAODPRJ 1\r\nlevel " << level << "\r\n";
		for (const PRJ_SCENE &s : scenes)
			out << "scene " << s.path << "|" << s.ns << "|" << (s.loaded ? 1 : 0) << "\r\n";
		for (int kind = 0; kind < 2; kind++)
		{
			vector <PRJ_LINK> sorted = kind == 0 ? zones : col_sets;
			sort(sorted.begin(), sorted.end(), [](const PRJ_LINK &a, const PRJ_LINK &b) { return a.id < b.id; });
			for (const PRJ_LINK &l : sorted)
				out << (kind == 0 ? "zone " : "colset ") << l.id << "|" << l.path << "|" << l.group << "|" << (l.loaded ? 1 : 0) << "\r\n";
		}
		vector <PRJ_SLOT> sorted_slots = slots;
		sort(sorted_slots.begin(), sorted_slots.end(), [](const PRJ_SLOT &a, const PRJ_SLOT &b) { return a.id < b.id; });
		for (const PRJ_SLOT &sl : sorted_slots)
			out << "slot " << sl.id << "|" << sl.path << "|" << sl.group << "\r\n";
		vector <PRJ_FAKE> sorted_fakes = fakes;
		sort(sorted_fakes.begin(), sorted_fakes.end(), [](const PRJ_FAKE &a, const PRJ_FAKE &b) { return a.index < b.index; });
		for (const PRJ_FAKE &fk : sorted_fakes)
		{
			char buf[256];
			snprintf(buf, sizeof(buf), "fake %d|%d|%d|%.9g %.9g %.9g|%.9g %.9g %.9g|%d|", fk.index, fk.zone, fk.slot, fk.pos[0], fk.pos[1], fk.pos[2], fk.scale[0], fk.scale[1], fk.scale[2], fk.follow ? 1 : 0);
			out << buf << fk.hash << "\r\n";
		}
		for (const auto &s : settings)
			out << "set " << s.first << " " << s.second << "\r\n";
		for (const auto &sec : sections)
		{
			out << "@@ " << sec.first << "\r\n";
			istringstream lines(sec.second);
			string line;
			while (getline(lines, line))
				out << (line.compare(0, 2, "@@") == 0 ? "@" : "") << line << "\r\n";
		}
		out << "@@ end\r\n";
		if (!out)
		{
			error = "write error on " + tmp;
			return false;
		}
	}
	remove(filename.c_str());
	if (rename(tmp.c_str(), filename.c_str()) != 0)
	{
		error = "cannot replace " + filename;
		return false;
	}
	return true;
}


const string *PRJ_PROJECT::Section (const string &name) const
{
	for (const auto &s : sections)
		if (s.first == name)
			return &s.second;
	return nullptr;
}


void PRJ_PROJECT::SetSection (const string &name, const string &text)
{
	for (auto &s : sections)
		if (s.first == name)
		{
			s.second = text;
			return;
		}
	sections.push_back(make_pair(name, text));
}


const string *PRJ_PROJECT::Setting (const string &key) const
{
	for (const auto &s : settings)
		if (s.first == key)
			return &s.second;
	return nullptr;
}


void PRJ_PROJECT::SetSetting (const string &key, const string &value)
{
	for (auto &s : settings)
		if (s.first == key)
		{
			s.second = value;
			return;
		}
	settings.push_back(make_pair(key, value));
}


const PRJ_LINK *PRJ_PROJECT::Zone (int id) const
{
	for (const PRJ_LINK &l : zones)
		if (l.id == id)
			return &l;
	return nullptr;
}


const PRJ_LINK *PRJ_PROJECT::ColSet (int id) const
{
	for (const PRJ_LINK &l : col_sets)
		if (l.id == id)
			return &l;
	return nullptr;
}


const PRJ_PROJECT *PRJ_Level (const string &folder_level, const string &level)
{
	static string loaded_path;
	static PRJ_PROJECT project;
	static bool valid = false;
	string path = folder_level + "Project\\" + level + ".PRJ";
	if (path != loaded_path)
	{
		loaded_path = path;
		string error;
		valid = project.Load(path, error);
	}
	return valid ? &project : nullptr;
}


bool PRJ_LevelSection (const string &folder_level, const string &level, const string &section, string &text)
{
	const PRJ_PROJECT *project = PRJ_Level(folder_level, level);
	const string *s = project ? project->Section(section) : nullptr;
	if (!s)
		return false;
	text = *s;
	return true;
}
