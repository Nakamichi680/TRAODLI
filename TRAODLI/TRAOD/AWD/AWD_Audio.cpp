#include "stdafx.h"
#include "TRAOD/AWD/AWD_Audio.h"
#include "TRAOD/CLZ/CLZ_Functions.h"
#include <set>
#include <functional>


namespace {

// ---- Interi big endian ---------------------------------------------------------------------------------------------------------------------------

uint32_t BE32 (const uint8_t *p) { return ((uint32_t)p[0] << 24) | ((uint32_t)p[1] << 16) | ((uint32_t)p[2] << 8) | p[3]; }
void PutBE32 (vector <uint8_t> &v, uint32_t x) { v.push_back((uint8_t)(x >> 24)); v.push_back((uint8_t)(x >> 16)); v.push_back((uint8_t)(x >> 8)); v.push_back((uint8_t)x); }
void SetBE32 (uint8_t *p, uint32_t x) { p[0] = (uint8_t)(x >> 24); p[1] = (uint8_t)(x >> 16); p[2] = (uint8_t)(x >> 8); p[3] = (uint8_t)x; }


// ---- Inflate (RFC 1951) ----------------------------------------------------------------------------------------------------------------------------

struct HUFFMAN { uint16_t count[16], symbol[288]; };

struct INFLATE
{
	const uint8_t *in; size_t size, pos = 0; uint32_t bits = 0; int nbits = 0; vector <uint8_t> &out; bool error = false;
	INFLATE (const uint8_t *i, size_t s, vector <uint8_t> &o) : in(i), size(s), out(o) {}
	int Bits (int n)
	{
		while (nbits < n)
		{
			if (pos >= size) { error = true; return 0; }
			bits |= (uint32_t)in[pos++] << nbits;
			nbits += 8;
		}
		int v = bits & ((1u << n) - 1);
		bits >>= n; nbits -= n;
		return v;
	}
	static void Build (HUFFMAN &h, const uint8_t *length, int n)
	{
		memset(h.count, 0, sizeof(h.count));
		for (int i = 0; i < n; i++) h.count[length[i]]++;
		uint16_t offs[16]; offs[1] = 0;
		for (int i = 1; i < 15; i++) offs[i + 1] = offs[i] + h.count[i];
		for (int i = 0; i < n; i++) if (length[i]) h.symbol[offs[length[i]]++] = (uint16_t)i;
	}
	int Decode (const HUFFMAN &h)
	{
		int code = 0, first = 0, index = 0;
		for (int len = 1; len <= 15; len++)
		{
			code |= Bits(1);
			if (error) return -1;
			int count = h.count[len];
			if (code - count < first) return h.symbol[index + (code - first)];
			index += count; first += count; first <<= 1; code <<= 1;
		}
		error = true;
		return -1;
	}
	bool Codes (const HUFFMAN &lit, const HUFFMAN &dist)
	{
		static const uint16_t LB[29] = {3, 4, 5, 6, 7, 8, 9, 10, 11, 13, 15, 17, 19, 23, 27, 31, 35, 43, 51, 59, 67, 83, 99, 115, 131, 163, 195, 227, 258};
		static const uint16_t LE[29] = {0, 0, 0, 0, 0, 0, 0, 0, 1, 1, 1, 1, 2, 2, 2, 2, 3, 3, 3, 3, 4, 4, 4, 4, 5, 5, 5, 5, 0};
		static const uint16_t DB[30] = {1, 2, 3, 4, 5, 7, 9, 13, 17, 25, 33, 49, 65, 97, 129, 193, 257, 385, 513, 769, 1025, 1537, 2049, 3073, 4097, 6145, 8193, 12289, 16385, 24577};
		static const uint16_t DE[30] = {0, 0, 0, 0, 1, 1, 2, 2, 3, 3, 4, 4, 5, 5, 6, 6, 7, 7, 8, 8, 9, 9, 10, 10, 11, 11, 12, 12, 13, 13};
		for (;;)
		{
			int s = Decode(lit);
			if (error || s < 0) return false;
			if (s < 256) out.push_back((uint8_t)s);
			else if (s == 256) return true;
			else
			{
				s -= 257;
				if (s >= 29) return false;
				int len = LB[s] + Bits(LE[s]);
				int d = Decode(dist);
				if (error || d < 0 || d >= 30) return false;
				size_t back = DB[d] + Bits(DE[d]);
				if (error || back > out.size()) return false;
				for (int i = 0; i < len; i++) out.push_back(out[out.size() - back]);
			}
		}
	}
	bool Run ()
	{
		int last;
		do
		{
			last = Bits(1);
			int type = Bits(2);
			if (error) return false;
			if (type == 0)
			{
				bits = 0; nbits = 0;
				if (pos + 4 > size) return false;
				unsigned len = in[pos] | (in[pos + 1] << 8);
				pos += 4;
				if (pos + len > size) return false;
				out.insert(out.end(), in + pos, in + pos + len);
				pos += len;
			}
			else if (type == 1)
			{
				uint8_t l[288]; HUFFMAN lit, dist;
				for (int i = 0; i < 144; i++) l[i] = 8;
				for (int i = 144; i < 256; i++) l[i] = 9;
				for (int i = 256; i < 280; i++) l[i] = 7;
				for (int i = 280; i < 288; i++) l[i] = 8;
				Build(lit, l, 288);
				for (int i = 0; i < 30; i++) l[i] = 5;
				Build(dist, l, 30);
				if (!Codes(lit, dist)) return false;
			}
			else if (type == 2)
			{
				int nlen = Bits(5) + 257, ndist = Bits(5) + 1, ncode = Bits(4) + 4;
				static const uint8_t order[19] = {16, 17, 18, 0, 8, 7, 9, 6, 10, 5, 11, 4, 12, 3, 13, 2, 14, 1, 15};
				uint8_t lengths[320] = {};
				for (int i = 0; i < ncode; i++) lengths[order[i]] = (uint8_t)Bits(3);
				if (error || nlen > 286 || ndist > 30) return false;
				HUFFMAN lencode; Build(lencode, lengths, 19);
				uint8_t all[320] = {};
				int index = 0;
				while (index < nlen + ndist)
				{
					int sym = Decode(lencode);
					if (error || sym < 0) return false;
					if (sym < 16) all[index++] = (uint8_t)sym;
					else
					{
						int len = 0, rep;
						if (sym == 16) { if (index == 0) return false; len = all[index - 1]; rep = 3 + Bits(2); }
						else if (sym == 17) rep = 3 + Bits(3);
						else rep = 11 + Bits(7);
						if (index + rep > nlen + ndist) return false;
						while (rep--) all[index++] = (uint8_t)len;
					}
				}
				HUFFMAN lit, dist; Build(lit, all, nlen); Build(dist, all + nlen, ndist);
				if (!Codes(lit, dist)) return false;
			}
			else return false;
		}
		while (!last);
		return true;
	}
};


// ---- File e cartelle -------------------------------------------------------------------------------------------------------------------------------

bool ReadFileBytes (const string &path, vector <uint8_t> &data)
{
	ifstream in(path, ios::binary);
	if (!in)
		return false;
	in.seekg(0, ios::end);
	size_t size = (size_t)in.tellg();
	in.seekg(0);
	data.resize(size);
	if (size)
		in.read((char*)data.data(), size);
	return !!in;
}


void MakeFolders (const string &path)								// Crea la cartella e le cartelle sopra
{
	for (size_t i = 3; i < path.size(); i++)
		if (path[i] == '\\' || path[i] == '/')
			CreateDirectoryA(path.substr(0, i).c_str(), nullptr);
	CreateDirectoryA(path.c_str(), nullptr);
}


bool WriteFileBytes (const string &path, const void *data, size_t size)
{
	size_t cut = path.find_last_of("\\/");
	if (cut != string::npos)
		MakeFolders(path.substr(0, cut));
	ofstream out(path, ios::binary);
	out.write((const char*)data, size);
	return !!out;
}


string Hex32 (uint32_t x);
string Hex (const uint8_t *p, size_t n)
{
	static const char *d = "0123456789ABCDEF";
	string s;
	s.reserve(2 * n);
	for (size_t i = 0; i < n; i++) { s += d[p[i] >> 4]; s += d[p[i] & 15]; }
	return s;
}


string Hex32 (uint32_t x) { uint8_t b[4] = {(uint8_t)(x >> 24), (uint8_t)(x >> 16), (uint8_t)(x >> 8), (uint8_t)x}; return Hex(b, 4); }


bool UnHex (const string &s, vector <uint8_t> &out)
{
	out.clear();
	auto V = [](char c) { return c >= '0' && c <= '9' ? c - '0' : c >= 'A' && c <= 'F' ? c - 'A' + 10 : c >= 'a' && c <= 'f' ? c - 'a' + 10 : -1; };
	if (s.size() % 2)
		return false;
	for (size_t i = 0; i < s.size(); i += 2)
	{
		int a = V(s[i]), b = V(s[i + 1]);
		if (a < 0 || b < 0)
			return false;
		out.push_back((uint8_t)(a * 16 + b));
	}
	return true;
}


vector <string> Split (const string &s, char c)
{
	vector <string> v;
	size_t a = 0;
	for (;;)
	{
		size_t b = s.find(c, a);
		v.push_back(s.substr(a, b == string::npos ? string::npos : b - a));
		if (b == string::npos)
			break;
		a = b + 1;
	}
	return v;
}


string Upper (string s) { for (char &c : s) c = (char)toupper((unsigned char)c); return s; }

bool EndsWith (const string &s, const char *suffix) { size_t n = strlen(suffix); return s.size() >= n && _stricmp(s.c_str() + s.size() - n, suffix) == 0; }


// ---- ADPCM -----------------------------------------------------------------------------------------------------------------------------------------

const int STEP[89] = {7, 8, 9, 10, 11, 12, 13, 14, 16, 17, 19, 21, 23, 25, 28, 31, 34, 37, 41, 45, 50, 55, 60, 66, 73, 80, 88, 97, 107, 118, 130, 143, 157, 173, 190, 209, 230, 253, 279, 307, 337, 371, 408, 449, 494, 544, 598, 658, 724, 796, 876, 963, 1060, 1166, 1282, 1411, 1552, 1707, 1878, 2066, 2272, 2499, 2749, 3024, 3327, 3660, 4026, 4428, 4871, 5358, 5894, 6484, 7132, 7845, 8630, 9493, 10442, 11487, 12635, 13899, 15289, 16818, 18500, 20350, 22385, 24623, 27086, 29794, 32767};
const int INDEX[16] = {-1, -1, -1, -1, 2, 4, 6, 8, -1, -1, -1, -1, 2, 4, 6, 8};

struct ADPCM_STATE
{
	int pred = 0, index = 0;
	int Decode (int nibble)											// Come Sound_Convert_ADPCM_To_16Bit* del gioco: differenza = passo * (nibble & 7) >> 2
	{
		int step = STEP[index];
		index = max(0, min(88, index + INDEX[nibble]));
		int d = (step * (nibble & 7)) >> 2;
		pred = max(-32768, min(32767, (nibble & 8) ? pred - d : pred + d));
		return pred;
	}
	int Encode (int target)											// Nibble il cui risultato e' piu' vicino al campione (a pari merito quello piu' basso)
	{
		int step = STEP[index], best = 0, best_error = 1 << 30;
		for (int n = 0; n < 16; n++)
		{
			int d = (step * (n & 7)) >> 2, p = max(-32768, min(32767, (n & 8) ? pred - d : pred + d)), e = abs(p - target);
			if (e < best_error) { best_error = e; best = n; }
		}
		Decode(best);
		return best;
	}
};

}		// namespace


