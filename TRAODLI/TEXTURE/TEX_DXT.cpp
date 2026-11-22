#include "stdafx.h"
#include "TEXTURE/TEX_Functions.h"


/*==================================================================================================================
	Compressione e decompressione DXT (S3TC / BC1-BC3).
	Blocco colore (8 bytes): c0, c1 (RGB 565), 16 indici da 2 bit (riga r nel byte 4 + r, pixel c nei bit 2c-2c+1).
	DXT1: c0 > c1 -> 4 colori (c0, c1, 2/3 c0 + 1/3 c1, 1/3 c0 + 2/3 c1); c0 <= c1 -> 3 colori (c0, c1, (c0 + c1) / 2)
	e indice 3 = nero trasparente. DXT3/DXT5: sempre 4 colori, preceduti da 8 bytes di alfa (DXT3: 4 bit per pixel;
	DXT5: due valori a0, a1 e indici da 3 bit, a0 > a1 -> 8 livelli, altrimenti 6 livelli + 0 e 255).
	Compressore: per ogni blocco asse principale dei colori (PCA), estremi lungo l'asse, due raffinamenti ai minimi
	quadrati degli estremi con gli indici correnti, scelta della soluzione con l'errore minore dopo la quantizzazione.
==================================================================================================================*/


namespace {

void Expand565 (uint16_t c, int rgb[3])					// Stesse formule di TRAODLE
{
	rgb[0] = ((c >> 11) * 527 + 23) >> 6;
	rgb[1] = (((c >> 5) & 63) * 259 + 33) >> 6;
	rgb[2] = ((c & 31) * 527 + 23) >> 6;
}


uint16_t Pack565 (const float c[3])
{
	int r = (int)floor(max(0.0f, min(255.0f, c[0])) * 31 / 255 + 0.5f);
	int g = (int)floor(max(0.0f, min(255.0f, c[1])) * 63 / 255 + 0.5f);
	int b = (int)floor(max(0.0f, min(255.0f, c[2])) * 31 / 255 + 0.5f);
	return (uint16_t)((r << 11) | (g << 5) | b);
}


// Palette di un blocco colore: 4 colori RGBA
void Palette (uint16_t c0, uint16_t c1, bool four, int pal[4][4])
{
	int a[3], b[3];
	Expand565(c0, a);
	Expand565(c1, b);
	for (int k = 0; k < 3; k++)
	{
		pal[0][k] = a[k];
		pal[1][k] = b[k];
		if (four)
		{
			pal[2][k] = (unsigned char)(0.6666667 * a[k] + 0.3333333 * b[k]);
			pal[3][k] = (unsigned char)(0.6666667 * b[k] + 0.3333333 * a[k]);
		}
		else
		{
			pal[2][k] = (a[k] + b[k]) / 2;
			pal[3][k] = 0;
		}
	}
	pal[0][3] = pal[1][3] = pal[2][3] = 255;
	pal[3][3] = four ? 255 : 0;
}


void DecodeColorBlock (const uint8_t *b, bool dxt1, uint8_t out[16][4])
{
	uint16_t c0 = b[0] | (b[1] << 8), c1 = b[2] | (b[3] << 8);
	int pal[4][4];
	Palette(c0, c1, !dxt1 || c0 > c1, pal);
	for (int i = 0; i < 16; i++)
	{
		int index = (b[4 + i / 4] >> (2 * (i % 4))) & 3;
		for (int k = 0; k < 4; k++)
			out[i][k] = (uint8_t)pal[index][k];
	}
}


void DecodeAlpha5 (const uint8_t *b, uint8_t alpha[16])	// Blocco alfa DXT5 / BC4
{
	int a0 = b[0], a1 = b[1], pal[8];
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
	uint64_t bits = 0;
	for (int i = 0; i < 6; i++)
		bits |= (uint64_t)b[2 + i] << (8 * i);
	for (int i = 0; i < 16; i++)
		alpha[i] = (uint8_t)pal[(bits >> (3 * i)) & 7];
}


struct Block {
	float c[16][3];
	bool opaque[16];
};


// Errore della palette ed indici migliori. Ritorna l'errore totale (somma dei quadrati)
float Fit (const Block &blk, uint16_t c0, uint16_t c1, bool four, bool transparent, uint8_t index[16])
{
	int pal[4][4];
	Palette(c0, c1, four, pal);
	int n = four ? 4 : 3;
	float total = 0;
	for (int i = 0; i < 16; i++)
	{
		if (transparent && !blk.opaque[i])
		{
			index[i] = 3;
			continue;
		}
		float best = 1e30f;
		for (int p = 0; p < n; p++)
		{
			float e = 0;
			for (int k = 0; k < 3; k++)
				e += (blk.c[i][k] - pal[p][k]) * (blk.c[i][k] - pal[p][k]);
			if (e < best)
			{
				best = e;
				index[i] = (uint8_t)p;
			}
		}
		total += best;
	}
	return total;
}


// Peso dell'estremo 0 per ogni indice della palette
const float weight4[4] = {1, 0, 2.0f / 3, 1.0f / 3};
const float weight3[4] = {1, 0, 0.5f, 0};


void EncodeColorBlock (const Block &blk, bool dxt1, uint8_t out[8])
{
	bool transparent = false;
	int nOpaque = 0;
	for (int i = 0; i < 16; i++)
		if (blk.opaque[i])
			nOpaque++;
		else if (dxt1)
			transparent = true;
	if (dxt1 && nOpaque == 0)							// Blocco completamente trasparente
	{
		memset(out, 0, 4);
		memset(out + 4, 0xFF, 4);
		return;
	}
	bool four = !transparent;

	// Media ed asse principale (pixel opachi; in DXT3/DXT5 tutti)
	float mean[3] = {0, 0, 0};
	int n = 0;
	for (int i = 0; i < 16; i++)
		if (blk.opaque[i] || !dxt1)
		{
			for (int k = 0; k < 3; k++)
				mean[k] += blk.c[i][k];
			n++;
		}
	for (int k = 0; k < 3; k++)
		mean[k] /= n;
	float cov[6] = {0, 0, 0, 0, 0, 0};
	for (int i = 0; i < 16; i++)
		if (blk.opaque[i] || !dxt1)
		{
			float d[3] = {blk.c[i][0] - mean[0], blk.c[i][1] - mean[1], blk.c[i][2] - mean[2]};
			cov[0] += d[0] * d[0];	cov[1] += d[0] * d[1];	cov[2] += d[0] * d[2];
			cov[3] += d[1] * d[1];	cov[4] += d[1] * d[2];	cov[5] += d[2] * d[2];
		}
	float axis[3] = {1, 1, 1};
	for (int it = 0; it < 8; it++)
	{
		float v[3] = {cov[0] * axis[0] + cov[1] * axis[1] + cov[2] * axis[2], cov[1] * axis[0] + cov[3] * axis[1] + cov[4] * axis[2], cov[2] * axis[0] + cov[4] * axis[1] + cov[5] * axis[2]};
		float l = sqrt(v[0] * v[0] + v[1] * v[1] + v[2] * v[2]);
		if (l < 1e-6f)
			break;
		for (int k = 0; k < 3; k++)
			axis[k] = v[k] / l;
	}
	float tmin = 1e30f, tmax = -1e30f;
	for (int i = 0; i < 16; i++)
		if (blk.opaque[i] || !dxt1)
		{
			float t = (blk.c[i][0] - mean[0]) * axis[0] + (blk.c[i][1] - mean[1]) * axis[1] + (blk.c[i][2] - mean[2]) * axis[2];
			tmin = min(tmin, t);
			tmax = max(tmax, t);
		}
	float e0[3], e1[3];
	for (int k = 0; k < 3; k++)
	{
		e0[k] = mean[k] + axis[k] * tmax;
		e1[k] = mean[k] + axis[k] * tmin;
	}

	uint16_t best0 = Pack565(e0), best1 = Pack565(e1);
	uint8_t bestIndex[16], index[16];
	float bestError = Fit(blk, best0, best1, four, transparent, bestIndex);
	memcpy(index, bestIndex, 16);
	for (int it = 0; it < 2; it++)						// Minimi quadrati degli estremi con gli indici correnti
	{
		const float *w = four ? weight4 : weight3;
		float aa = 0, ab = 0, bb = 0, ax[3] = {0, 0, 0}, bx[3] = {0, 0, 0};
		for (int i = 0; i < 16; i++)
		{
			if (transparent && !blk.opaque[i])
				continue;
			float a = w[index[i]], b = 1 - a;
			aa += a * a;	ab += a * b;	bb += b * b;
			for (int k = 0; k < 3; k++)
			{
				ax[k] += a * blk.c[i][k];
				bx[k] += b * blk.c[i][k];
			}
		}
		float det = aa * bb - ab * ab;
		if (fabs(det) < 1e-6f)
			break;
		for (int k = 0; k < 3; k++)
		{
			e0[k] = (ax[k] * bb - bx[k] * ab) / det;
			e1[k] = (bx[k] * aa - ax[k] * ab) / det;
		}
		uint16_t c0 = Pack565(e0), c1 = Pack565(e1);
		float error = Fit(blk, c0, c1, four, transparent, index);
		if (error < bestError)
		{
			bestError = error;
			best0 = c0;
			best1 = c1;
			memcpy(bestIndex, index, 16);
		}
	}
	if (four && dxt1 && best0 == best1)					// DXT1 con estremi uguali: solo l'indice 0 (vale in ogni modo)
		for (int i = 0; i < 16; i++)
			bestIndex[i] = 0;
	else if (four ? best0 < best1 : best0 > best1)		// Ordine degli estremi che seleziona il modo (DXT1)
	{
		swap(best0, best1);
		for (int i = 0; i < 16; i++)
			if (bestIndex[i] < 2)
				bestIndex[i] ^= 1;
			else if (four)
				bestIndex[i] ^= 1;
	}
	out[0] = best0 & 0xFF;	out[1] = best0 >> 8;
	out[2] = best1 & 0xFF;	out[3] = best1 >> 8;
	for (int r = 0; r < 4; r++)
		out[4 + r] = (uint8_t)(bestIndex[4 * r] | (bestIndex[4 * r + 1] << 2) | (bestIndex[4 * r + 2] << 4) | (bestIndex[4 * r + 3] << 6));
}


void EncodeAlpha5 (const uint8_t alpha[16], uint8_t out[8])
{
	int a0 = 0, a1 = 255;
	for (int i = 0; i < 16; i++)
	{
		a0 = max(a0, (int)alpha[i]);
		a1 = min(a1, (int)alpha[i]);
	}
	out[0] = (uint8_t)a0;
	out[1] = (uint8_t)a1;
	int pal[8];
	pal[0] = a0;
	pal[1] = a1;
	for (int i = 1; i < 7; i++)
		pal[1 + i] = ((7 - i) * a0 + i * a1) / 7;
	uint64_t bits = 0;
	for (int i = 0; i < 16; i++)
	{
		int best = 0;
		for (int p = 1; p < 8; p++)
			if (abs(pal[p] - alpha[i]) < abs(pal[best] - alpha[i]))
				best = p;
		if (a0 == a1)
			best = 0;
		bits |= (uint64_t)best << (3 * i);
	}
	for (int i = 0; i < 6; i++)
		out[2 + i] = (uint8_t)(bits >> (8 * i));
}

}		// namespace


