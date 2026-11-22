#pragma once
#include "Classes.h"
#include "MA/MA_Classes.h"


bool TRAODLI_IO_Init (char **argv);
bool TRAODLI_IO_InitLevel (const string &input);				// Input cartella di livello o GMX (TRAODLI_IO_InitLevel.cpp)
void TRAODLI_IO_InitConsole ();									// Titolo, font e codepage della console
int Fatal_Error_Terminate ();
void ExportOBJ (string filename, Mesh m);
signed char convertFloatToSignedByte (float value);				// Converte un float nel range -1/1 in un signed byte -127/127
unsigned char convertFloatToUnsignedByte (float value);			// Converte un float nel range 0/1 in un unsigned byte 0/255
unsigned char convertSignedFloatToUnsignedByte (float value);	// Converte un float nel range -1/1 in un unsigned byte 1/255
bool isValidHex32 (string str);									// Verifica che una stringa sia un esadecimale di 4 byte valido
bool isValidInteger(string str);								// Verifica che una stringa sia un intero valido
string toUpper(string input);									// Converte una stringa in maiuscolo
bool isValidFilename(string name);								// Controlla che una stringa sia valida come filename

/*void FindBestThreadNumber ();
bool AOD_IO_Init (char **argv);
bool AE_IO_Init (char **argv);
Mesh DrawBox (string name, string parent, string layer, XYZ Vmin, XYZ Vmax, unsigned int VC_ARGB);
Mesh DrawTriangle (string name, string parent, string layer, XYZ v0, XYZ v1, XYZ v2, unsigned int VC_ARGB);
Mesh DrawRectangle (string name, string parent, string layer, XYZ v0, XYZ v1, XYZ v2, XYZ v3, unsigned int VC_ARGB);
void Texture_DXT1toRGB (unsigned int Xsize, unsigned int Ysize, char* input_buffer, char* output_buffer);
void Texture_DXT3toRGB_A (unsigned int Xsize, unsigned int Ysize, char* input_buffer, char* output_buffer_rgb, char* output_buffer_alpha);
void Texture_RGBAtoRGB_A (unsigned int Xsize, unsigned int Ysize, char* input_buffer, char* output_buffer_rgb, char* output_buffer_alpha);
void Texture_RAWtoDDS (string filename, unsigned int Xsize, unsigned int Ysize, unsigned int Mips, unsigned int RAWsize, DDSType Type, bool FlipVertical, char* buffer);
void Texture_RAWtoBMP (string filename, unsigned int Xsize, unsigned int Ysize, unsigned int RAWsize, BMPType Type, bool FlipVertical, char* buffer);
void Texture_RAWtoTGA (string filename, unsigned int Xsize, unsigned int Ysize, unsigned int RAWsize, TGAType Type, bool FlipVertical, char* buffer);*/