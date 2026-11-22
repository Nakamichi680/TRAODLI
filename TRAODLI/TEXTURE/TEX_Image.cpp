#include "stdafx.h"
#include <wincodec.h>
#include "TEXTURE/TEX_Functions.h"

#pragma comment(lib, "windowscodecs.lib")
#pragma comment(lib, "ole32.lib")


namespace {

bool ReadFile (const string &filename, vector <uint8_t> &data)
{
	ifstream in(filename, ios::binary);
	if (!in.is_open())
		return false;
	data.assign(istreambuf_iterator<char>(in), istreambuf_iterator<char>());
	return true;
}


uint32_t U32 (const vector <uint8_t> &d, size_t o)
{
	return o + 4 <= d.size() ? (uint32_t)d[o] | (d[o + 1] << 8) | (d[o + 2] << 16) | ((uint32_t)d[o + 3] << 24) : 0;
}


/*------------------------------------------------------------------------------------------------------------------
TGA: tipi 2 (RGB), 3 (grigi), 10 e 11 (RLE), 8/15/16/24/32 bit, origine in basso o in alto (bit 5 del descrittore),
righe da destra a sinistra (bit 4).
------------------------------------------------------------------------------------------------------------------*/
bool LoadTGA (const vector <uint8_t> &d, TEX_IMAGE &image, string &error)
{
	if (d.size() < 18)
	{
		error = "file too short";
		return false;
	}
	unsigned int idLength = d[0], colorMap = d[1], type = d[2], bpp = d[16], desc = d[17];
	unsigned int width = d[12] | (d[13] << 8), height = d[14] | (d[15] << 8);
	if (colorMap || (type != 2 && type != 3 && type != 10 && type != 11) || width == 0 || height == 0)
	{
		error = "unsupported TGA type " + to_string(type) + (colorMap ? " (color map)" : "");
		return false;
	}
	bool gray = type == 3 || type == 11;
	unsigned int bytes = (bpp + 7) / 8;
	if ((gray && bpp != 8) || (!gray && bpp != 15 && bpp != 16 && bpp != 24 && bpp != 32))
	{
		error = "unsupported TGA depth " + to_string(bpp);
		return false;
	}
	size_t o = 18 + idLength;
	size_t count = (size_t)width * height;
	vector <uint8_t> pixels(count * bytes);
	if (type < 9)
	{
		if (o + pixels.size() > d.size())
		{
			error = "truncated TGA";
			return false;
		}
		memcpy(pixels.data(), &d[o], pixels.size());
	}
	else
		for (size_t p = 0; p < count;)
		{
			if (o >= d.size())
			{
				error = "truncated TGA";
				return false;
			}
			unsigned int header = d[o++], n = (header & 0x7F) + 1;
			if (header & 0x80)
			{
				if (o + bytes > d.size())
					return false;
				for (unsigned int k = 0; k < n && p < count; k++, p++)
					memcpy(&pixels[p * bytes], &d[o], bytes);
				o += bytes;
			}
			else
				for (unsigned int k = 0; k < n && p < count; k++, p++, o += bytes)
				{
					if (o + bytes > d.size())
						return false;
					memcpy(&pixels[p * bytes], &d[o], bytes);
				}
		}
	image.width = width;
	image.height = height;
	image.rgba.assign(count * 4, 255);
	bool top = (desc & 0x20) != 0, right = (desc & 0x10) != 0;
	for (unsigned int y = 0; y < height; y++)
		for (unsigned int x = 0; x < width; x++)
		{
			const uint8_t *s = &pixels[((size_t)y * width + x) * bytes];
			uint8_t *t = image.Pixel(right ? width - 1 - x : x, top ? y : height - 1 - y);
			if (gray)
				t[0] = t[1] = t[2] = s[0];
			else if (bytes == 2)
			{
				unsigned int v = s[0] | (s[1] << 8);
				t[0] = (uint8_t)(((v >> 10) & 31) * 255 / 31);
				t[1] = (uint8_t)(((v >> 5) & 31) * 255 / 31);
				t[2] = (uint8_t)((v & 31) * 255 / 31);
				t[3] = (bpp == 16 && (desc & 15) && !(v & 0x8000)) ? 0 : 255;
			}
			else
			{
				t[0] = s[2];
				t[1] = s[1];
				t[2] = s[0];
				if (bytes == 4)
					t[3] = s[3];
			}
		}
	return true;
}


unsigned int MaskShift (uint32_t mask)
{
	unsigned int s = 0;
	while (mask && !(mask & 1))
	{
		mask >>= 1;
		s++;
	}
	return s;
}


uint8_t MaskValue (uint32_t v, uint32_t mask)
{
	if (!mask)
		return 255;
	uint32_t m = mask >> MaskShift(mask);
	return (uint8_t)(((v & mask) >> MaskShift(mask)) * 255 / m);
}


/*------------------------------------------------------------------------------------------------------------------
DDS: primo livello. DXT1-DXT5 (anche DXT2/DXT4: alfa premoltiplicato, letto come DXT3/DXT5), BC4/BC5 (ATI1/ATI2,
BC4U/BC5U), non compressi con maschere (16/24/32 bit, luminanza, alfa), estensione DX10 con BC1-BC5 e RGBA/BGRA 8 bit.
------------------------------------------------------------------------------------------------------------------*/
bool LoadDDS (const vector <uint8_t> &d, TEX_IMAGE &image, string &error)
{
	if (d.size() < 128 || U32(d, 0) != 0x20534444)
	{
		error = "not a DDS file";
		return false;
	}
	unsigned int height = U32(d, 12), width = U32(d, 16);
	uint32_t pfFlags = U32(d, 80), fourcc = U32(d, 84), bits = U32(d, 88);
	uint32_t rmask = U32(d, 92), gmask = U32(d, 96), bmask = U32(d, 100), amask = U32(d, 104);
	size_t o = 128;
	enum { NONE, BC1, BC2, BC3, BC4, BC5, RGBA8, BGRA8, BGRX8, MASK } kind = NONE;
	if (pfFlags & 4)
	{
		switch (fourcc)
		{
		case 0x31545844: kind = BC1; break;									// DXT1
		case 0x32545844: case 0x33545844: kind = BC2; break;				// DXT2, DXT3
		case 0x34545844: case 0x35545844: kind = BC3; break;				// DXT4, DXT5
		case 0x31495441: case 0x55344342: kind = BC4; break;				// ATI1, BC4U
		case 0x32495441: case 0x55354342: kind = BC5; break;				// ATI2, BC5U
		case 0x30315844:													// DX10
		{
			uint32_t dxgi = U32(d, 128);
			o += 20;
			switch (dxgi)
			{
			case 70: case 71: case 72: kind = BC1; break;
			case 73: case 74: case 75: kind = BC2; break;
			case 76: case 77: case 78: kind = BC3; break;
			case 79: case 80: kind = BC4; break;
			case 82: case 83: kind = BC5; break;
			case 27: case 28: case 29: kind = RGBA8; break;
			case 87: case 90: case 91: kind = BGRA8; break;
			case 88: case 92: case 93: kind = BGRX8; break;
			default:
				error = "DXGI format " + to_string(dxgi) + " not supported (BC6H/BC7 and floating point formats are not read: save the texture as PNG, TGA or DXT1/DXT3/DXT5)";
				return false;
			}
			break;
		}
		default:
		{
			char text[5] = {(char)(fourcc & 0xFF), (char)((fourcc >> 8) & 0xFF), (char)((fourcc >> 16) & 0xFF), (char)(fourcc >> 24), 0};
			error = string("DDS format ") + text + " not supported";
			return false;
		}
		}
	}
	else if (pfFlags & (0x40 | 0x20000 | 0x2 | 0x80000))						// RGB, luminanza, alfa
		kind = MASK;
	if (kind == NONE || width == 0 || height == 0)
	{
		error = "unsupported DDS pixel format";
		return false;
	}
	image.width = width;
	image.height = height;
	image.rgba.assign((size_t)width * height * 4, 255);
	unsigned int bw = max(1u, (width + 3) / 4), bh = max(1u, (height + 3) / 4);
	if (kind == BC1 || kind == BC2 || kind == BC3)
	{
		uint32_t format = kind == BC1 ? TEX_DXT1 : kind == BC2 ? TEX_DXT3 : TEX_DXT5;
		if (o + TEX_LevelSize(format, width, height) > d.size())
		{
			error = "truncated DDS";
			return false;
		}
		TEX_DecodeDXT(format, &d[o], width, height, image);
		return true;
	}
	if (kind == BC4 || kind == BC5)
	{
		size_t size = kind == BC4 ? 8 : 16;
		if (o + bw * bh * size > d.size())
		{
			error = "truncated DDS";
			return false;
		}
		for (unsigned int by = 0; by < bh; by++)
			for (unsigned int bx = 0; bx < bw; bx++)
			{
				// Canale 1 (e 2 per BC5): stesso formato dell'alfa DXT5
				const uint8_t *b = &d[o + (by * bw + bx) * size];
				uint8_t c[2][16];
				for (int ch = 0; ch < (kind == BC4 ? 1 : 2); ch++)
				{
					uint8_t alpha[16];
					int a0 = b[8 * ch], a1 = b[8 * ch + 1], pal[8];
					pal[0] = a0;
					pal[1] = a1;
					if (a0 > a1)
						for (int i = 1; i < 7; i++)
							pal[1 + i] = ((7 - i) * a0 + i * a1) / 7;
					else
					{
						for (int i = 1; i < 5; i++)
							pal[1 + i] = ((5 - i) * a0 + i * a1) / 5;
						pal[6] = 0;
						pal[7] = 255;
					}
					uint64_t bitsv = 0;
					for (int i = 0; i < 6; i++)
						bitsv |= (uint64_t)b[8 * ch + 2 + i] << (8 * i);
					for (int i = 0; i < 16; i++)
						alpha[i] = (uint8_t)pal[(bitsv >> (3 * i)) & 7];
					memcpy(c[ch], alpha, 16);
				}
				for (int i = 0; i < 16; i++)
				{
					unsigned int x = bx * 4 + i % 4, y = by * 4 + i / 4;
					if (x >= width || y >= height)
						continue;
					uint8_t *p = image.Pixel(x, y);
					p[0] = c[0][i];
					p[1] = kind == BC4 ? c[0][i] : c[1][i];
					p[2] = kind == BC4 ? c[0][i] : 0;
				}
			}
		return true;
	}
	unsigned int bytes = (kind == MASK) ? (bits + 7) / 8 : 4;
	if (kind == MASK && (bytes < 1 || bytes > 4))
	{
		error = "unsupported DDS bit depth " + to_string(bits);
		return false;
	}
	if (o + (size_t)width * height * bytes > d.size())
	{
		error = "truncated DDS";
		return false;
	}
	for (unsigned int y = 0; y < height; y++)
		for (unsigned int x = 0; x < width; x++)
		{
			const uint8_t *s = &d[o + ((size_t)y * width + x) * bytes];
			uint8_t *p = image.Pixel(x, y);
			if (kind == RGBA8)
				memcpy(p, s, 4);
			else if (kind == BGRA8 || kind == BGRX8)
			{
				p[0] = s[2];	p[1] = s[1];	p[2] = s[0];	p[3] = kind == BGRA8 ? s[3] : 255;
			}
			else
			{
				uint32_t v = 0;
				for (unsigned int k = 0; k < bytes; k++)
					v |= (uint32_t)s[k] << (8 * k);
				if (pfFlags & 0x20000)											// Luminanza
					p[0] = p[1] = p[2] = MaskValue(v, rmask);
				else if (pfFlags & 0x40)
				{
					p[0] = MaskValue(v, rmask);
					p[1] = MaskValue(v, gmask);
					p[2] = MaskValue(v, bmask);
				}
				else
					p[0] = p[1] = p[2] = 255;
				p[3] = (pfFlags & 1) || (pfFlags & 2) ? MaskValue(v, amask) : 255;
			}
		}
	return true;
}


// PNG, BMP, JPEG, TIFF, GIF, ... con Windows Imaging Component (prima immagine), convertiti in RGBA 8 bit
bool LoadWIC (const string &filename, TEX_IMAGE &image, string &error)
{
	HRESULT init = CoInitializeEx(nullptr, COINIT_MULTITHREADED);
	IWICImagingFactory *factory = nullptr;
	IWICBitmapDecoder *decoder = nullptr;
	IWICBitmapFrameDecode *frame = nullptr;
	IWICBitmapSource *converted = nullptr;
	bool ok = false;
	int length = MultiByteToWideChar(CP_ACP, 0, filename.c_str(), -1, nullptr, 0);
	vector <wchar_t> wname(max(length, 1));
	MultiByteToWideChar(CP_ACP, 0, filename.c_str(), -1, wname.data(), length);
	if (FAILED(CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&factory))))
		error = "Windows Imaging Component not available";
	else if (FAILED(factory->CreateDecoderFromFilename(wname.data(), nullptr, GENERIC_READ, WICDecodeMetadataCacheOnDemand, &decoder)))
		error = "unsupported image format";
	else if (FAILED(decoder->GetFrame(0, &frame)) || FAILED(WICConvertBitmapSource(GUID_WICPixelFormat32bppRGBA, frame, &converted)))
		error = "cannot decode the image";
	else
	{
		UINT width = 0, height = 0;
		converted->GetSize(&width, &height);
		image.width = width;
		image.height = height;
		image.rgba.resize((size_t)width * height * 4);
		if (width && height && SUCCEEDED(converted->CopyPixels(nullptr, width * 4, (UINT)image.rgba.size(), image.rgba.data())))
			ok = true;
		else
			error = "cannot read the image pixels";
	}
	if (converted) converted->Release();
	if (frame) frame->Release();
	if (decoder) decoder->Release();
	if (factory) factory->Release();
	if (SUCCEEDED(init))
		CoUninitialize();
	return ok;
}

}		// namespace