size_t TEX_LevelSize (uint32_t format, unsigned int width, unsigned int height)
{
	if (format == TEX_ARGB)
		return (size_t)width * height * 4;
	size_t blocks = (size_t)max(1u, (width + 3) / 4) * max(1u, (height + 3) / 4);
	return blocks * (format == TEX_DXT1 ? 8 : 16);
}


void TEX_DecodeDXT (uint32_t format, const uint8_t *data, unsigned int width, unsigned int height, TEX_IMAGE &image)
{
	image.width = width;
	image.height = height;
	image.rgba.assign((size_t)width * height * 4, 255);
	unsigned int bw = max(1u, (width + 3) / 4), bh = max(1u, (height + 3) / 4);
	size_t size = (format == TEX_DXT1) ? 8 : 16;
	for (unsigned int by = 0; by < bh; by++)
		for (unsigned int bx = 0; bx < bw; bx++)
		{
			const uint8_t *b = data + (by * bw + bx) * size;
			uint8_t px[16][4];
			DecodeColorBlock(b + size - 8, format == TEX_DXT1, px);
			if (format == TEX_DXT3)
				for (int i = 0; i < 16; i++)
					px[i][3] = (uint8_t)(((b[i / 2] >> (4 * (i % 2))) & 15) * 17);
			else if (format == TEX_DXT5)
			{
				uint8_t alpha[16];
				DecodeAlpha5(b, alpha);
				for (int i = 0; i < 16; i++)
					px[i][3] = alpha[i];
			}
			for (int i = 0; i < 16; i++)
			{
				unsigned int x = bx * 4 + i % 4, y = by * 4 + i / 4;
				if (x < width && y < height)
					memcpy(image.Pixel(x, y), px[i], 4);
			}
		}
}


