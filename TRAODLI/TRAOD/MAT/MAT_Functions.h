#pragma once


/*------------------------------------------------------------------------------------------------------------------
	MATERIALI DEL GIOCO DALLE RETI DI NODI DI MAYA (comune a CHR e, in futuro, ZONE)

	Record del materiale (CHR_MATERIALS_LIST = ZONE_MATERIALS_LIST): TextureMode = tipo (bit 2-7) | fusione (bit 0-1),
	DoubleSided, 4 slot di textures (diffuse, shadow map, bump/env, fur).
	Tipi del gioco (dispatcher dei materiali in TRAOD_P4.exe, BatchRuns di SYS_DRAW_ROOM_BATCHES_VS_PS_MATERIALS_BASE,
	jump table per TextureMode & 0xFC; il bit 0x20 non cambia il tipo):
		0x00 None, 0x04 Diffuse, 0x08 Bump, 0x0C DiffuseBump, 0x10 Lightmap, 0x14 DiffuseLight, 0x18 BumpLight,
		0x1C DiffuseBumpLight, 0x44 DiffuseEnv, 0x4C DiffuseBumpEnv, 0x54 DiffuseEnvLight, 0x5C DiffuseBumpEnvLight
		(standard: diffuse 0x04, bump 0x08, light 0x10, env 0x40), speciali 0x84 Fur, 0x8C Metal, 0x94 SelfIlluminating,
		0x98 Snow, 0x9C Glass; i CHR usano anche 0x80, 0x90 (dispatcher dei personaggi).
	Fusione (GetBlendIndex = (TextureMode & 3) | (DoubleSided & 1) << 2): 3 = trasparenza alfa, 2 = additiva (OVERLAY
	di TRAODLE), 0 + DoubleSided 1 = sottrattiva (SUBTRACT di TRAODLE). Faccia singola nelle ZONE (CheckDoubleSided di
	TRAODLE) solo con fusione 0 e DoubleSided 0 (Fur sempre singola, Glass sempre doppia); i CHR sono sempre a doppia faccia.
	Textures: ColourBumpShadow 1 = shadow map (DXT1), 2 = diffuse, 4 = bump (normal map in spazio tangente, RGB ~
	128,128,255; alfa = maschera di riflesso/specular), 5 / 7 = fur.

	Reti scritte da TRAODLE (MA_Write_Material_*): Maya Hardware 2.0 (lambert / phong) e Arnold (aiStandardSurface):
		diffuse		.c / .base_color <- file.oc, oppure layeredTexture (cs[0] = diffuse, cs[1] = shadow map)
		trasparenza	.it <- file.ot (lambert/phong), .opacityr/g/b <- file.oa (Arnold)
		bump		.n <- bump2d.o, bump2d.bv <- file.oa
		env			.rfl <- file.oa (phong), .specular <- file.oa (Arnold)
		autoillum.	.gi <- file.oa (lambert/phong, materiale speciale SelfIlluminating 0x94, GLOW di TRAODLE)
		additiva	.ic <- diffuse.oc + .it <- diffuse.ot (lambert/phong); .emission <- diffuse.oa + .opacity <- diffuse.oc
		sottrattiva	colorComposite (._cb <- diffuse) su .c (lambert/phong); aiNegate su .base_color, .opacity <- diffuse
	Collegamenti fatti a mano riconosciuti anche: trasparenza da un altro file (.it <- file.ot / file.oc, .itr <- file.oa,
	.opacity <- file.oc), con alphaIsLuminance (.ail) l'alfa e' la luminanza.
------------------------------------------------------------------------------------------------------------------*/


class MA_SCENE;
class TEX_IMAGE;


enum class MAT_CHANNEL { NONE, COLOR, ALPHA, ALPHA_INVERTED, LUMINANCE, LUMINANCE_INVERTED };
enum class MAT_BLEND { NORMAL, ADD, SUBTRACT };


class MAT_SOURCE {							// Ingresso di una texture: nodo file di Maya + canale usato
public:
	string node;							// Nodo file ("" = nessuno)
	MAT_CHANNEL channel = MAT_CHANNEL::NONE;
	bool Empty () const { return node.empty(); }
	bool operator < (const MAT_SOURCE &o) const { return node != o.node ? node < o.node : channel < o.channel; }
	bool operator == (const MAT_SOURCE &o) const { return node == o.node && channel == o.channel; }
};


class MAT_NETWORK {							// Contenuto di un materiale di Maya in termini del gioco
public:
	string node;							// Nodo del materiale
	string type;							// Tipo Maya (lambert, phong, blinn, aiStandardSurface, ...)
	bool supported = false;					// Tipo di shader riconosciuto
	MAT_SOURCE diffuse;						// Colore (canale COLOR)
	MAT_SOURCE opacity;						// Opacita' (alfa della diffuse): canale ALPHA / LUMINANCE (+ invertiti)
	MAT_SOURCE shadow;						// Shadow map (COLOR)
	MAT_SOURCE bump;						// Normal map (COLOR)
	MAT_SOURCE env;							// Maschera di riflesso (alfa della bump)
	MAT_SOURCE glow;						// Mappa di autoilluminazione (glowIntensity <- file.oa, GLOW di TRAODLE): tipo
											// SelfIlluminating 0x94, texture nello slot 3
	MAT_BLEND blend = MAT_BLEND::NORMAL;
	bool glass = false;						// Materiale speciale Glass 0x9C (Arnold: transmission, diffuse su emission_color;
											// Hardware: phong con incandescence <- diffuse.oc e transparency <- env.ot)
	vector <string> ignored;				// Collegamenti senza equivalente nei materiali standard (glow, fur, ...)
};