bool TEX_Load (const string &filename, TEX_IMAGE &image, string &error)
{
	vector <uint8_t> data;
	if (!ReadFile(filename, data))
	{
		error = "file not found";
		return false;
	}
	string ext = filename.substr(filename.find_last_of('.') + 1);
	transform(ext.begin(), ext.end(), ext.begin(), ::tolower);
	if (data.size() >= 4 && U32(data, 0) == 0x20534444)
		return LoadDDS(data, image, error);
	if (ext == "tga")
		return LoadTGA(data, image, error);
	return LoadWIC(filename, image, error);
}


bool TEX_LoadDDSBlocks (const string &filename, uint32_t &fourcc, unsigned int &width, unsigned int &height, unsigned int &mips, vector <char> &data)
{
	vector <uint8_t> d;
	fourcc = 0;
	if (!ReadFile(filename, d) || d.size() < 128 || U32(d, 0) != 0x20534444 || !(U32(d, 80) & 4))
		return false;
	uint32_t f = U32(d, 84);
	size_t o = 128;
	if (f == 0x30315844)
	{
		uint32_t dxgi = U32(d, 128);
		f = (dxgi >= 70 && dxgi <= 72) ? TEX_DXT1 : (dxgi >= 73 && dxgi <= 75) ? TEX_DXT3 : (dxgi >= 76 && dxgi <= 78) ? TEX_DXT5 : 0;
		o += 20;
	}
	if (f != TEX_DXT1 && f != TEX_DXT3 && f != TEX_DXT5)
		return false;
	fourcc = f;
	height = U32(d, 12);
	width = U32(d, 16);
	mips = max(1u, U32(d, 28));
	data.assign(d.begin() + o, d.end());
	return true;
}