void AWD_DecodeMono (const uint8_t *data, size_t size, vector <int16_t> &pcm)
{
	ADPCM_STATE s;
	pcm.resize(size * 2);
	for (size_t i = 0; i < size; i++)
	{
		pcm[2 * i] = (int16_t)s.Decode(data[i] & 15);							// Mono: prima il nibble BASSO (come Sound_Convert_ADPCM_To_16BitMono del gioco)
		pcm[2 * i + 1] = (int16_t)s.Decode(data[i] >> 4);
	}
}


void AWD_DecodeStereo (const uint8_t *data, size_t size, vector <int16_t> &pcm)
{
	ADPCM_STATE l, r;
	pcm.resize(size * 2);
	for (size_t i = 0; i < size; i++)
	{
		pcm[2 * i] = (int16_t)l.Decode(data[i] >> 4);
		pcm[2 * i + 1] = (int16_t)r.Decode(data[i] & 15);
	}
}


void AWD_EncodeMono (const vector <int16_t> &pcm, vector <uint8_t> &data)
{
	ADPCM_STATE s;
	data.clear();
	for (size_t i = 0; i < pcm.size(); i += 2)
	{
		int lo = s.Encode(pcm[i]), hi = s.Encode(i + 1 < pcm.size() ? pcm[i + 1] : pcm[i]);		// Il primo campione nel nibble basso
		data.push_back((uint8_t)((hi << 4) | lo));
	}
}


