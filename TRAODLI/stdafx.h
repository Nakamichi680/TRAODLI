#pragma once
#define MAX 256
class TRAODLI_IO_CLASS;
extern TRAODLI_IO_CLASS TRAODLI_IO;
typedef signed char			sbyte;
typedef unsigned char		ubyte;
typedef signed short		sword;
typedef unsigned short		uword;
typedef signed int			sdword;
typedef unsigned int		udword;
typedef signed __int64		sqword;
typedef unsigned __int64	uqword;
typedef float				sfloat;
#define RELEASE(x)		{ if (x != NULL) delete x;		x = NULL; }
#define RELEASEARRAY(x)	{ if (x != NULL) delete []x;	x = NULL; }

using namespace std;

#include <cassert>
#include <stdio.h>
#include <Stdlib.h>
#include <tchar.h>
#include <iostream>
#include <fstream>
#include <string>
#include <cctype>
#include <strstream>
#include <sstream>
#include <vector>
#include <iomanip>
#include <thread>
#include <atomic>
#include <mutex>
#include <algorithm>
#include <map>
#include <d3d9.h>
#include <unordered_map>
#include <unordered_set>
#include "windows.h"
#include "atlstr.h"
#include "Striper/RevisitedRadix.h"
#include "Striper/CustomArray.h"
#include "Striper/Adjacency.h"
#include "Striper/Striper.h"
extern ofstream msg_file_stream;
#include "OutMsgInterface.h"
extern D3DPRIMITIVETYPE primitiveType;