void TEX_FlipVertical (TEX_IMAGE &image)
{
	size_t row = (size_t)image.width * 4;
	for (unsigned int y = 0; y < image.height / 2; y++)
		swap_ranges(image.rgba.begin() + y * row, image.rgba.begin() + (y + 1) * row, image.rgba.begin() + (image.height - 1 - y) * row);
}


TEX_IMAGE TEX_Resize (const TEX_IMAGE &image, unsigned int width, unsigned int height)
{
	TEX_IMAGE out;
	out.width = width;
	out.height = height;
	out.rgba.resize((size_t)width * height * 4);
	for (unsigned int y = 0; y < height; y++)
		for (unsigned int x = 0; x < width; x++)
		{
			float fx = max(0.0f, (x + 0.5f) * image.width / width - 0.5f), fy = max(0.0f, (y + 0.5f) * image.height / height - 0.5f);
			unsigned int x0 = min((unsigned int)fx, image.width - 1), y0 = min((unsigned int)fy, image.height - 1);
			unsigned int x1 = min(x0 + 1, image.width - 1), y1 = min(y0 + 1, image.height - 1);
			float ax = fx - x0, ay = fy - y0;
			for (int k = 0; k < 4; k++)
			{
				float v = (1 - ay) * ((1 - ax) * image.Pixel(x0, y0)[k] + ax * image.Pixel(x1, y0)[k]) + ay * ((1 - ax) * image.Pixel(x0, y1)[k] + ax * image.Pixel(x1, y1)[k]);
				out.Pixel(x, y)[k] = (uint8_t)min(255.0f, v + 0.5f);
			}
		}
	return out;
}


TEX_IMAGE TEX_HalfSize (const TEX_IMAGE &image)
{
	TEX_IMAGE out;
	out.width = max(1u, image.width / 2);
	out.height = max(1u, image.height / 2);
	out.rgba.resize((size_t)out.width * out.height * 4);
	for (unsigned int y = 0; y < out.height; y++)
		for (unsigned int x = 0; x < out.width; x++)
			for (int k = 0; k < 4; k++)
			{
				unsigned int s = 0;
				for (int dy = 0; dy < 2; dy++)
					for (int dx = 0; dx < 2; dx++)
						s += image.Pixel(min(2 * x + dx, image.width - 1), min(2 * y + dy, image.height - 1))[k];
				out.Pixel(x, y)[k] = (uint8_t)((s + 2) / 4);
			}
	return out;
}


bool TEX_IsPowerOfTwo (unsigned int v)
{
	return v && !(v & (v - 1));
}


unsigned int TEX_NextPowerOfTwo (unsigned int v)
{
	unsigned int p = 1;
	while (p < v && p < 0x80000000u)
		p <<= 1;
	return (p > v && p - v > v - p / 2) ? p / 2 : p;				// Potenza di 2 piu' vicina
}
