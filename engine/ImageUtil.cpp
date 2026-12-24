////////////////////////////////////////////////////////////////////////////////
//  Unité "ImageUtil.cpp"													  //	                                                                            //
//	Description : Librairie regroupant diverses fonctions de manipulations	  //
//				  d'images													  //	
//                                                                            //
//  Copyright (C) 1999 Antoine Rey    antoine.rey@insa-lyon.fr                //
//                                    elric@i-france.com	                  //
//  Version      : beta 0.01                                                  //
//  Creation     : 29/11/1999 		                                          //
//  Last upgrade : <none>	                                                  //
////////////////////////////////////////////////////////////////////////////////

// --------------------------------------------------------------------- Include
#pragma warning(disable : 4100)

#include "ColorFormat.h"	// Fonctions de convertion entre les différents formats de couleurs
#include "ImageFile.h"		// Différents formats d'images
#include "FileVirtual.h"	// Fichiers virtuels (dans un .pak, en mémoire ou tout simplement sur le disk)
#include "ImageUtil.h"		// Header du fichier
#include "DDlib.h"			// DDLIB_COLOR_TRANSPARENT


// ----------------------------------------------------------- Fonctions annexes


//=== Charge une image d'un fichier dans une surface DirectDraw ==============//
IDirectDrawSurface4*  DDLoadAnyBitmapFromFile(IDirectDraw4 * pdd, TFileVirtual* file, int dx, int dy)
{	DDSURFACEDESC2          ddsd;
    IDirectDrawSurface4    *pdds  = NULL;
	TStdImage			   *image = NULL;

	// On essaye de charger un fichier en mémoire
	TImageLoader load;
	if (file == NULL) return NULL;
	image = load.LoadAnyImage(file);
	if (image == NULL) return NULL;	
		
	// On crée une surface pour cette image
	ZeroMemory(&ddsd, sizeof(ddsd));
    ddsd.dwSize = sizeof(ddsd);
    ddsd.dwFlags = DDSD_CAPS | DDSD_HEIGHT | DDSD_WIDTH;
    ddsd.ddsCaps.dwCaps = DDSCAPS_OFFSCREENPLAIN | DDSCAPS_SYSTEMMEMORY;
    ddsd.dwWidth = image->GetWidth();
    ddsd.dwHeight = image->GetHeight();
	if (pdd->CreateSurface(&ddsd, &pdds, NULL) != DD_OK) return NULL;
	
	// On copie l'image chargée dans la surface
	switch (image->GetBitPerPix())
	{	case 8  : CopyImage2Surface32b((TImage8b*) image, pdds); break;
		case 24 : CopyImage2Surface32b((TImage24b*) image, pdds); break;
	}
	delete image;

	return pdds;
}

IDirectDrawSurface4* DDLoadAnyBitmapFromFile(IDirectDraw4 * pdd, char* name, int dx, int dy)
{	IDirectDrawSurface4* pds = NULL;
	TFileVirtual *file = fopenFV(name);
	pds = DDLoadAnyBitmapFromFile(pdd, file, dx, dy);
	fcloseFV(file);
	return pds;
}
//----------------------------------------------------------------------------//


//=== Recharge une image dans une surface DirectDraw déjà existante ==========//
HRESULT DDReLoadAnyBitmapFromFile(IDirectDrawSurface4 *pdds, TFileVirtual* file)
{   TStdImage			   *image = NULL;
	
	// On essaye de recharger le fichier en mémoire
	TImageLoader load;
	if (file == NULL) return -1;
	image = load.LoadAnyImage(file);
	if (image == NULL) return -1;	
	if (pdds == NULL)
	{	delete image;
		return -1;
	}

	// On copie l'image chargée dans la surface
	switch (image->GetBitPerPix())
	{	case 8  : CopyImage2Surface32b((TImage8b*) image, pdds); break;
		case 24 : CopyImage2Surface32b((TImage24b*) image, pdds); break;
	}
	// On détruit l'image crée et l'on rend la main
	delete image;
    return 0;
}

HRESULT DDReLoadAnyBitmapFromFile(IDirectDrawSurface4 *pdds, char* name)
{	TFileVirtual *file = fopenFV(name);
	HRESULT hr = DDReLoadAnyBitmapFromFile(pdds, file);
	fcloseFV(file);
	return hr;
}
//----------------------------------------------------------------------------//


//=== Copie une image dans une surface XRGB8888 ==============================//
// La copie est bornée aux deux tailles. La partie de la surface que l'image ne
// couvre pas prend la couleur transparente.
template <class Pixel>
static void CopyImage2Surface(TStdImage* image, IDirectDrawSurface4 *surface, Pixel pixel)
{	DDSURFACEDESC2 ddsd;
	ZeroMemory(&ddsd, sizeof(ddsd));
    ddsd.dwSize = sizeof(ddsd);
	if (surface->Lock(NULL, &ddsd, DDLOCK_SURFACEMEMORYPTR, NULL) != DD_OK) return;

	const BYTE* dataSrc = (const BYTE*) image->GetDataAddr();
	for (int j=0 ; j < (int) ddsd.dwHeight ; j++)
	{	DWORD* dataDst = (DWORD*) ((BYTE*) ddsd.lpSurface + j * ddsd.lPitch);
		for (int i=0 ; i < (int) ddsd.dwWidth ; i++)
		{	const bool inside = i < image->GetWidth() && j < image->GetHeight();
			dataDst[i] = inside ? pixel(dataSrc + j * image->GetPitch(), i) : DDLIB_COLOR_TRANSPARENT;
		}
	}

	surface->Unlock(NULL);
}

void CopyImage2Surface32b(TImage8b* image, IDirectDrawSurface4 *surface)
{	const DWORD* palette = (const DWORD*) image->GetPalAddr();
	CopyImage2Surface(image, surface,
		[palette](const BYTE* line, int i) { return palette[line[i]] & 0x00FFFFFF; });
}

void CopyImage2Surface32b(TImage24b* image, IDirectDrawSurface4 *surface)
{	CopyImage2Surface(image, surface,
		[](const BYTE* line, int i)
		{ return ColorConvRGBto32(line[i*3+2], line[i*3+1], line[i*3]); });
}
//----------------------------------------------------------------------------//
