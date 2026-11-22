#include "stdafx.h"
#include "MA/MA_Scene.h"
#include "TRAOD/MAT/MAT_Functions.h"


/*------------------------------------------------------------------------------------------------------------------
Lettura della rete di nodi di un materiale di Maya (vedi MAT_Functions.h).
------------------------------------------------------------------------------------------------------------------*/
namespace {

string NodeOf (const string &plug)
{
	return plug.substr(0, plug.find('.'));
}


string AttrOf (const string &plug)
{
	size_t d = plug.find('.');
	return d == string::npos ? "" : plug.substr(d + 1);
}


// Sorgente collegata ad un attributo del nodo (nomi brevi o lunghi), "" se nessuna
string Source (const MA_SCENE &scene, const string &node, initializer_list <const char*> attributes)
{
	for (const char *a : attributes)
	{
		string plug = node + "." + a;
		for (const pair <string, string> &c : scene.connections)
			if (c.second == plug)
				return c.first;
	}
	return "";
}


string TypeOf (const MA_SCENE &scene, const string &plug)
{
	const MA_NODE *n = scene.Find(NodeOf(plug));
	return n ? n->type : "";
}


// Canale di un'uscita del nodo file: oc / outColor -> colore, ot / outTransparency -> 1 - alfa, oa / outAlpha -> alfa
// (con alphaIsLuminance l'alfa e' la luminanza). transparency: l'attributo di destinazione e' una trasparenza (bianco =
// trasparente), altrimenti un'opacita'
MAT_SOURCE FileSource (const MA_SCENE &scene, const string &plug, bool transparency)
{
	MAT_SOURCE s;
	const MA_NODE *n = scene.Find(NodeOf(plug));
	if (!n || n->type != "file")
		return s;
	s.node = n->name;
	string a = AttrOf(plug);
	bool ail = n->Str("ail") == "yes" || n->Str("ail") == "1";
	if (a.compare(0, 2, "oc") == 0 || a.compare(0, 8, "outColor") == 0)
		s.channel = transparency ? MAT_CHANNEL::LUMINANCE_INVERTED : MAT_CHANNEL::COLOR;
	else if (a.compare(0, 2, "ot") == 0 || a.compare(0, 15, "outTransparency") == 0)
		s.channel = ail ? (transparency ? MAT_CHANNEL::LUMINANCE : MAT_CHANNEL::LUMINANCE_INVERTED) : (transparency ? MAT_CHANNEL::ALPHA : MAT_CHANNEL::ALPHA_INVERTED);
	else if (a == "oa" || a == "outAlpha")
		s.channel = ail ? (transparency ? MAT_CHANNEL::LUMINANCE_INVERTED : MAT_CHANNEL::LUMINANCE) : (transparency ? MAT_CHANNEL::ALPHA_INVERTED : MAT_CHANNEL::ALPHA);
	else
		s.channel = MAT_CHANNEL::COLOR;
	return s;
}


// Nodo file collegato (direttamente) ad un attributo
MAT_SOURCE FileAt (const MA_SCENE &scene, const string &node, initializer_list <const char*> attributes, bool transparency = false)
{
	string src = Source(scene, node, attributes);
	return src.empty() ? MAT_SOURCE() : FileSource(scene, src, transparency);
}

}		// namespace


