#include "stdafx.h"
#include "MA/MA_Scene.h"
#include "TEXTURE/TEX_Functions.h"
#include "TRAOD/MAT/MAT_Functions.h"


/*------------------------------------------------------------------------------------------------------------------
Textures dei materiali: immagine composta da piu' nodi file di Maya, scelta del formato e codifica (vedi MAT_Functions.h).
------------------------------------------------------------------------------------------------------------------*/


bool MAT_FileExists (const string &path)
{
	DWORD a = GetFileAttributesA(path.c_str());
	return a != INVALID_FILE_ATTRIBUTES && !(a & FILE_ATTRIBUTE_DIRECTORY);
}


bool MAT_SamePath (string a, string b)
{
	for (string *s : {&a, &b})
		for (char &c : *s)
			c = (c == '/') ? '\\' : (char)toupper((unsigned char)c);
	return a == b;
}


string MAT_FilePath (const MA_SCENE &scene, const string &file_node, const string &folder)
{
	const MA_NODE *file = scene.Find(file_node);
	string path = file ? file->Str("ftn") : "";
	if (!path.empty() && !MAT_FileExists(path))
	{
		string name = path.substr(path.find_last_of("/\\") + 1);
		if (MAT_FileExists(folder + name))
			path = folder + name;									// Percorso relativo o cartella spostata
	}
	return path;
}


bool MAT_ComposeImage (const MA_SCENE &scene, const MAT_SOURCE &rgb, const MAT_SOURCE &alpha, const string &folder, TEX_IMAGE &image, string &error)
{
	TEX_IMAGE a;
	if (!rgb.Empty())
	{
		string path = MAT_FilePath(scene, rgb.node, folder);
		if (!TEX_Load(path, image, error))
		{
			error = rgb.node + " (" + path + "): " + error;
			return false;
		}
	}
	if (!alpha.Empty())
	{
		if (alpha.node == rgb.node)
			a = image;
		else
		{
			string path = MAT_FilePath(scene, alpha.node, folder);
			if (!TEX_Load(path, a, error))
			{
				error = alpha.node + " (" + path + "): " + error;
				return false;
			}
		}
		if (rgb.Empty())											// Solo alfa: RGB nero delle stesse dimensioni
		{
			image = a;
			for (size_t p = 0; p < image.rgba.size(); p += 4)
				image.rgba[p] = image.rgba[p + 1] = image.rgba[p + 2] = 0;
		}
		if (a.width != image.width || a.height != image.height)
			a = TEX_Resize(a, image.width, image.height);
	}
	if (image.width == 0 || image.height == 0)
	{
		error = "no image";
		return false;
	}
	for (size_t p = 0; p < image.rgba.size(); p += 4)
	{
		uint8_t v = 255;
		if (!alpha.Empty())
		{
			const uint8_t *s = &a.rgba[p];
			uint8_t lum = (uint8_t)((s[0] * 299 + s[1] * 587 + s[2] * 114 + 500) / 1000);
			switch (alpha.channel)
			{
			case MAT_CHANNEL::ALPHA:				v = s[3];			break;
			case MAT_CHANNEL::ALPHA_INVERTED:		v = 255 - s[3];		break;
			case MAT_CHANNEL::LUMINANCE:			v = lum;			break;
			case MAT_CHANNEL::LUMINANCE_INVERTED:	v = 255 - lum;		break;
			default:								v = s[3];			break;
			}
		}
		image.rgba[p + 3] = v;
	}
	return true;
}


uint32_t MAT_ChooseFormat (const TEX_IMAGE &image, bool use_alpha, string *reason)
{
	size_t transparent = 0, intermediate = 0, n = (size_t)image.width * image.height;
	if (use_alpha)
		for (size_t p = 0; p < n; p++)
		{
			uint8_t a = image.rgba[4 * p + 3];
			if (a < 255)
				transparent++;
			if (a > 16 && a < 239)
				intermediate++;
		}
	if (!transparent)
	{
		if (reason)
			*reason = use_alpha ? "opaque alpha" : "no alpha";
		return TEX_DXT1;
	}
	bool smooth = intermediate * 100 > n;
	if (reason)
	{
		stringstream ss;
		ss << (smooth ? "smooth" : "sharp") << " alpha, " << (100.0 * intermediate / max((size_t)1, n)) << "% intermediate pixels";
		*reason = ss.str();
	}
	return smooth ? TEX_DXT5 : TEX_DXT3;
}


bool MAT_EncodeTexture (TEX_IMAGE image, uint32_t format, unsigned int mips, vector <char> &raw, unsigned int &width, unsigned int &height, unsigned int &levels)
{
	if (image.width == 0 || image.height == 0)
		return false;
	if (format == TEX_DXT1)											// Niente pixel trasparenti (modo a 3 colori) se l'alfa non serve
		for (size_t p = 3; p < image.rgba.size(); p += 4)
			image.rgba[p] = 255;
	TEX_FlipVertical(image);										// Orientamento del gioco
	width = image.width;
	height = image.height;
	if (!TEX_IsPowerOfTwo(width) || !TEX_IsPowerOfTwo(height) || width < 4 || height < 4)
	{
		width = max(4u, TEX_NextPowerOfTwo(width));
		height = max(4u, TEX_NextPowerOfTwo(height));
		image = TEX_Resize(image, width, height);
	}
	unsigned int wanted = mips;
	if (wanted == 0)
		for (unsigned int s = min(width, height); s >= 4; s /= 2)
			wanted++;
	raw.clear();
	for (levels = 0; levels < wanted; levels++)
	{
		if (levels > 0)
			image = TEX_HalfSize(image);
		vector <char> level = TEX_Encode(format, image);
		raw.insert(raw.end(), level.begin(), level.end());
	}
	return true;
}


