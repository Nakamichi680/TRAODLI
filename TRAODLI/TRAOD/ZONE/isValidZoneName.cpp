#include "stdafx.h"
#include "Classes.h"


bool isValidZoneName (string layername, string append)
{
	unsigned int num_IDs = 56;
	string ID[56];

	// Database dei nomi dei livelli e delle cutscene
	ID[0] = "PARIS1";				ID[1] = "PARIS1A";				ID[2] = "PARIS1B";				ID[3] = "PARIS1C";
	ID[4] = "PARIS2_1";				ID[5] = "PARIS2_2";				ID[6] = "PARIS2_3";				ID[7] = "PARIS2B";
	ID[8] = "PARIS2C";				ID[9] = "PARIS2D";				ID[10] = "PARIS2E";				ID[11] = "PARIS2F";
	ID[12] = "PARIS2G";				ID[13] = "PARIS2H";				ID[14] = "PARIS3";				ID[15] = "PARIS4";
	ID[16] = "PARIS4A";				ID[17] = "PARIS5";				ID[18] = "PARIS5A";				ID[19] = "PARIS5_1";
	ID[20] = "PARIS5_2";			ID[21] = "PARIS5_3";			ID[22] = "PARIS5_4";			ID[23] = "PARIS5_5";
	ID[24] = "PARIS6";				ID[25] = "PRAGUE1";				ID[26] = "PRAGUE2";				ID[27] = "PRAGUE3";
	ID[28] = "PRAGUE4";				ID[29] = "PRAGUE4A";			ID[30] = "PRAGUE5";				ID[31] = "PRAGUE5A";
	ID[32] = "PRAGUE3A";			ID[33] = "PRAGUE6";				ID[34] = "PRAGUE6A";			ID[35] = "CS_1_22";
	ID[36] = "CS_1_22D";			ID[37] = "CS_2_51";				ID[38] = "CS_2_51A";			ID[39] = "CS_6_2";
	ID[40] = "CS_6_16";				ID[41] = "CS_6_21A";			ID[42] = "CS_6_21B";			ID[43] = "CS_7_19";
	ID[44] = "CS_9_1";				ID[45] = "CS_9_12";				ID[46] = "CS_9_15B";			ID[47] = "CS_10_8";
	ID[48] = "CS_10_14";			ID[49] = "CS_12_1";				ID[50] = "CS_13_9";				ID[51] = "CS_14_4A";
	ID[52] = "CS_14_6";				ID[53] = "CS_15_10";			ID[54] = "CS_15_14";			ID[55] = "CS_15_24";
	
	for (unsigned int i = 0; i < num_IDs; i++)
	{
		

		for (unsigned int z = 0; z < 10; z++)			// Il level importer supporta fino a 10 zone (il massimo usato nel gioco è 7)
		{
			stringstream temp;
			temp << ID[i] << "_Z0" << z << "_" << append;
			//msg(msg::TGT::FILE_CONS, msg::TYP::DBG) << "temp | layername: " << temp.str() << "  |  " << layername;
			if (layername == temp.str())
				return true;
		}
	}

	return false;
}