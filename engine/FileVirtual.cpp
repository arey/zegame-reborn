////////////////////////////////////////////////////////////////////////////////
//  Unité "FileVirtual.cpp"													  //	                                                                            //
//	Description : Classe TFileVirtual représentant un fichier virtuel pouvant //
//                être stocké aussi bien dans un gros fichier qu'en mémoire.   //
//                                                                            //
//  Copyright (C) 1999 Antoine Rey    antoine.rey@insa-lyon.fr                //
//                                    elric@i-france.com	                  //
//  Version      : beta 0.01                                                  //
//  Creation     : 02/12/1999 		                                          //
//  Last upgrade : <none>	                                                  //
////////////////////////////////////////////////////////////////////////////////

//---------------------------------------------------------------------- Include
#include <memory.h>			// utilisation des fonctions : memcpy, ...
#include <algorithm>
#include "game_files.h"		// Recherche des fichiers du jeu
#include "FileManager.h"	// Gestionnaire de fichiers
#include "FileVirtual.h"	// Header du fichier

//----------------------------------------------------------------------- Define
#include "win32_compat.h"	// BYTE, WORD, DWORD, LONG



////////////////////////////////////////////////////////////////////////////////
// Classe TFILEVIRTUAL                                                        //
////////////////////////////////////////////////////////////////////////////////

//=== Constructeur par défaut ================================================//
TFileVirtual::TFileVirtual():
	diskFile(NULL), ramFile(NULL)
{	iStartIndex = 0;
	iCursor = 0;
	iSize = 0;
	bFail = false;
	iType = FILE_VIRTUAL_NONE;
}
//----------------------------------------------------------------------------//

//=== Destructeur ============================================================//
TFileVirtual::~TFileVirtual()
{	}
//----------------------------------------------------------------------------//


//=== Lecture de 'size' octets du fichier dans buffer ========================//
// Renvoie le nb d'octets lus. Après la fin du fichier, le reste du buffer est mis à zéro
int TFileVirtual::read(void *buffer, int size)
{	if (size<=0) return 0;
	int dispo = ((iCursor>=0) && (iCursor<iSize)) ? std::min(size, iSize-iCursor) : 0;
	int lus = (dispo>0) ? readRaw(buffer, dispo) : 0;
	iCursor += lus;
	if (lus < size)
	{	memset((char*) buffer + lus, 0, size - lus);
		bFail = true;
	}
	return lus;
}
//----------------------------------------------------------------------------//

//=== Fonctions avancées de lecture ==========================================//
// - Lit un double-mot de 32 bits
int TFileVirtual::read32()
{	int dw;
	zg::readLE(*this, dw);
	return dw;	
}
// - Lit un mot de 16 bits
int TFileVirtual::read16()
{	short int w;
	zg::readLE(*this, w);
	return (int) w;
}
// - Lit un octet de 8 bits
int TFileVirtual::read8()
{	unsigned char b;
	zg::readLE(*this, b);
	return (int) b;
}
//----------------------------------------------------------------------------//

//=== Lit une ligne entière ==================================================//
// La ligne renvoyée finit toujours par '\n', que celles du fichier finissent par
// CR+LF, par LF, ou par la fin du fichier. Trop longue, elle est lue en plusieurs fois
char *TFileVirtual::fgetsFV(char *buffer,int size)
{	// [A OPTIMISER] largement
	if ((iCursor >= iSize) || (size < 3)) return NULL;
	char car = '\0';
	int i=0;
	while ((iCursor < iSize) && (i < size-2))
	{	if (read(&car, 1) != 1) break;
		if (car == '\n') break;
		if (car != '\r') buffer[i++] = car;
	}
	buffer[i++] = '\n';	// retour chariot
	buffer[i] = '\0';	// car de fin de ligne
	return buffer;
}
//----------------------------------------------------------------------------//

/////////////////////// Fin de la classe TFILEVIRTUAL //////////////////////////


////////////////////////////////////////////////////////////////////////////////
// Classe TDISKFILEVIRTUAL                                                    //
////////////////////////////////////////////////////////////////////////////////

//=== Constructeur ===========================================================//
TDiskFileVirtual::TDiskFileVirtual(const std::filesystem::path &file, int start, int s):
	TFileVirtual(), iodiskFile(NULL)
{	iStartIndex = start;
	iType = FILE_VIRTUAL_DISK;
	iSize = s;
	ioFileName = file;
    #ifndef CBUILDER
	diskFile = new ifstream(file, ifstream::binary | ifstream::in);
    #else
	diskFile = new ifstream(file, ifstream::binary | ifstream::in);    
    #endif
	Start();		// Se place au début du fichier lors de sa création
}
//----------------------------------------------------------------------------//


//=== Destructeur ============================================================//
TDiskFileVirtual::~TDiskFileVirtual()
{	diskFile->close();
	delete diskFile;
	if (iodiskFile != NULL) fclose(iodiskFile);
}
//----------------------------------------------------------------------------//


//=== Lecture de 'size' octets du fichier dans buffer ========================//
int TDiskFileVirtual::readRaw(void *buffer, int size)
{	diskFile->read((char*) buffer, size);
	return (int) diskFile->gcount();
}
//----------------------------------------------------------------------------//

//=== Se positionne à tel offset dans le fichier =============================//
int TDiskFileVirtual::seek(int offset)
{	iCursor = offset;
	diskFile->seekg(iStartIndex+iCursor);
	return 0;
}
//----------------------------------------------------------------------------//

