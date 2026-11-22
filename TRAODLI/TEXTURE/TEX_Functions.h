#pragma once


/*------------------------------------------------------------------------------------------------------------------
Immagini e compressione DXT per i writer delle textures (CHR, in futuro ZONE).

TEX_IMAGE contiene i pixel RGBA a 8 bit, righe dall'alto verso il basso come l'immagine viene visualizzata.
Orientamento del gioco: i dati raw delle textures (DXT e ARGB) hanno le righe nell'ordine opposto (verificato
confrontando le TGA esportate da TRAODLE con i dati dei CHR): raw = TEX_FlipVertical(immagine visualizzata).
------------------------------------------------------------------------------------------------------------------*/


#define TEX_DXT1	0x31545844u						// 'DXT1' (= CHR_TEXTURES_LIST.DXT 827611204)
#define TEX_DXT3	0x33545844u						// 'DXT3' (861165636)
#define TEX_DXT5	0x35545844u						// 'DXT5' (894720068)
#define TEX_ARGB	21u								// D3DFMT_A8R8G8B8: byte B, G, R, A per pixel


class TEX_IMAGE {
public:
	unsigned int width = 0;
	unsigned int height = 0;
	vector <uint8_t> rgba;							// width * height * 4 bytes (R, G, B, A)

	uint8_t *Pixel (unsigned int x, unsigned int y) { return &rgba[((size_t)y * width + x) * 4]; }
	const uint8_t *Pixel (unsigned int x, unsigned int y) const { return &rgba[((size_t)y * width + x) * 4]; }
};


// Lettura: TGA (tipi 2, 3, 10, 11), DDS (DXT1-5, BC4, BC5, non compressi, DX10 con questi formati: solo il primo
// livello) e, tramite Windows Imaging Component, PNG, BMP, JPEG, TIFF, GIF. error descrive il problema.
bool TEX_Load (const string &filename, TEX_IMAGE &image, string &error);

// DDS DXT1/DXT3/DXT5 con tutte le mipmap: blocchi com'e' il file (orientamento visualizzato). fourcc 0 se non DXT.
bool TEX_LoadDDSBlocks (const string &filename, uint32_t &fourcc, unsigned int &width, unsigned int &height, unsigned int &mips, vector <char> &data);

void TEX_FlipVertical (TEX_IMAGE &image);
TEX_IMAGE TEX_Resize (const TEX_IMAGE &image, unsigned int width, unsigned int height);		// Bilineare
TEX_IMAGE TEX_HalfSize (const TEX_IMAGE &image);												// Media 2x2 (mipmap)
bool TEX_IsPowerOfTwo (unsigned int v);
unsigned int TEX_NextPowerOfTwo (unsigned int v);											// Potenza di 2 piu' vicina

// Dimensione in bytes di un livello (DXT: blocchi 4x4 da 8 o 16 bytes; ARGB: 4 bytes per pixel)
size_t TEX_LevelSize (uint32_t format, unsigned int width, unsigned int height);

// Decodifica di un livello DXT1/DXT3/DXT5 (righe dei dati raw) in RGBA. Colori 565 espansi e interpolati con le
// stesse formule dei decoder di TRAODLE (Texture_DXT1toRGB / Texture_DXT3toRGBA): una TGA non modificata coincide.
void TEX_DecodeDXT (uint32_t format, const uint8_t *data, unsigned int width, unsigned int height, TEX_IMAGE &image);

// Compressione di un livello in DXT1 (alfa < 128 -> trasparente, modo a 3 colori), DXT3, DXT5 o ARGB
vector <char> TEX_Encode (uint32_t format, const TEX_IMAGE &image);

// Inversione dei blocchi DXT1/DXT3 per livello (ribaltamento verticale, involuzione: lati >= 4 pixel)
void TEX_FlipDXT (uint32_t format, vector <char> &data, unsigned int width, unsigned int height);