MAT_NETWORK MAT_ReadNetwork (const MA_SCENE &scene, const string &material)
{
	MAT_NETWORK net;
	net.node = material;
	const MA_NODE *m = scene.Find(material);
	if (!m)
		return net;
	net.type = m->type;
	bool arnold = m->type == "aiStandardSurface";
	net.supported = arnold || m->type == "lambert" || m->type == "phong" || m->type == "blinn" || m->type == "phongE";
	if (!net.supported)
		return net;

	// Colore: file, layeredTexture (diffuse + shadow map), colorComposite / aiNegate (sottrattiva)
	string color = arnold ? Source(scene, material, {"base_color", "baseColor"}) : Source(scene, material, {"c", "color"});
	string color_type = TypeOf(scene, color);
	if (color_type == "file")
		net.diffuse = FileSource(scene, color, false);
	else if (color_type == "layeredTexture")
	{
		net.diffuse = FileAt(scene, NodeOf(color), {"cs[0].c", "inputs[0].color"});
		net.shadow = FileAt(scene, NodeOf(color), {"cs[1].c", "inputs[1].color"});
	}
	else if (color_type == "colorComposite")
	{
		net.blend = MAT_BLEND::SUBTRACT;
		string b = Source(scene, NodeOf(color), {"_cb", "colorB"});
		if (TypeOf(scene, b) == "layeredTexture")
		{
			net.diffuse = FileAt(scene, NodeOf(b), {"cs[0].c", "inputs[0].color"});
			net.shadow = FileAt(scene, NodeOf(b), {"cs[1].c", "inputs[1].color"});
		}
		else
			net.diffuse = FileSource(scene, b, false);
	}
	else if (color_type == "aiNegate")
		net.blend = MAT_BLEND::SUBTRACT;
	else if (!color.empty())
		net.ignored.push_back("color <- " + color_type);
	if (arnold && m->Float("transmission") >= 0.5f)						// Glass (MA_Write_Material_Arnold di TRAODLE)
	{
		net.glass = true;
		net.diffuse = FileAt(scene, material, {"emission_color", "emissionColor"});
		string specular = Source(scene, material, {"specular"});
		if (!specular.empty())
			net.env = FileSource(scene, specular, false);
	}
	else if (arnold)
	{
		string opacity = Source(scene, material, {"opacity"});
		string emission = Source(scene, material, {"emission"});
		if (!opacity.empty() && TypeOf(scene, opacity) == "layeredTexture" && net.diffuse.Empty())
		{
			net.diffuse = FileAt(scene, NodeOf(opacity), {"cs[0].c", "inputs[0].color"});
			net.shadow = FileAt(scene, NodeOf(opacity), {"cs[1].c", "inputs[1].color"});
		}
		else if (net.blend == MAT_BLEND::SUBTRACT && net.diffuse.Empty())		// Sottrattiva: colore sull'opacita'
			net.diffuse = FileSource(scene, opacity, false);
		else if (!emission.empty() && !opacity.empty() && NodeOf(emission) == net.diffuse.node && NodeOf(opacity) == net.diffuse.node)
			net.blend = MAT_BLEND::ADD;									// OVERLAY di TRAODLE
		else if (!opacity.empty())
			net.opacity = FileSource(scene, opacity, false);
		else
			net.opacity = FileAt(scene, material, {"opacityr", "opacityR"});
		string specular = Source(scene, material, {"specular"});
		if (!specular.empty())
			net.env = FileSource(scene, specular, false);
		string ec = Source(scene, material, {"emission_color", "emissionColor"});
		if (!ec.empty())
			net.ignored.push_back("emission_color");
	}
	else
	{
		string ic = Source(scene, material, {"ic", "incandescence"}), it = Source(scene, material, {"it", "transparency"});
		string rfl_node = NodeOf(Source(scene, material, {"rfl", "reflectivity"}));
		if (net.blend == MAT_BLEND::NORMAL && !ic.empty() && NodeOf(ic) == net.diffuse.node && !net.diffuse.Empty() && !it.empty() && NodeOf(it) == rfl_node && rfl_node != net.diffuse.node)
			net.glass = true;												// Glass (MA_Write_Material_Phong di TRAODLE)
		else if (net.blend == MAT_BLEND::NORMAL && !ic.empty() && NodeOf(ic) == net.diffuse.node && !net.diffuse.Empty())
			net.blend = MAT_BLEND::ADD;									// OVERLAY di TRAODLE
		else if (!ic.empty())
			net.ignored.push_back("incandescence");
		if (net.blend == MAT_BLEND::NORMAL && !net.glass)				// Trasparenza (nelle altre fusioni e' parte della rete)
		{
			net.opacity = FileAt(scene, material, {"it", "transparency"}, true);
			if (net.opacity.Empty())
				net.opacity = FileAt(scene, material, {"itr", "transparencyR"}, true);
		}
		string rfl = Source(scene, material, {"rfl", "reflectivity"});
		if (!rfl.empty())
			net.env = FileSource(scene, rfl, false);
		string gi = Source(scene, material, {"gi", "glowIntensity"});
		if (!gi.empty())
		{
			net.glow = FileSource(scene, gi, false);
			if (net.glow.Empty())
				net.ignored.push_back("glowIntensity");
		}
	}
	if (net.opacity.channel == MAT_CHANNEL::COLOR)							// Opacita' da un colore: luminanza
		net.opacity.channel = MAT_CHANNEL::LUMINANCE;
	if (net.env.channel == MAT_CHANNEL::COLOR)
		net.env.channel = MAT_CHANNEL::LUMINANCE;

	// Bump: bump2d su .n, file sul valore del bump (la texture e' la normal map: RGB)
	string n = Source(scene, material, {"n", "normalCamera"});
	if (TypeOf(scene, n) == "bump2d")
	{
		MAT_SOURCE b = FileAt(scene, NodeOf(n), {"bv", "bumpValue"});
		if (!b.Empty())
		{
			net.bump.node = b.node;
			net.bump.channel = MAT_CHANNEL::COLOR;
		}
	}
	else if (TypeOf(scene, n) == "file")
	{
		net.bump.node = NodeOf(n);
		net.bump.channel = MAT_CHANNEL::COLOR;
	}
	return net;
}


int MAT_StandardType (const MAT_NETWORK &network)
{
	int type = (network.diffuse.Empty() ? 0 : 0x04) | (network.bump.Empty() ? 0 : 0x08) | (network.shadow.Empty() ? 0 : 0x10) | (network.env.Empty() ? 0 : 0x40);
	return MAT_IsStandardType(type) ? type : -1;
}


bool MAT_IsStandardType (int type)
{
	switch (type & ~0x20)
	{
	case 0x00: case 0x04: case 0x08: case 0x0C: case 0x10: case 0x14: case 0x18: case 0x1C:
	case 0x44: case 0x4C: case 0x54: case 0x5C:
		return true;
	}
	return false;
}