MAT_NETWORK MAT_ReadNetwork (const MA_SCENE &scene, const string &material);

// Bit del tipo standard (0x04 diffuse, 0x08 bump, 0x10 light, 0x40 env) dalla rete; -1 se la combinazione non esiste
// nel gioco (env senza diffuse)
int MAT_StandardType (const MAT_NETWORK &network);
bool MAT_IsStandardType (int type);						// type = TextureMode & 0xFC (bit 0x20 ammesso)

// Percorso del file di un nodo file (.ftn); se non esiste, lo stesso nome in folder (cartella spostata, percorso relativo)
string MAT_FilePath (const MA_SCENE &scene, const string &file_node, const string &folder);
bool MAT_FileExists (const string &path);
bool MAT_SamePath (string a, string b);

// Immagine di una texture (orientamento visualizzato): RGB da rgb (o nero), alfa dal canale di alpha (255 se vuoto),
// ridimensionata alle dimensioni dell'immagine RGB
bool MAT_ComposeImage (const MA_SCENE &scene, const MAT_SOURCE &rgb, const MAT_SOURCE &alpha, const string &folder, TEX_IMAGE &image, string &error);

// Formato per un'immagine: senza alfa DXT1; con alfa (qualche pixel < 255) DXT3 se l'alfa e' netto (al massimo l'1%
// dei pixel con valori intermedi tra 16 e 239), DXT5 se e' sfumato
uint32_t MAT_ChooseFormat (const TEX_IMAGE &image, bool use_alpha, string *reason = nullptr);

// Dati raw nell'orientamento del gioco: lati portati a potenze di 2, mipmap: mips (se > 0) oppure fino a 4 pixel
bool MAT_EncodeTexture (TEX_IMAGE image, uint32_t format, unsigned int mips, vector <char> &raw, unsigned int &width, unsigned int &height, unsigned int &levels);

// Texture originale salvata da TRAODLE (cartella Originals): path_noext + ".dds" (DXT1/3/5, salvata ribaltata: blocchi e
// righe di blocchi rimessi nell'orientamento del gioco; formato e mipmap dall'header DDS) oppure ".bmp" (ARGB 8888, solo
// il primo livello: le mipmap vengono ricalcolate con la media 2x2 fino al numero richiesto in mips, 0 = fino a 1 pixel)
bool MAT_ReadOriginal (const string &path_noext, uint32_t &format, unsigned int &mips, vector <char> &raw, uint32_t &width, uint32_t &height);

// Dati originali della texture base (folder\Originals\base) quando source e' la TGA esportata (folder\base.tga) e
// coincide con l'originale decodificato (o non esiste piu': warning). Conta solo il file, mai il nome dei nodi.
// argb_mips: mipmap da ricalcolare per una texture ARGB (vedi MAT_ReadOriginal)
bool MAT_OriginalTexture (const string &folder, const string &base, const string &source, uint32_t &format, unsigned int &mips, vector <char> &raw, uint32_t &width, uint32_t &height, unsigned int argb_mips = 0);


/*------------------------------------------------------------------------------------------------------------------
Lista delle textures di un file (ZONE; regole dell'utente valide anche per i CHR): una texture per immagine.
	- Richieste: RGB da un nodo file, alfa (opzionale) da un nodo e canale, tipo (ColourBumpShadow).
	- Nodi file che usano lo stesso file = stesso ingresso (il primo incontrato, tutti i nodi equivalenti).
	- Una richiesta senza alfa usa la versione con alfa della stessa immagine se un'altra la chiede (un materiale opaco
	  legge solo il colore): mai la stessa immagine in DXT1 e DXT3.
	- Texture originale: se l'immagine e' la TGA esportata da TRAODLE in folder (<prefix><t>.tga), non modificata, e
	  l'alfa e' il suo (o nessuno), i dati originali (Originals). Altrimenti immagine composta e formato automatico.
	- Textures gia' pronte (dati originali copiati, es. oggetti non ancora ricostruiti): AddRaw, unite per contenuto.
Uso: Request per ogni slot, poi Resolve, che restituisce l'indice di ogni richiesta nell'ordine.
------------------------------------------------------------------------------------------------------------------*/
class MAT_TEXTURE {
public:
	uint32_t format = 0;					// DXT1 / DXT3 / DXT5 / ARGB
	uint32_t type = 2;						// ColourBumpShadow
	uint32_t mips = 1, width = 0, height = 0;
	vector <char> raw;
	string Key () const;					// Contenuto (formato, tipo, dimensioni, mipmap, dati)
};


class MAT_TEXTURES {
public:
	MAT_TEXTURES (const MA_SCENE &scene, const string &folder, const string &prefix, const string &name) : scene(scene), folder(folder), prefix(prefix), name(name) {}
	void Request (const MAT_SOURCE &rgb, const MAT_SOURCE &alpha, uint32_t type);
	int AddRaw (const MAT_TEXTURE &texture);								// Indice (unita per contenuto)
	bool Resolve (vector <int> &indices);									// false se un'immagine non si legge
	vector <MAT_TEXTURE> textures;

private:
	struct Req { MAT_SOURCE rgb, alpha; uint32_t type; };
	const MA_SCENE &scene;
	string folder, prefix, name;
	vector <Req> requests;
	map <string, int> by_key;
};
