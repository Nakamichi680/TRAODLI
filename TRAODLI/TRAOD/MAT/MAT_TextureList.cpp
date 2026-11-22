#include "stdafx.h"
#include <tuple>
#include "MA/MA_Scene.h"
#include "TEXTURE/TEX_Functions.h"
#include "TRAOD/MAT/MAT_Functions.h"


/*------------------------------------------------------------------------------------------------------------------
Lista delle textures con una texture per immagine (vedi MAT_Functions.h).
------------------------------------------------------------------------------------------------------------------*/


string MAT_TEXTURE::Key () const
{
	stringstream ss;
	ss << format << " " << type << " " << mips << " " << width << " " << height << " ";
	return ss.str() + string(raw.begin(), raw.end());
}


void MAT_TEXTURES::Request (const MAT_SOURCE &rgb, const MAT_SOURCE &alpha, uint32_t type)
{
	requests.push_back({rgb, alpha, type});
}


int MAT_TEXTURES::AddRaw (const MAT_TEXTURE &texture)
{
	string key = texture.Key();
	map <string, int>::iterator it = by_key.find(key);
	if (it != by_key.end())
		return it->second;
	textures.push_back(texture);
	return by_key[key] = (int)textures.size() - 1;
}


bool MAT_TEXTURES::Resolve (vector <int> &indices)
{
	auto Path = [&](const string &node)
	{
		string path = MAT_FilePath(scene, node, folder);
		for (char &c : path)
			c = (c == '/') ? '\\' : (char)toupper((unsigned char)c);
		return path;
	};

	// Stesso file = stesso ingresso (il primo nodo incontrato)
	map <string, string> by_path;
	for (const Req &r : requests)
		for (const MAT_SOURCE *s : {&r.rgb, &r.alpha})
			if (!s->Empty() && !Path(s->node).empty())
				by_path.emplace(Path(s->node), s->node);
	map <pair <MAT_SOURCE, uint32_t>, MAT_SOURCE> with_alpha;
	for (Req &r : requests)
	{
		for (MAT_SOURCE *s : {&r.rgb, &r.alpha})
			if (!s->Empty() && by_path.count(Path(s->node)))
				s->node = by_path[Path(s->node)];
		if (!r.alpha.Empty())
			with_alpha.emplace(make_pair(r.rgb, r.type), r.alpha);
	}

	bool ok = true;
	map <tuple <MAT_SOURCE, MAT_SOURCE, uint32_t>, int> done;
	indices.clear();
	for (Req r : requests)
	{
		auto a = with_alpha.find(make_pair(r.rgb, r.type));
		if (r.alpha.Empty() && a != with_alpha.end())					// Versione con alfa della stessa immagine
			r.alpha = a->second;
		auto key = make_tuple(r.rgb, r.alpha, r.type);
		auto d = done.find(key);
		if (d != done.end())
		{
			indices.push_back(d->second);
			continue;
		}
		MAT_TEXTURE tex;
		tex.type = r.type;
		string path = MAT_FilePath(scene, r.rgb.node, folder);
		string file = path.substr(path.find_last_of("/\\") + 1);
		string base = file.size() > 4 ? file.substr(0, file.size() - 4) : "";
		bool exported = !r.rgb.Empty() && MAT_SamePath(path, folder + file) && base.size() > prefix.size() && base.compare(0, prefix.size(), prefix) == 0
			&& base.find_first_not_of("0123456789", prefix.size()) == string::npos;	// TGA esportata (<prefix><t>.tga in folder)
		bool original = exported && (r.alpha.Empty() || (r.alpha.node == r.rgb.node && r.alpha.channel == MAT_CHANNEL::ALPHA))
			&& MAT_OriginalTexture(folder, base, path, tex.format, tex.mips, tex.raw, tex.width, tex.height, 0);
		if (!original)
		{
			TEX_IMAGE image;
			string error, reason;
			if (!MAT_ComposeImage(scene, r.rgb, r.alpha, folder, image, error))
			{
				msg(msg::TGT::FILE_CONS, msg::TYP::ERR) << name << ": texture " << error << ".";
				ok = false;
				image.width = image.height = 4;
				image.rgba.assign(64, 255);
			}
			tex.format = MAT_ChooseFormat(image, !r.alpha.Empty(), &reason);
			unsigned int mips = 0, pw = max(4u, TEX_IsPowerOfTwo(image.width) ? image.width : TEX_NextPowerOfTwo(image.width));
			unsigned int ph = max(4u, TEX_IsPowerOfTwo(image.height) ? image.height : TEX_NextPowerOfTwo(image.height));
			if (exported)													// Mipmap della texture esportata, se ha la stessa dimensione
			{
				uint32_t f, w, h;
				unsigned int m = 1;
				vector <char> o;
				if (MAT_ReadOriginal(folder + "Originals\\" + base, f, m, o, w, h) && w == pw && h == ph)
					mips = m;
			}
			MAT_EncodeTexture(image, tex.format, mips, tex.raw, tex.width, tex.height, tex.mips);
			const char *format = tex.format == TEX_DXT1 ? "DXT1" : tex.format == TEX_DXT3 ? "DXT3" : "DXT5";
			msg(msg::TGT::FILE, msg::TYP::LOG) << name << ": texture built from " << (r.rgb.Empty() ? string("-") : r.rgb.node)
				<< (r.alpha.Empty() || r.alpha.node == r.rgb.node ? string() : " + alpha of " + r.alpha.node) << ": " << format << " (" << reason << "), "
				<< tex.width << "x" << tex.height << ", " << tex.mips << " mipmaps.";
		}
		int index = AddRaw(tex);
		done[key] = index;
		indices.push_back(index);
	}
	return ok;
}
