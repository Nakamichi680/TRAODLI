#include "stdafx.h"
#include "MA/MA_Classes.h"


vector <Face> MA_BuildTrisList (unsigned int nTris)
{
	vector <Face> output;
	for (unsigned int f = 0; f < nTris; f++)
	{
		Face temp;
		temp.v1 = 3 * f + 0;
		temp.v2 = 3 * f + 1;
		temp.v3 = 3 * f + 2;
		output.push_back(temp);
	}
	return output;
}