//=== Se place au début du fichier virtuel ===================================//
int TDiskFileVirtual::Start()
{	return seek(0);
}
//----------------------------------------------------------------------------//

//=== Se déplace de delta octets par rapport à la direction ==================//
void TDiskFileVirtual::seekg(int delta, int dir)
{	// A partir ...
	switch (dir)
	{	// ... du Debut
		case beg : 
			diskFile->seekg(iStartIndex + delta);
			iCursor = delta;
			break;
		// ... de la Position Courante
		case cur : 
			diskFile->seekg(iStartIndex + iCursor + delta);
			iCursor += delta;
			break;
		// ... de la fin
		case end : 
			diskFile->seekg(iStartIndex + iSize + delta);
			iCursor = iSize + delta;
			break;
	}
}
//----------------------------------------------------------------------------//

//=== Ouvre le fichier FILE* =================================================//
bool TDiskFileVirtual::OpenIOFile()
{	if (iodiskFile != NULL) fclose(iodiskFile);
	iodiskFile = fopen(ioFileName.string().c_str(), "rb");
	if (iodiskFile==NULL) return false;
	return true;
}
//----------------------------------------------------------------------------//

///////////////////// Fin de la classe TDISKFILEVIRTUAL ////////////////////////


////////////////////////////////////////////////////////////////////////////////
// Classe TRAMFILEVIRTUAL                                                     //
////////////////////////////////////////////////////////////////////////////////

//=== Csonstructeur ==========================================================//
TRamFileVirtual::TRamFileVirtual(unsigned char* file, int start, int s):
	TFileVirtual()
{	iStartIndex = start;
	iType = FILE_VIRTUAL_RAM;
	ramFile = file;
	iSize = s;
}
//----------------------------------------------------------------------------//

//=== Destructeur ============================================================//
TRamFileVirtual::~TRamFileVirtual()
{	}
//----------------------------------------------------------------------------//

//=== Lecture de 'size' octets du fichier dans buffer ========================//
int TRamFileVirtual::readRaw(void *buffer, int size)
{	memcpy(buffer, &ramFile[iStartIndex+iCursor], size);
	return size;
}
//----------------------------------------------------------------------------//

//=== Se positionne à tel offset dans le fichier =============================//
int TRamFileVirtual::seek(int offset)	
{	iCursor = offset;
	return 0;
}
//----------------------------------------------------------------------------//

//=== Se déplace de delta octets par rapport à la direction ==================//
void TRamFileVirtual::seekg(int delta, int dir)
{	// A partir ...
	switch (dir)
	{	// ... du Debut
		case beg : iCursor = delta;	break;
		// ... de la Position Courante
		case cur : iCursor += delta; break;
		// ... de la fin
		case end : iCursor = iSize + delta; break;
	}
}
//----------------------------------------------------------------------------//

///////////////////// Fin de la classe TRAMFILEVIRTUAL /////////////////////////



////////////////////////////////////////////////////////////////////////////////
// Fonctions ANNEXES														  //	
////////////////////////////////////////////////////////////////////////////////

//=== Cherche le fichier dans les .pak =======================================//
static TFileVirtual* openInPak(char* name)
{	int where = FileManager->IsInPakFiles(name);
	if (where == 0) return NULL;
	// Récupère la description du fichier virtuel
	sVirtualFile* descFile = FileManager->GetFile(name);	
	// - Cas d'un fichier en mémoire
	if (where == 2) return new TRamFileVirtual(descFile->pData, descFile->iDataOffset, descFile->iZgfSize);
	// - Cas d'un fichier Disk : on ouvre le fichier .zgp et on se place au début du sous-fichier
	return new TDiskFileVirtual(zg::findDataFile(descFile->sZgpName), descFile->iZgfOffset, descFile->iZgfSize);
}
//----------------------------------------------------------------------------//

//=== Cherche le fichier sur le disk =========================================//
static TFileVirtual* openOnDisk(char* name)
{	std::error_code error;
	std::filesystem::path path = zg::findDataFile(name);
	if (path.empty()) return NULL;
	int size = (int) std::filesystem::file_size(path, error);
	if (error) return NULL;
	return new TDiskFileVirtual(path, 0, size);
}
//----------------------------------------------------------------------------//

//=== Ouvre un fichier virtuel ===============================================//
TFileVirtual* fopenFV(char* name)
{	// Regarde par quoi commencer à rechercher
	bool pakFirst = (FileManager->GetLookPreference() == FILEMANAGER_SEARCH_PAK);
	TFileVirtual* fileVirtual = pakFirst ? openInPak(name) : openOnDisk(name);
	if (fileVirtual == NULL) fileVirtual = pakFirst ? openOnDisk(name) : openInPak(name);
	return fileVirtual;
}
//----------------------------------------------------------------------------//

//=== Ferme un fichier virtuel ===============================================//
bool fcloseFV(TFileVirtual* file)
{	if (file == NULL) return true;
	// On supprime tout simplement l'instance du fichier
	delete file;
	return true;
}
//----------------------------------------------------------------------------//

//=== Lit le contenu d'un fichier virtuel dans un buffer =====================//
int freadFV(void *buffer, int size, TFileVirtual* file)
{	return file->read(buffer, size);
}
//----------------------------------------------------------------------------//

//=== Lit une ligne complète =================================================//
char *fgetsFV(char *buffer, int size, TFileVirtual* file)
{	return file->fgetsFV(buffer, size);
}
//----------------------------------------------------------------------------//