void AWD_EncodeStereo (const vector <int16_t> &pcm, vector <uint8_t> &data)
{
	ADPCM_STATE l, r;
	data.clear();
	for (size_t i = 0; i + 1 < pcm.size(); i += 2)
	{
		int hi = l.Encode(pcm[i]), lo = r.Encode(pcm[i + 1]);
		data.push_back((uint8_t)((hi << 4) | lo));
	}
}


uint32_t AWD_Crc32 (const void *data, size_t size)
{
	static uint32_t table[256];
	if (!table[1])
		for (uint32_t i = 0; i < 256; i++)
		{
			uint32_t c = i;
			for (int k = 0; k < 8; k++)
				c = (c & 1) ? 0xEDB88320u ^ (c >> 1) : c >> 1;
			table[i] = c;
		}
	uint32_t crc = 0xFFFFFFFFu;
	for (size_t i = 0; i < size; i++)
		crc = table[(crc ^ ((const uint8_t*)data)[i]) & 255] ^ (crc >> 8);
	return ~crc;
}


namespace {

const uint16_t FORMAT_AWD_ADPCM = 0xAD01;							// Formato privato: ADPCM del gioco (nessun lettore esterno lo conosce)

struct WAVFILE { int tag = 0, channels = 0, rate = 0, bits = 0; vector <uint8_t> data; };

bool ReadWav (const string &path, WAVFILE &w)
{
	vector <uint8_t> f;
	if (!ReadFileBytes(path, f) || f.size() < 44 || memcmp(f.data(), "RIFF", 4) || memcmp(&f[8], "WAVE", 4))
		return false;
	bool have_fmt = false;
	size_t p = 12;
	while (p + 8 <= f.size())
	{
		uint32_t len = f[p + 4] | (f[p + 5] << 8) | (f[p + 6] << 16) | ((uint32_t)f[p + 7] << 24);
		if (!memcmp(&f[p], "fmt ", 4) && p + 8 + 16 <= f.size())
		{
			w.tag = f[p + 8] | (f[p + 9] << 8);
			w.channels = f[p + 10] | (f[p + 11] << 8);
			w.rate = f[p + 12] | (f[p + 13] << 8) | (f[p + 14] << 16) | (f[p + 15] << 24);
			w.bits = f[p + 22] | (f[p + 23] << 8);
			have_fmt = true;
		}
		else if (!memcmp(&f[p], "data", 4) && have_fmt)
		{
			size_t n = min((size_t)len, f.size() - p - 8);
			w.data.assign(f.begin() + p + 8, f.begin() + p + 8 + n);
			return w.channels == 1 || w.channels == 2;
		}
		p += 8 + len + (len & 1);
	}
	return false;
}


void Convert (vector <int16_t> &pcm, int from, int to)						// Mono <-> stereo
{
	if (from == to || !to)
		return;
	if (from == 2)
	{
		vector <int16_t> mono(pcm.size() / 2);
		for (size_t i = 0; i < mono.size(); i++)
			mono[i] = (int16_t)((pcm[2 * i] + pcm[2 * i + 1]) / 2);
		pcm.swap(mono);
	}
	else
	{
		vector <int16_t> st(pcm.size() * 2);
		for (size_t i = 0; i < pcm.size(); i++)
			st[2 * i] = st[2 * i + 1] = pcm[i];
		pcm.swap(st);
	}
}

}		// namespace


