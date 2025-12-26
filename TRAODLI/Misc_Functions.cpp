#include "stdafx.h"
#include "Classes.h"
#include "MA/MA_Classes.h"



bool isValidFilename(string name)
{
	static string invalidChars = "\\/:?\"<>|*";
	return !name.empty() && none_of(name.begin(), name.end(), [](char c) {return invalidChars.find(c) != string::npos;	});
}


string toUpper(string input)
{
	string result = input;
	transform(result.begin(), result.end(), result.begin(), [](unsigned char c) { return std::toupper(c); });
	return result;
}


signed char convertFloatToSignedByte (float value)
{
	// Clamping per sicurezza
	if (value < -1.0f) value = -1.0f;
	if (value > 1.0f) value = 1.0f;

	// Scala da [-1.0, 1.0] a [-127, 127]
	return static_cast<signed char>(value * 127.0f);
}


unsigned char convertFloatToUnsignedByte (float value)
{
	// Clamping per sicurezza
	if (value < 0) value = 0;
	if (value > 1.0f) value = 1.0f;

	// Scala il valore a [0, 255]
	return static_cast<unsigned char>(value * 255.0f);
}


unsigned char convertSignedFloatToUnsignedByte (float value)
{
	// Clamping per sicurezza
	if (value < -1.0f) value = -1.0f;
	if (value > 1.0f) value = 1.0f;

	// Calcolo
	float scaled = (value + 1.0f) * 127.5f + 1.0f;

	// Protezione contro underflow
	if (scaled < 1.0f)
		scaled = 1.0f;
	else
		if (scaled > 255.0f)
			scaled = 255.0f;

	return static_cast<unsigned char>(scaled);
}


bool isValidHex32 (string str)
{
	if (str.size() != 8)
		return false;						// Deve essere lunga 8 caratteri

	for (char c : str) {
		if (!std::isxdigit(c))
			return false;					// Deve essere cifra esadecimale (0-9, a-f, A-F)
	}
	return true;
}


bool isValidInteger(string str)
{
	if (str.empty())
		return false;

	size_t i = 0;

	// Controlla segno iniziale
	if (str[i] == '+' || str[i] == '-')
	{
		++i;
		if (i == str.size())
			return false;		// solo segno, niente cifre
	}

	// Controlla che tutti i caratteri rimanenti siano cifre
	for (; i < str.size(); ++i) {
		if (!std::isdigit(str[i]))
			return false;
	}

	return true;
}

void ExportOBJ (string filename, Mesh m)
{
	stringstream verts, faces;
	for (unsigned int v = 0; v < m.X.size(); v++)
		verts << "v " << m.X[v] << " " << m.Y[v] << " " << m.Z[v] << endl;

	for (unsigned int f = 0; f < m.Face.size(); f++)
	{
		if (m.Face[f].Type == PolyType::TRI)
		{
			int v1, v2, v3;

			// v1
			if (m.Face[f].e1 >= 0)
				v1 = m.Edge[m.Face[f].e1].v1;
			else
				v1 = m.Edge[m.Face[f].e1 ^ -1].v2;

			// v2
			if (m.Face[f].e2 >= 0)
				v2 = m.Edge[m.Face[f].e2].v1;
			else
				v2 = m.Edge[m.Face[f].e2 ^ -1].v2;

			// v3
			if (m.Face[f].e3 >= 0)
				v3 = m.Edge[m.Face[f].e3].v1;
			else
				v3 = m.Edge[m.Face[f].e3 ^ -1].v2;

			faces << "f " << v1 + 1 << " " << v2 + 1 << " " << v3 + 1 << endl;
		}

		if (m.Face[f].Type == PolyType::QUAD)
		{
			int v1, v2, v3, v4;

			// v1
			if (m.Face[f].e1 >= 0)
				v1 = m.Edge[m.Face[f].e1].v1;
			else
				v1 = m.Edge[m.Face[f].e1 ^ -1].v2;

			// v2
			if (m.Face[f].e2 >= 0)
				v2 = m.Edge[m.Face[f].e2].v1;
			else
				v2 = m.Edge[m.Face[f].e2 ^ -1].v2;

			// v3
			if (m.Face[f].e3 >= 0)
				v3 = m.Edge[m.Face[f].e3].v1;
			else
				v3 = m.Edge[m.Face[f].e3 ^ -1].v2;

			// v4
			if (m.Face[f].e4 >= 0)
				v4 = m.Edge[m.Face[f].e4].v1;
			else
				v4 = m.Edge[m.Face[f].e4 ^ -1].v2;

			faces << "f " << v1 + 1 << " " << v2 + 1 << " " << v3 + 1 << " " << v4 + 1 << endl;
		}
	}
	ofstream obj;
	filename.append(".obj");
	obj.open(filename);
	obj << verts.str() << faces.str();
	obj.close();
}