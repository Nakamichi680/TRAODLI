#include "stdafx.h"
#include "Classes.h"
#include "TRAOD/GMX/GMX_Functions.h"


/*------------------------------------------------------------------------------------------------------------------
Test del lettore/scrittore GMX: legge il GMX in ingresso, lo riscrive in <LEVEL>_TRAODLI\<LEVEL>.GMX (residenti in
testa, reGMX_filelist conservato), lo rilegge e lo confronta file per file con l'originale.
------------------------------------------------------------------------------------------------------------------*/
bool GMX_RoundTrip ()
{
	GMX_ARCHIVE original, rebuilt;
	msg(msg::TGT::FILE_CONS, msg::TYP::LOG) << "Reading " << TRAODLI_IO.file_gmx;
	if (!GMX_Read(TRAODLI_IO.file_gmx, original))
		return false;
	unsigned int nResident = 0;
	for (const GMX_FILE &f : original.files)
		nResident += f.resident;
	msg(msg::TGT::FILE_CONS, msg::TYP::LOG) << original.files.size() << " files (" << nResident << " resident), version " << original.version
											<< ", " << original.strings.size() << " reGMX_filelist strings";

	CreateDirectory(TRAODLI_IO.folder_output_lpwstr, NULL);
	string output = TRAODLI_IO.folder_output + TRAODLI_IO.level + ".GMX";
	if (!GMX_Write(output, original) || !GMX_Read(output, rebuilt))
		return false;
	bool identical = GMX_Compare(original, rebuilt) && original.strings == rebuilt.strings;
	if (original.strings != rebuilt.strings)
		msg(msg::TGT::FILE_CONS, msg::TYP::WARN) << "reGMX_filelist differs.";
	return identical;
}