bool WAV_Write (const string &path, int channels, int rate, const vector <int16_t> &pcm)
{
	vector <uint8_t> f;
	auto Put32 = [&](uint32_t x) { for (int i = 0; i < 4; i++) f.push_back((uint8_t)(x >> (8 * i))); };
	auto Put16 = [&](uint16_t x) { f.push_back((uint8_t)x); f.push_back((uint8_t)(x >> 8)); };
	uint32_t bytes = (uint32_t)(pcm.size() * 2);
	f.insert(f.end(), {'R', 'I', 'F', 'F'}); Put32(36 + bytes); f.insert(f.end(), {'W', 'A', 'V', 'E', 'f', 'm', 't', ' '});
	Put32(16); Put16(1); Put16((uint16_t)channels); Put32(rate); Put32(rate * channels * 2); Put16((uint16_t)(channels * 2)); Put16(16);
	f.insert(f.end(), {'d', 'a', 't', 'a'}); Put32(bytes);
	size_t at = f.size();
	f.resize(at + bytes);
	if (bytes)
		memcpy(&f[at], pcm.data(), bytes);
	return WriteFileBytes(path, f.data(), f.size());
}


bool WAV_Read (const string &path, int &channels, int &rate, vector <int16_t> &pcm)
{
	WAVFILE w;
	if (!ReadWav(path, w) || w.tag != 1 || w.bits != 16)
		return false;
	channels = w.channels;
	rate = w.rate;
	pcm.resize(w.data.size() / 2);
	if (!pcm.empty())
		memcpy(pcm.data(), w.data.data(), pcm.size() * 2);
	return true;
}


bool WAV_WriteAdpcm (const string &path, int channels, int rate, const vector <uint8_t> &adpcm)
{
	vector <uint8_t> f;
	auto Put32 = [&](uint32_t x) { for (int i = 0; i < 4; i++) f.push_back((uint8_t)(x >> (8 * i))); };
	auto Put16 = [&](uint16_t x) { f.push_back((uint8_t)x); f.push_back((uint8_t)(x >> 8)); };
	uint32_t bytes = (uint32_t)adpcm.size(), frames = channels == 2 ? bytes : bytes * 2;
	f.insert(f.end(), {'R', 'I', 'F', 'F'}); Put32(0); f.insert(f.end(), {'W', 'A', 'V', 'E', 'f', 'm', 't', ' '});
	Put32(18); Put16(FORMAT_AWD_ADPCM); Put16((uint16_t)channels); Put32(rate); Put32(channels == 2 ? rate : rate / 2); Put16(1); Put16(4); Put16(0);
	f.insert(f.end(), {'f', 'a', 'c', 't'}); Put32(4); Put32(frames);
	f.insert(f.end(), {'d', 'a', 't', 'a'}); Put32(bytes);
	f.insert(f.end(), adpcm.begin(), adpcm.end());
	if (bytes & 1)
		f.push_back(0);
	uint32_t riff = (uint32_t)f.size() - 8;
	for (int i = 0; i < 4; i++)
		f[4 + i] = (uint8_t)(riff >> (8 * i));
	return WriteFileBytes(path, f.data(), f.size());
}


bool WAV_ReadAdpcm (const string &path, int &channels, int &rate, vector <uint8_t> &adpcm)
{
	WAVFILE w;
	if (!ReadWav(path, w) || w.tag != FORMAT_AWD_ADPCM)
		return false;
	channels = w.channels;
	rate = w.rate;
	adpcm.swap(w.data);
	return true;
}