vector <char> TEX_Encode (uint32_t format, const TEX_IMAGE &image)
{
	vector <char> out;
	if (format == TEX_ARGB)
	{
		out.resize((size_t)image.width * image.height * 4);
		for (size_t p = 0; p < (size_t)image.width * image.height; p++)
		{
			out[4 * p] = image.rgba[4 * p + 2];
			out[4 * p + 1] = image.rgba[4 * p + 1];
			out[4 * p + 2] = image.rgba[4 * p];
			out[4 * p + 3] = image.rgba[4 * p + 3];
		}
		return out;
	}
	unsigned int bw = max(1u, (image.width + 3) / 4), bh = max(1u, (image.height + 3) / 4);
	size_t size = (format == TEX_DXT1) ? 8 : 16;
	out.resize(bw * bh * size);
	for (unsigned int by = 0; by < bh; by++)
		for (unsigned int bx = 0; bx < bw; bx++)
		{
			Block blk;
			uint8_t alpha[16];
			for (int i = 0; i < 16; i++)						// Pixel fuori dall'immagine: ripetizione del bordo
			{
				unsigned int x = min(bx * 4 + i % 4, image.width - 1), y = min(by * 4 + i / 4, image.height - 1);
				const uint8_t *p = image.Pixel(x, y);
				for (int k = 0; k < 3; k++)
					blk.c[i][k] = p[k];
				alpha[i] = p[3];
				blk.opaque[i] = format != TEX_DXT1 || p[3] >= 128;
			}
			uint8_t *b = reinterpret_cast<uint8_t*>(&out[(by * bw + bx) * size]);
			if (format == TEX_DXT3)
				for (int i = 0; i < 8; i++)
					b[i] = (uint8_t)(((alpha[2 * i] * 15 + 127) / 255) | (((alpha[2 * i + 1] * 15 + 127) / 255) << 4));
			else if (format == TEX_DXT5)
				EncodeAlpha5(alpha, b);
			EncodeColorBlock(blk, format == TEX_DXT1, b + size - 8);
		}
	return out;
}