bool MAT_ReadOriginal (const string &path_noext, uint32_t &format, unsigned int &mips, vector <char> &raw, uint32_t &width, uint32_t &height)
{
	ifstream in(path_noext + ".dds", ios::binary);
	if (in.is_open())
	{
		vector <char> file((istreambuf_iterator<char>(in)), istreambuf_iterator<char>());
		if (file.size() < 128 || memcmp(file.data(), "DDS ", 4) != 0)
			return false;
		memcpy(&width, &file[12], 4);								// Convenzione di Texture_RAWtoDDS di TRAODLE (lato X all'offset 12)
		memcpy(&height, &file[16], 4);
		memcpy(&mips, &file[28], 4);
		memcpy(&format, &file[84], 4);
		if (format != TEX_DXT1 && format != TEX_DXT3 && format != TEX_DXT5)
			return false;
		mips = max(1u, mips);
		raw.assign(file.begin() + 128, file.end());
		TEX_FlipDXT(format, raw, width, height);					// Ribaltamento di TRAODLE (involuzione): orientamento del gioco
		return true;
	}
	ifstream bmp(path_noext + ".bmp", ios::binary);
	if (!bmp.is_open())
		return false;
	vector <char> file((istreambuf_iterator<char>(bmp)), istreambuf_iterator<char>());
	if (file.size() < 54 || file[0] != 'B' || file[1] != 'M')
		return false;
	format = TEX_ARGB;
	memcpy(&width, &file[18], 4);
	memcpy(&height, &file[22], 4);
	size_t level0 = (size_t)width * height * 4;
	if (file.size() < 54 + level0)
		return false;
	raw.resize(level0);
	for (uint32_t r = 0; r < height; r++)							// Righe ribaltate (BMP dal basso)
		memcpy(&raw[(size_t)r * width * 4], &file[54 + (size_t)(height - 1 - r) * width * 4], width * 4);
	unsigned int wanted = mips ? mips : 1;
	if (!mips)
		for (uint32_t s = max(width, height); s > 1; s /= 2)
			wanted++;
	mips = 1;
	size_t base = 0;
	for (uint32_t w = width, h = height; mips < wanted && w > 1 && h > 1; w /= 2, h /= 2, mips++)	// Mipmap: media 2x2
	{
		size_t next = base + (size_t)w * h * 4;
		raw.resize(next + (size_t)(w / 2) * (h / 2) * 4);
		for (uint32_t r = 0; r < h / 2; r++)
			for (uint32_t c = 0; c < w / 2; c++)
				for (int k = 0; k < 4; k++)
				{
					unsigned int s = 0;
					for (int dy = 0; dy < 2; dy++)
						for (int dx = 0; dx < 2; dx++)
							s += (uint8_t)raw[base + ((size_t)(2 * r + dy) * w + 2 * c + dx) * 4 + k];
					raw[next + ((size_t)r * (w / 2) + c) * 4 + k] = (char)((s + 2) / 4);
				}
		base = next;
	}
	return true;
}


bool MAT_OriginalTexture (const string &folder, const string &base, const string &source, uint32_t &format, unsigned int &mips, vector <char> &raw, uint32_t &width, uint32_t &height, unsigned int argb_mips)
{
	if (!MAT_SamePath(source, folder + base + ".tga"))
		return false;
	mips = argb_mips;
	vector <char> original;
	if (!MAT_ReadOriginal(folder + "Originals\\" + base, format, mips, original, width, height))
		return false;
	bool same = false;
	TEX_IMAGE image, decoded;
	string error;
	if (!MAT_FileExists(source))
	{
		msg(msg::TGT::FILE_CONS, msg::TYP::WARN) << source << " not found. Original texture used.";
		same = true;
	}
	else if (TEX_Load(source, image, error))
	{
		TEX_FlipVertical(image);
		if (format == TEX_ARGB)
		{
			decoded.width = width;
			decoded.height = height;
			decoded.rgba.resize((size_t)width * height * 4);
			for (size_t p = 0; p < (size_t)width * height; p++)
			{
				decoded.rgba[4 * p] = original[4 * p + 2];
				decoded.rgba[4 * p + 1] = original[4 * p + 1];
				decoded.rgba[4 * p + 2] = original[4 * p];
				decoded.rgba[4 * p + 3] = original[4 * p + 3];
			}
		}
		else
			TEX_DecodeDXT(format, reinterpret_cast<const uint8_t*>(original.data()), width, height, decoded);
		same = image.width == decoded.width && image.height == decoded.height;
		for (size_t p = 0; same && p < image.rgba.size(); p++)
			same = image.rgba[p] == decoded.rgba[p] || (p % 4 == 3 && format == TEX_DXT1);	// TGA DXT1 a 24 bit
	}
	if (same)
		raw = original;
	return same;
}