bool AWD_ReadSound (const string &path, int wanted_channels, int &channels, int &rate, vector <uint8_t> &adpcm)
{
	WAVFILE w;
	if (!ReadWav(path, w))
		return false;
	vector <int16_t> pcm;
	if (w.tag == FORMAT_AWD_ADPCM)
	{
		channels = w.channels;
		rate = w.rate;
		if (!wanted_channels || wanted_channels == channels)
		{
			adpcm.swap(w.data);
			return true;
		}
		if (channels == 2) AWD_DecodeStereo(w.data.data(), w.data.size(), pcm); else AWD_DecodeMono(w.data.data(), w.data.size(), pcm);
	}
	else if (w.tag == 1 && w.bits == 16)
	{
		channels = w.channels;
		rate = w.rate;
		pcm.resize(w.data.size() / 2);
		if (!pcm.empty())
			memcpy(pcm.data(), w.data.data(), pcm.size() * 2);
	}
	else
		return false;
	if (wanted_channels && wanted_channels != channels)
	{
		Convert(pcm, channels, wanted_channels);
		channels = wanted_channels;
	}
	if (channels == 2) AWD_EncodeStereo(pcm, adpcm); else AWD_EncodeMono(pcm, adpcm);
	return true;
}


bool AWD_DecodeFile (const string &path, int &channels, int &rate, vector <int16_t> &pcm)
{
	WAVFILE w;
	if (!ReadWav(path, w))
		return false;
	channels = w.channels;
	rate = w.rate;
	if (w.tag == FORMAT_AWD_ADPCM)
	{
		if (channels == 2) AWD_DecodeStereo(w.data.data(), w.data.size(), pcm); else AWD_DecodeMono(w.data.data(), w.data.size(), pcm);
		return true;
	}
	if (w.tag != 1 || w.bits != 16)
		return false;
	pcm.resize(w.data.size() / 2);
	if (!pcm.empty())
		memcpy(pcm.data(), w.data.data(), pcm.size() * 2);
	return true;
}


bool AWD_ImportWav (const string &source, const string &dest, int wanted_channels, int &channels, int &rate)
{
	vector <uint8_t> adpcm;
	return AWD_ReadSound(source, wanted_channels, channels, rate, adpcm) && WAV_WriteAdpcm(dest, channels, rate, adpcm);
}


// ---- Archivio --------------------------------------------------------------------------------------------------------------------------------------

bool AWD_Read (const string &path, vector <AWD_ENTRY> &entries, string &error)
{
	vector <uint8_t> file, raw;
	if (!ReadFileBytes(path, file) || file.size() < 12)
	{
		error = "cannot read " + path;
		return false;
	}
	if (memcmp(file.data(), "AWAD", 4) == 0)
		raw.swap(file);
	else
	{
		INFLATE inf(file.data() + 6, file.size() - 6, raw);							// 4 byte di dimensione + 2 di intestazione zlib, poi deflate
		if (file.size() < 8 || !inf.Run())
		{
			error = "the file is neither an AWAD archive nor a .CLZ (zlib) of one";
			return false;
		}
	}
	if (raw.size() < 8 || memcmp(raw.data(), "AWAD", 4))
	{
		error = "no AWAD signature";
		return false;
	}
	uint32_t n = BE32(&raw[4]);
	if (n > 64 || 8 + 28 * (size_t)n > raw.size())
	{
		error = "invalid number of entries";
		return false;
	}
	entries.clear();
	for (uint32_t i = 0; i < n; i++)
	{
		const uint8_t *e = &raw[8 + 28 * i];
		AWD_ENTRY a;
		memcpy(a.raw_name, e, 16);
		a.name = string((const char*)e, strnlen((const char*)e, 16));
		uint32_t length = BE32(e + 16), offset = BE32(e + 20);
		a.language = BE32(e + 24);
		if ((uint64_t)offset + length > raw.size())
		{
			error = "entry " + a.name + " goes beyond the end of the file";
			return false;
		}
		a.data.assign(raw.begin() + offset, raw.begin() + offset + length);
		entries.push_back(move(a));
	}
	return true;
}


vector <uint8_t> AWD_Pack (const vector <AWD_ENTRY> &entries)
{
	vector <uint8_t> f = {'A', 'W', 'A', 'D'};
	PutBE32(f, (uint32_t)entries.size());
	size_t cursor = 8 + 28 * entries.size() + 4;										// Dopo la tabella 4 byte a zero
	vector <size_t> offsets;
	for (const AWD_ENTRY &a : entries)
	{
		offsets.push_back(cursor);
		cursor = (cursor + a.data.size() + 3) & ~(size_t)3;
	}
	for (size_t i = 0; i < entries.size(); i++)
	{
		f.insert(f.end(), entries[i].raw_name, entries[i].raw_name + 16);
		PutBE32(f, (uint32_t)entries[i].data.size());
		PutBE32(f, (uint32_t)offsets[i]);
		PutBE32(f, entries[i].language);
	}
	f.resize(cursor, 0);
	for (size_t i = 0; i < entries.size(); i++)
		if (!entries[i].data.empty())
			memcpy(&f[offsets[i]], entries[i].data.data(), entries[i].data.size());
	return f;
}


bool AWD_Write (const vector <AWD_ENTRY> &entries, const string &path, bool clz, string &error)
{
	vector <uint8_t> f = AWD_Pack(entries);
	if (clz)
	{
		vector <char> in(f.begin(), f.end()), out;
		if (!CLZ_Compress(in, out))
		{
			error = "compression failed";
			return false;
		}
		if (!WriteFileBytes(path, out.data(), out.size()))
		{
			error = "cannot write " + path;
			return false;
		}
		return true;
	}
	if (!WriteFileBytes(path, f.data(), f.size()))
	{
		error = "cannot write " + path;
		return false;
	}
	return true;
}


