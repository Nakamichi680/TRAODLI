#include "stdafx.h"
#include "TRAOD/CLZ/CLZ_Struct.h"
#include "TRAOD/CLZ/CLZ_Functions.h"


/*------------------------------------------------------------------------------------------------------------------
Compressione di un GMX in formato CLZ (<LIVELLO>.GMX.CLZ): dimensione decompressa (uint32) seguita da un flusso zlib (lo legge
inflate, vedi Decompress_CLZ di TRAODLE). Compressore deflate scritto qui (nessuna libreria): LZ77 con catene di hash su una
finestra di 32 KB e codici di Huffman fissi (RFC 1951, blocco di tipo 1), intestazione zlib e Adler-32 (RFC 1950).
------------------------------------------------------------------------------------------------------------------*/
namespace {

class BIT_WRITER {
public:
	vector <char> &out;
	uint32_t bits = 0;
	int count = 0;
	BIT_WRITER (vector <char> &o) : out(o) {}
	void Put (uint32_t value, int n)								// n bit, dal meno significativo
	{
		bits |= value << count;
		count += n;
		while (count >= 8)
		{
			out.push_back((char)(bits & 0xFF));
			bits >>= 8;
			count -= 8;
		}
	}
	void PutCode (uint32_t code, int n)								// Codice di Huffman: dal bit piu' significativo
	{
		uint32_t r = 0;
		for (int i = 0; i < n; i++)
			r |= ((code >> i) & 1) << (n - 1 - i);
		Put(r, n);
	}
	void Flush ()
	{
		if (count > 0)
			out.push_back((char)(bits & 0xFF));
		bits = 0;
		count = 0;
	}
};


const int LENGTH_BASE[29] = {3, 4, 5, 6, 7, 8, 9, 10, 11, 13, 15, 17, 19, 23, 27, 31, 35, 43, 51, 59, 67, 83, 99, 115, 131, 163, 195, 227, 258};
const int LENGTH_EXTRA[29] = {0, 0, 0, 0, 0, 0, 0, 0, 1, 1, 1, 1, 2, 2, 2, 2, 3, 3, 3, 3, 4, 4, 4, 4, 5, 5, 5, 5, 0};
const int DIST_BASE[30] = {1, 2, 3, 4, 5, 7, 9, 13, 17, 25, 33, 49, 65, 97, 129, 193, 257, 385, 513, 769, 1025, 1537, 2049, 3073, 4097, 6145, 8193, 12289, 16385, 24577};
const int DIST_EXTRA[30] = {0, 0, 0, 0, 1, 1, 2, 2, 3, 3, 4, 4, 5, 5, 6, 6, 7, 7, 8, 8, 9, 9, 10, 10, 11, 11, 12, 12, 13, 13};


void PutLiteralLength (BIT_WRITER &w, int symbol)					// Codici fissi: 0-143 8 bit, 144-255 9, 256-279 7, 280-287 8
{
	if (symbol < 144)
		w.PutCode(0x30 + symbol, 8);
	else if (symbol < 256)
		w.PutCode(0x190 + (symbol - 144), 9);
	else if (symbol < 280)
		w.PutCode(symbol - 256, 7);
	else
		w.PutCode(0xC0 + (symbol - 280), 8);
}


uint32_t Adler32 (const vector <char> &data)
{
	uint32_t a = 1, b = 0;
	for (size_t i = 0; i < data.size();)
	{
		size_t end = min(data.size(), i + 5552);					// Resto di 65521 una volta ogni 5552 byte (nessun overflow)
		for (; i < end; i++)
		{
			a += (uint8_t)data[i];
			b += a;
		}
		a %= 65521;
		b %= 65521;
	}
	return (b << 16) | a;
}

}		// namespace


bool CLZ_Compress (const vector <char> &data, vector <char> &out)
{
	out.clear();
	uint32_t size = (uint32_t)data.size();
	out.insert(out.end(), (const char*)&size, (const char*)&size + 4);
	out.push_back(0x78);											// Intestazione zlib: deflate, finestra 32 KB, nessun dizionario
	out.push_back(0x01);
	BIT_WRITER w(out);
	w.Put(1, 1);													// Ultimo blocco
	w.Put(1, 2);													// Huffman fisso
	const int WINDOW = 32768, HASH = 1 << 16, CHAIN = 48;
	vector <int> head(HASH, -1), prev(data.size(), -1);
	const uint8_t *d = (const uint8_t*)data.data();
	auto Hash = [&](size_t i) { return (uint32_t)((d[i] << 8 ^ d[i + 1] << 4 ^ d[i + 2]) * 2654435761u >> 16) & (HASH - 1); };
	auto Insert = [&](size_t i)
	{
		if (i + 2 < data.size())
		{
			uint32_t h = Hash(i);
			prev[i] = head[h];
			head[h] = (int)i;
		}
	};
	size_t i = 0;
	while (i < data.size())
	{
		int best_len = 0, best_dist = 0;
		if (i + 2 < data.size())
		{
			int max_len = (int)min<size_t>(258, data.size() - i), candidate = head[Hash(i)];
			for (int steps = 0; candidate >= 0 && steps < CHAIN; steps++)
			{
				int dist = (int)i - candidate;
				if (dist > WINDOW)
					break;
				if (d[candidate + best_len] == d[i + best_len])		// Controllo veloce sull'ultimo byte che migliorerebbe
				{
					int len = 0;
					while (len < max_len && d[candidate + len] == d[i + len])
						len++;
					if (len > best_len)
					{
						best_len = len;
						best_dist = dist;
						if (len == max_len)
							break;
					}
				}
				candidate = prev[candidate];
			}
		}
		if (best_len >= 3)
		{
			int lc = 28;
			while (LENGTH_BASE[lc] > best_len)
				lc--;
			PutLiteralLength(w, 257 + lc);
			if (LENGTH_EXTRA[lc])
				w.Put(best_len - LENGTH_BASE[lc], LENGTH_EXTRA[lc]);
			int dc = 29;
			while (DIST_BASE[dc] > best_dist)
				dc--;
			w.PutCode(dc, 5);
			if (DIST_EXTRA[dc])
				w.Put(best_dist - DIST_BASE[dc], DIST_EXTRA[dc]);
			for (int k = 0; k < best_len; k++)
				Insert(i + k);
			i += best_len;
		}
		else
		{
			PutLiteralLength(w, d[i]);
			Insert(i);
			i++;
		}
	}
	PutLiteralLength(w, 256);										// Fine blocco
	w.Flush();
	uint32_t adler = Adler32(data);
	for (int k = 3; k >= 0; k--)									// Adler-32 in big endian
		out.push_back((char)((adler >> (8 * k)) & 0xFF));
	return true;
}
