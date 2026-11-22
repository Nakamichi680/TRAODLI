#pragma once


/*------------------------------------------------------------------------------------------------------------------
File audio dei livelli (<LIVELLO>.AWD, <LIVELLO>.AWD.CLZ): archivio "AWAD" (big endian) con cinque parti: AOB (catalogo dei suoni:
blocchi CASH, SMPL, SGRP, SGRE, PARA, EVNT, OBJT), SRD (campioni in memoria), STI (tabella degli stream), STD / SCD (stream).
L'audio e' ADPCM a 4 bit tipo IMA. Analisi completa nel CLAUDE.md di TRAODLE (sezione AWD).

Estrazione in un progetto (AWD_Extract): i suoni diventano file WAV nella cartella Audio del progetto, divisi per tipo
	Audio\Samples\<id>.wav		campioni dell'SRD (effetti brevi, in memoria)
	Audio\Streams\<id>.wav		stream dell'STD (parlato, ambienti)
	Audio\Music\<id>.wav		stream dell'SCD (musiche e stream lunghi)
Ogni WAV contiene l'ADPCM ORIGINALE del suono, senza ricodificarlo: formato privato 0xAD01 (fmt di 18 byte: canali, frequenza,
4 bit per campione, blocco 1; chunk fact = fotogrammi; chunk data = i byte del file AWD). Nessun lettore esterno lo capisce: il
player dell'editor lo decodifica (AWD_DecodeFile) e "Export" salva un WAV PCM normale. I file esterni (WAV PCM 16 bit) si
convertono in questo formato quando si importano (AWD_ImportWav); un WAV PCM messo a mano nella cartella viene ricodificato alla
ricostruzione. Ricostruire un suono non modificato rende quindi gli stessi byte dell'AWD originale.
Tutto il resto (voci dell'archivio, blocchi del catalogo, tabella degli stream) e' testo nella sezione "audio" del PRJ:
	TRAODAUDIO 2
	SOURCE <nome del file originale>
	ENTRY <nome parte>|<16 byte del nome in esadecimale>|<maschera lingue esadecimale>
	SRDHEADER <8 cifre esadecimali>				valore dopo "SMPD" (significato non noto, si conserva)
	CASH|SGRP|SGRE|PARA|EVNT|OBJT <contenuto esadecimale>
	SMPL <contenuto esadecimale con offset e lunghezza dei dati azzerati>|<file wav o ->|<crc32 dei dati ADPCM>
	STREAM <id esadecimale>|<STD o SCD>|<file wav>|<crc32 dei dati ADPCM>
Le righe sono nell'ordine del file originale (l'ordine dei blocchi e degli stream si conserva).
------------------------------------------------------------------------------------------------------------------*/
struct AWD_ENTRY {									// Una parte dell'archivio
	string name;									// Nome senza i byte oltre lo zero
	uint8_t raw_name[16] = {};						// I 16 byte del nome come nel file (dopo lo zero c'e' memoria non inizializzata)
	uint32_t language = 0;							// Maschera delle lingue (ALANG_*: 1 inglese, 2 francese, 4 tedesco, 8 italiano, 0x10 spagnolo ...)
	vector <uint8_t> data;
};

bool AWD_Read (const string &path, vector <AWD_ENTRY> &entries, string &error);					// .AWD o .AWD.CLZ (zlib letto con un inflate proprio)
bool AWD_Write (const vector <AWD_ENTRY> &entries, const string &path, bool clz, string &error);		// .AWD.CLZ con il compressore di TRAOD/CLZ
vector <uint8_t> AWD_Pack (const vector <AWD_ENTRY> &entries);										// Il contenuto del file AWD (senza compressione)

// ADPCM: mono = un solo flusso di nibble, il primo e' il nibble BASSO (come il gioco); stereo = un byte per fotogramma (alto = sinistro, basso = destro)
void AWD_DecodeMono (const uint8_t *data, size_t size, vector <int16_t> &pcm);
void AWD_DecodeStereo (const uint8_t *data, size_t size, vector <int16_t> &pcm);					// campioni L R L R ...
void AWD_EncodeMono (const vector <int16_t> &pcm, vector <uint8_t> &data);
void AWD_EncodeStereo (const vector <int16_t> &pcm, vector <uint8_t> &data);						// campioni L R L R ...

bool WAV_Write (const string &path, int channels, int rate, const vector <int16_t> &pcm);
bool WAV_Read (const string &path, int &channels, int &rate, vector <int16_t> &pcm);				// PCM 16 bit
// WAV con l'ADPCM del gioco (formato privato 0xAD01): scrittura e lettura dei byte ADPCM
bool WAV_WriteAdpcm (const string &path, int channels, int rate, const vector <uint8_t> &adpcm);
bool WAV_ReadAdpcm (const string &path, int &channels, int &rate, vector <uint8_t> &adpcm);			// false se il file non e' un WAV 0xAD01
// Suono di un file WAV: gli ADPCM di un WAV 0xAD01 (cambiando i canali se wanted_channels e' diverso), un WAV PCM 16 bit viene codificato
bool AWD_ReadSound (const string &path, int wanted_channels, int &channels, int &rate, vector <uint8_t> &adpcm);
bool AWD_DecodeFile (const string &path, int &channels, int &rate, vector <int16_t> &pcm);					// Per ascoltarlo: WAV 0xAD01 o PCM -> PCM
bool AWD_ImportWav (const string &source, const string &dest, int wanted_channels, int &channels, int &rate);	// File esterno -> WAV ADPCM del progetto
uint32_t AWD_Crc32 (const void *data, size_t size);

typedef function <void (const string &, float)> AWD_PROGRESS;
// Estrae l'AWD nella cartella audio_folder (Audio del progetto) e ne mette la descrizione in text (sezione "audio" del PRJ)
bool AWD_Extract (const string &awd_path, const string &audio_folder, string &text, string &error, const AWD_PROGRESS &progress = AWD_PROGRESS());
// Ricostruisce le parti dell'archivio dal testo della sezione e dai file della cartella
bool AWD_Rebuild (const string &audio_folder, const string &text, vector <AWD_ENTRY> &entries, string &error, const AWD_PROGRESS &progress = AWD_PROGRESS());