void TEX_FlipDXT (uint32_t format, vector <char> &data, unsigned int width, unsigned int height)
{
	size_t block = (format == TEX_DXT1) ? 8 : 16;
	vector <char> temp(data.size());
	for (size_t b = 0; b + block <= data.size(); b += block)		// Righe di ogni blocco 4x4
	{
		const char *s = &data[b];
		char *d = &temp[b];
		if (block == 8)
		{
			memcpy(d, s, 4);
			d[4] = s[7];	d[5] = s[6];	d[6] = s[5];	d[7] = s[4];
		}
		else
		{
			memcpy(d, s + 6, 2);	memcpy(d + 2, s + 4, 2);	memcpy(d + 4, s + 2, 2);	memcpy(d + 6, s, 2);
			if (format == TEX_DXT5)										// Alfa DXT5: righe da 12 bit
			{
				uint64_t bits = 0, flipped = 0;
				for (int i = 0; i < 6; i++)
					bits |= (uint64_t)(uint8_t)s[2 + i] << (8 * i);
				for (int r = 0; r < 4; r++)
					flipped |= ((bits >> (12 * r)) & 0xFFF) << (12 * (3 - r));
				d[0] = s[0];	d[1] = s[1];
				for (int i = 0; i < 6; i++)
					d[2 + i] = (char)(flipped >> (8 * i));
			}
			memcpy(d + 8, s + 8, 4);
			d[12] = s[15];	d[13] = s[14];	d[14] = s[13];	d[15] = s[12];
		}
	}
	size_t base = 0;
	for (unsigned int w = width, h = height; base < data.size() && w >= 4 && h >= 4; w /= 2, h /= 2)	// Righe di blocchi
	{
		size_t row = w / 4 * block, rows = h / 4;
		if (base + rows * row > data.size())
			break;
		for (size_t r = 0; r < rows; r++)
			memcpy(&data[base + r * row], &temp[base + (rows - 1 - r) * row], row);
		base += rows * row;
	}
}