// ---- Estrazione / ricostruzione ----------------------------------------------------------------------------------------------------------------------

namespace {

struct CHUNK { string tag; vector <uint8_t> payload; };

bool ParseChunks (const vector <uint8_t> &aob, vector <CHUNK> &chunks, string &error)
{
	size_t p = 0;
	while (p + 8 <= aob.size())
	{
		uint32_t len = BE32(&aob[p + 4]);
		if (p + 8 + len > aob.size())
		{
			error = "AOB chunk beyond the end";
			return false;
		}
		CHUNK c;
		c.tag.assign((const char*)&aob[p], 4);
		c.payload.assign(aob.begin() + p + 8, aob.begin() + p + 8 + len);
		chunks.push_back(move(c));
		p += 8 + len;
	}
	return p == aob.size();
}


// Posizione dei campi di un SMPL dopo l'intestazione (id, volume, "EX" + lunghezza + nome): -1 se il blocco e' troppo corto
int SmplBase (const vector <uint8_t> &pay)
{
	if (pay.size() < 9)
		return -1;
	size_t o = 5;
	if (pay[o] == 'E' && pay[o + 1] == 'X')
		o += 3 + pay[o + 2];
	return o + 32 <= pay.size() ? (int)o : -1;
}


string FileFor (const char *folder, uint32_t id, set <string> &used, const char *ext)
{
	char buf[64];
	snprintf(buf, sizeof(buf), "%06X", id);
	string name = buf;
	for (int n = 2; used.count(string(folder) + "\\" + name + ext); n++)
		name = string(buf) + "_" + to_string(n);
	used.insert(string(folder) + "\\" + name + ext);
	return string(folder) + "\\" + name + ext;
}

}		// namespace


bool AWD_Extract (const string &awd_path, const string &audio_folder, string &text, string &error, const AWD_PROGRESS &progress)
{
	vector <AWD_ENTRY> entries;
	if (!AWD_Read(awd_path, entries, error))
		return false;
	const AWD_ENTRY *aob = nullptr, *srd = nullptr, *sti = nullptr, *std_ = nullptr, *scd = nullptr;
	for (const AWD_ENTRY &e : entries)
	{
		if (EndsWith(e.name, ".AOB")) aob = &e;
		else if (EndsWith(e.name, ".SRD")) srd = &e;
		else if (EndsWith(e.name, ".STI")) sti = &e;
		else if (EndsWith(e.name, ".STD")) std_ = &e;
		else if (EndsWith(e.name, ".SCD")) scd = &e;
		else
		{
			error = "unknown part in the archive: " + e.name;
			return false;
		}
	}
	if (!aob || !srd || !sti || !std_ || !scd || entries.size() != 5)
	{
		error = "the archive does not have the five parts AOB, SRD, STI, STD, SCD";
		return false;
	}
	vector <CHUNK> chunks;
	if (!ParseChunks(aob->data, chunks, error) || srd->data.size() < 8 || memcmp(srd->data.data(), "SMPD", 4) || sti->data.size() < 8 || memcmp(sti->data.data(), "STRI", 4))
	{
		if (error.empty())
			error = "unexpected layout of the AOB / SRD / STI parts";
		return false;
	}
	string base = awd_path.substr(awd_path.find_last_of("\\/") + 1);
	ostringstream out;
	out << "TRAODAUDIO 2\nSOURCE " << base << "\n";
	for (const AWD_ENTRY &e : entries)
		out << "ENTRY " << e.name << "|" << Hex(e.raw_name, 16) << "|" << Hex32(e.language) << "\n";
	out << "SRDHEADER " << Hex(&srd->data[4], 4) << "\n";

	struct INFO { int channels = 1, rate = 22050; };
	map <uint32_t, INFO> infos;															// Per gli stream: canali e frequenza dall'SMPL con lo stesso id
	for (const CHUNK &c : chunks)
	{
		int b = c.tag == "SMPL" ? SmplBase(c.payload) : -1;
		if (b < 0 || c.payload[b + 12] != 2)
			continue;
		uint32_t id = BE32(&c.payload[0]), rate = BE32(&c.payload[b]);
		if (!infos.count(id))
			infos[id] = {c.payload[b + 14] == 2 ? 2 : 1, rate >= 4000 && rate <= 96000 ? (int)rate : 22050};
	}
	set <string> used;
	size_t done = 0, total = chunks.size() + BE32(&sti->data[4]);
	auto Save = [&](const char *folder, uint32_t id, const uint8_t *adpcm, size_t size, int channels, int rate, string &file, uint32_t &crc) -> bool
	{
		file = FileFor(folder, id, used, ".wav");
		crc = AWD_Crc32(adpcm, size);
		return WAV_WriteAdpcm(audio_folder + "\\" + file, channels, rate, vector <uint8_t> (adpcm, adpcm + size));
	};
	for (const CHUNK &c : chunks)
	{
		if (progress && (done++ % 16) == 0)
			progress("Extracting the catalogue", 0.5f * done / total);
		if (c.tag != "SMPL")
		{
			out << c.tag << " " << Hex(c.payload.data(), c.payload.size()) << "\n";
			continue;
		}
		vector <uint8_t> pay = c.payload;
		int b = SmplBase(pay);
		string file = "-";
		uint32_t crc = 0;
		if (b >= 0)
		{
			uint32_t off = BE32(&pay[b + 24]), len = BE32(&pay[b + 28]);
			if (off != 0xFFFFFFFFu && len > 0)
			{
				if ((uint64_t)off + len > srd->data.size())
				{
					error = "a sample goes beyond the end of the SRD part";
					return false;
				}
				int ch = pay[b + 14] == 2 ? 2 : 1, rate = (int)BE32(&pay[b]);
				if (!Save("Samples", BE32(&pay[0]), &srd->data[off], len, ch, rate >= 4000 && rate <= 96000 ? rate : 22050, file, crc))
				{
					error = "cannot write the sample files in " + audio_folder;
					return false;
				}
				SetBE32(&pay[b + 24], 0);
				SetBE32(&pay[b + 28], 0);
			}
			else if (off != 0xFFFFFFFFu)
				SetBE32(&pay[b + 24], 0);												// Vuoto: la posizione si ricalcola
		}
		out << "SMPL " << Hex(pay.data(), pay.size()) << "|" << file << "|" << Hex32(crc) << "\n";
	}
	uint32_t count = BE32(&sti->data[4]);
	if (8 + 12 * (size_t)count > sti->data.size())
	{
		error = "invalid STI table";
		return false;
	}
	for (uint32_t i = 0; i < count; i++)
	{
		if (progress && (done++ % 4) == 0)
			progress("Extracting the streams", 0.5f + 0.5f * (done - chunks.size()) / (count ? count : 1));
		const uint8_t *e = &sti->data[8 + 12 * i];
		uint32_t id = BE32(e), off = BE32(e + 4), size = BE32(e + 8);
		bool long_stream = (size & 0x80000000u) != 0;
		size &= 0x7FFFFFFFu;
		const AWD_ENTRY *src = long_stream ? scd : std_;
		if ((uint64_t)off + size > src->data.size())
		{
			error = "a stream goes beyond the end of its part";
			return false;
		}
		INFO info = infos.count(id) ? infos[id] : INFO();
		string file;
		uint32_t crc = 0;
		if (!Save(long_stream ? "Music" : "Streams", id, &src->data[off], size, info.channels, info.rate, file, crc))
		{
			error = "cannot write the stream files in " + audio_folder;
			return false;
		}
		char head[32];
		snprintf(head, sizeof(head), "STREAM %X|%s|", id, long_stream ? "SCD" : "STD");
		out << head << file << "|" << Hex32(crc) << "\n";
	}
	text = out.str();
	if (progress)
		progress("Done", 1.0f);
	return true;
}


