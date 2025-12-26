#pragma once
#include "Classes.h"
#include "MA/MA_Classes.h"


bool Export_MSH (MA_IMPORT &MA, string layername);

bool MSH_Write_Meshes (ostringstream &MSH_DATA, vector <AOD_ZoneMesh> &MeshesList);
