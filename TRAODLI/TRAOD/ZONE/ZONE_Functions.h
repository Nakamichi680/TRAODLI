#pragma once
#include "Classes.h"


bool Export_ROOMS (MA_IMPORT &MA, string layername);

bool Export_OBJECTS (MA_IMPORT &MA, string layername);

bool ZONE_Write_Rooms (ostringstream &ZONE_ROOMS_DATA, vector <AOD_ZoneMesh> &MeshesList);

bool isValidZoneName (string layername, string append);