bool AWD_Rebuild (const string &audio_folder, const string &text, vector <AWD_ENTRY> &entries, string &error, const AWD_PROGRESS &progress)
{
	entries.clear();
	istringstream in(text);
	string line;
	vector <string> entry_lines, other;
	vector <uint8_t> srd_header;
	vector <string> lines;
	while (getline(in, line))
	{
		while (!line.empty() && (line.back() == '\r' || line.back() == '\n'))
			line.pop_back();
		if (!line.empty())
			lines.push_back(line);
	}
	if (lines.empty() || lines[0] != "TRAODAUDIO 2")
	{
		error = "the audio section of the project is missing or has an unknown version";
		return false;
	}
		auto Data = [&](const string &file, const string &crc_hex, int channels, vector <uint8_t> &adpcm) -> bool
	{
		int ch = 0, rate = 0;
		if (!AWD_ReadSound(audio_folder + "\\" + file, channels, ch, rate, adpcm))
		{
			error = "cannot read the sound " + audio_folder + "\\" + file;
			return false;
		}
		return true;
	};
	vector <CHUNK> chunks;
	vector <uint8_t> srd = {'S', 'M', 'P', 'D', 0, 0, 0, 0}, sti = {'S', 'T', 'R', 'I', 0, 0, 0, 0}, std_data, scd_data;
	uint32_t streams = 0;
	vector <string> entry_info;
	size_t step = 0;
	for (const string &l : lines)
	{
		if (progress && (step++ % 16) == 0)
			progress("Rebuilding the audio file", 0.9f * step / lines.size());
		size_t sp = l.find(' ');
		string tag = l.substr(0, sp), rest = sp == string::npos ? "" : l.substr(sp + 1);
		if (tag == "ENTRY") entry_info.push_back(rest);
		else if (tag == "SRDHEADER") { if (!UnHex(rest, srd_header) || srd_header.size() != 4) { error = "invalid SRDHEADER line"; return false; } memcpy(&srd[4], srd_header.data(), 4); }
		else if (tag == "SMPL")
		{
			vector <string> f = Split(rest, '|');
			CHUNK c; c.tag = "SMPL";
			if (f.size() < 3 || !UnHex(f[0], c.payload)) { error = "invalid SMPL line"; return false; }
			int b = SmplBase(c.payload);
			if (b < 0) { error = "invalid SMPL block"; return false; }
			if (f[1] != "-")
			{
				vector <uint8_t> adpcm;
				if (!Data(f[1], f[2], c.payload[b + 14] == 2 ? 2 : 1, adpcm))
					return false;
				SetBE32(&c.payload[b + 24], (uint32_t)srd.size());
				SetBE32(&c.payload[b + 28], (uint32_t)adpcm.size());
				srd.insert(srd.end(), adpcm.begin(), adpcm.end());
			}
			else if (BE32(&c.payload[b + 24]) != 0xFFFFFFFFu)
				SetBE32(&c.payload[b + 24], (uint32_t)srd.size());
			chunks.push_back(move(c));
		}
		else if (tag == "STREAM")
		{
			vector <string> f = Split(rest, '|');
			if (f.size() < 4) { error = "invalid STREAM line"; return false; }
			uint32_t id = (uint32_t)strtoul(f[0].c_str(), nullptr, 16);
			bool long_stream = f[1] == "SCD";
			int channels = 1;
			for (const CHUNK &c : chunks)											// Canali dall'SMPL con lo stesso id (il primo con formato 2)
			{
				int b = c.tag == "SMPL" ? SmplBase(c.payload) : -1;
				if (b >= 0 && BE32(&c.payload[0]) == id && c.payload[b + 12] == 2) { channels = c.payload[b + 14] == 2 ? 2 : 1; break; }
			}
			vector <uint8_t> adpcm;
			if (!Data(f[2], f[3], channels, adpcm))
				return false;
			vector <uint8_t> &dst = long_stream ? scd_data : std_data;
			PutBE32(sti, id);
			PutBE32(sti, (uint32_t)dst.size());
			PutBE32(sti, (uint32_t)adpcm.size() | (long_stream ? 0x80000000u : 0));
			dst.insert(dst.end(), adpcm.begin(), adpcm.end());
			streams++;
		}
		else if (tag != "TRAODAUDIO" && tag != "SOURCE" && tag != "LABEL" && tag != "LAYOUT")		// LABEL / LAYOUT: nomi e posizioni dell'editor a nodi, non entrano nell'AWD
		{
			CHUNK c; c.tag = tag;
			if (tag.size() != 4 || !UnHex(rest, c.payload)) { error = "invalid line " + tag; return false; }
			chunks.push_back(move(c));
		}
	}
	// Ordine dei blocchi come nel file del gioco (CASH, SMPL, SGRP, SGRE, PARA, EVNT, OBJT) e conteggi del CASH ricalcolati: un catalogo
	// modificato dall'editor a nodi puo' avere blocchi aggiunti in coda o tolti (per un catalogo non modificato non cambia nulla)
	auto Rank = [](const string &tag) { return tag == "CASH" ? 0 : tag == "SMPL" ? 1 : tag == "SGRP" ? 2 : tag == "SGRE" ? 3 : tag == "PARA" ? 4 : tag == "EVNT" ? 5 : tag == "OBJT" ? 6 : 7; };
	stable_sort(chunks.begin(), chunks.end(), [&](const CHUNK &a, const CHUNK &b) { return Rank(a.tag) < Rank(b.tag); });
	uint32_t counts[8] = {};
	for (const CHUNK &c : chunks)
		counts[Rank(c.tag)]++;
	for (CHUNK &c : chunks)
		if (c.tag == "CASH" && c.payload.size() >= 28)
			for (int r = 1; r <= 6; r++)
				SetBE32(&c.payload[4 * r], counts[r]);
	SetBE32(&sti[4], streams);
	vector <uint8_t> aob;
	for (const CHUNK &c : chunks)
	{
		aob.insert(aob.end(), c.tag.begin(), c.tag.end());
		PutBE32(aob, (uint32_t)c.payload.size());
		aob.insert(aob.end(), c.payload.begin(), c.payload.end());
	}
	for (const string &info : entry_info)
	{
		vector <string> f = Split(info, '|');
		vector <uint8_t> raw, lang;
		if (f.size() < 3 || !UnHex(f[1], raw) || raw.size() != 16 || !UnHex(f[2], lang) || lang.size() != 4) { error = "invalid ENTRY line"; return false; }
		AWD_ENTRY e;
		e.name = f[0];
		memcpy(e.raw_name, raw.data(), 16);
		e.language = BE32(lang.data());
		if (EndsWith(e.name, ".AOB")) e.data = aob;
		else if (EndsWith(e.name, ".SRD")) e.data = srd;
		else if (EndsWith(e.name, ".STI")) e.data = sti;
		else if (EndsWith(e.name, ".STD")) e.data = std_data;
		else if (EndsWith(e.name, ".SCD")) e.data = scd_data;
		else { error = "unknown part " + e.name; return false; }
		entries.push_back(move(e));
	}
	if (entries.empty())
	{
		error = "no ENTRY line in the audio section";
		return false;
	}
	if (progress)
		progress("Done", 1.0f);
	return true;
}
