////////////////////////////////////////////////////////////////////////////////
//  Unité "DDSprites.cpp" : gestion des sprites et conversions de couleurs    //
//                                                                            //
//  Partie portable de l'ancien "DDlib.cpp" (legacy/win32_directx/), reprise  //
//  telle quelle. Les classes TDirectScreen et DDSurface sont implémentées    //
//  dans platform/sdl3/.                                                      //
//  Copyright (C) 1998 Antoine Rey                                            //
////////////////////////////////////////////////////////////////////////////////

//---------------------------------------------------------------------- include
#include "ZeNain.h"
#include "D3DLib.h"
#include "ImageUtil.h"
#include "FileVirtual.h"
#include "GameDebug.h"
#include "Consts.h"
#include "DDlib.h"

// Convertit une couleur (R,G,B) sur 32*3bits au format 16 bits 5:6:5 --------//
DWORD RGB16(DWORD Red,DWORD Green,DWORD Blue)
{
    static DWORD Col;

    Col = Red;
    Col<<=6;
    Col |= Green;
    Col<<=5;
    Col |= Blue;
    return Col;
};
DWORD RGB16(tHighColor Coul) // même chose en utilisant tHichColor
{
    static DWORD Col;

    Col = Coul.Red;
    Col<<=6;
    Col |= Coul.Green;
    Col<<=5;
    Col |= Coul.Blue;
    return Col;
};

DWORD RGB24(DWORD Red,DWORD Green,DWORD Blue)
{
    static DWORD col;
    col = Red;    col<<=8;
    col |= Green; col<<=8;
    col |= Blue;
    return col;
}

//----------------------------------------------------------------------------//

// Convertit une couleur (R,G,B) 24 bits (8:8:8) en (R,G,B) 16 bits (5:6:5)
tHighColor RGB24to16(DWORD Red,DWORD Green,DWORD Blue)
{
    tHighColor Col;
    Col.Red   = Red >> 3;    // 5 bits
    Col.Green = Green >> 2;  // 6 bits
    Col.Blue  = Blue >> 3;    // 5 bits;
    return Col;
};
//---------------------------------------------------------------------------//

DWORD RGBto16(DWORD Red,DWORD Green,DWORD Blue)
{  // ATTENTION = apprement ce n'est pas l'exacte méthode pour convertir les
   // composantes d'une couleur 24 bitsen 16 bits
   return RGB16(Red >>3, Green>>2, Blue>>3);
}

DWORD RGBto16(DWORD col) // Transforme (8:8:8) en (5:6:5)
{
    DWORD r,g,b;
    r = col & 0x00FF0000; r>>=16;
    g = col & 0x0000FF00; g>>=8;
    b = col & 0x000000FF;
    return RGBto16(r,g,b);
}
//----------------------------------------------------------------------------//

//============================================================================//
//                             GESTION DES SPRITES                            //
//============================================================================//

//==============================  Structures & Variables =====================//


SpriteFrameList *SFL = NULL;  // Liste officielle de la gestion des frames

//=== Lecture des structures d'un .spi, champ par champ ======================//
bool ReadFrInfo(TFileVirtual &file, FrInfo &info)
{	bool complet = zg::readText(file, info.Description);
	complet = zg::readLE(file, info.NbSprites) && complet;
	complet = zg::readLE(file, info.CoulFond) && complet;
	complet = zg::readLE(file, info.CoulOmbr) && complet;
	complet = zg::readLE(file, info.cfRGB) && complet;
	return zg::readLE(file, info.coRGB) && complet;
}
bool ReadSprInfo(TFileVirtual &file, SprInfo &info)
{	bool complet = zg::readLE(file, info.Num);
	complet = zg::readLE(file, info.Width) && complet;
	complet = zg::readLE(file, info.Height) && complet;
	complet = zg::readLE(file, info.CoordX) && complet;
	complet = zg::readLE(file, info.CoordY) && complet;
	complet = zg::readLE(file, info.GravX) && complet;
	return zg::readLE(file, info.GravY) && complet;
}
//----------------------------------------------------------------------------//



//========================== Fonctions =======================================//

////////////////////////////////////////////////////////////////////////////////
// Fonction Objet : SPRITEFRAME                                               //
////////////////////////////////////////////////////////////////////////////////
SpriteFrame::SpriteFrame(TDirectScreen *pScreen,int Width,int Height, SURFACEMEM surfMem)
:DDSurface(pScreen,Width,Height, surfMem)
{   NumFrame=0;
    NbSprites=0;
    SF_Suiv = SF_Prec = NULL;
    IDFrame = 0;   // Défini à zéro si pas donné
    BmpAlwaysIntoMemory = true;
    BmpLoadIntoMemory = false;
    Semaphore = 0;
    iStartSpriteIndex = -1;
}
//=== Constructeur n'allouant pas la mémoire pour IDirectDrawSurface =========//
SpriteFrame::SpriteFrame(int Width,int Height)
: DDSurface(Width,Height)
{  NumFrame=0;
   NbSprites=0;
   SF_Suiv = SF_Prec = NULL;
   IDFrame = 0;   // Défini à zéro si pas donné
   BmpAlwaysIntoMemory = true;
   BmpLoadIntoMemory = false;
   Semaphore = 0;
   iStartSpriteIndex = -1;   
}
//----------------------------------------------------------------------------//

//=== Destructeur ============================================================//
SpriteFrame::~SpriteFrame()
{
}
//----------------------------------------------------------------------------//

void SpriteFrame::CreateFrame(TDirectScreen *Screen,void* STLperso,const char* BitmapName,const char* SpiName,int NbFrame,SpriteFrame *New_Frame, int i_IDFrame,bool BmpToMem)
{   
	#ifndef NEW_FILE_MANAGER
	FILE *f;
	#else
	TFileVirtual *file = NULL;
	#endif	// NEW_FILE_MANAGER
    FrInfo SpiInfo;
    FrInfo* Spi = &SpiInfo;

    // Assigne son numéro d'identification à la frame
    IDFrame = i_IDFrame;

    // Vérifie l'état des noms des fichiers
    if ((BitmapName==NULL) || (SpiName==NULL))
            MessageError("SpriteFrame Constructor","Noms de fichiers non valides",99);

    // Charge le SPI
	#ifdef NEW_FILE_MANAGER
	file = fopenFV((char*) SpiName);
	if (file == NULL) 
	{	MessageError("Sprite Constructor","N'arrive pas à ouvrir le fichier",99);
		TRACEDBG("SpriteFrame::CreateFrame - Impossible de lire le .spi");
		return;
	}
    ReadFrInfo(*file, *Spi);
	#else
	AnsiString pathSpi = CheminApplication + SpiName;
	#ifdef CBUILDER
	if ((f = fopen(pathSpi.c_str(),"rb"))==NULL) MessageError("Sprite Constructor","N'arrive pas à ouvrir le fichier",99);
	#elif VISUALC
	if ((f = fopen(LPCSTR(pathSpi),"rb"))==NULL) MessageError("Sprite Constructor","N'arrive pas à ouvrir le fichier",99);
	#endif
	#endif // NEW_FILE_MANAGER
 
    // Informations de SpriteFrame
    strcpy(Description,SpiInfo.Description);
    NbSprites = SpiInfo.NbSprites;
    CoulFond = SpiInfo.CoulFond;
    CoulOmbr = SpiInfo.CoulOmbr;
    cfRGB = SpiInfo.cfRGB;
    coRGB = SpiInfo.coRGB;
	TRACEDBG("SpriteFrame::CreateFrame - NbSprites = %d\n", NbSprites);

    // Conserve le chemin+nom du fichier bmp
	#ifdef NEW_FILE_MANAGER
	BitmapPathName = new char [strlen(BitmapName)+1];
	strcpy(BitmapPathName, BitmapName);  // conserve le nom du bitmap
	#else
	AnsiString pathBmp = CheminApplication + BitmapName;
	#ifdef CBUILDER
	BitmapPathName = new char [strlen(pathBmp.c_str())+1];
	strcpy(BitmapPathName,pathBmp.c_str());  // conserve le nom du bitmap
	#elif VISUALC
	BitmapPathName = new char [strlen(LPCSTR(pathBmp))+1];
	strcpy(BitmapPathName,LPCSTR(pathBmp));  // conserve le nom du bitmap
	#endif	
	#endif	// NEW_FILE_MANAGER

    // Charge le Bitmap (si demandé)
	if (BmpToMem)
    {  
	   #ifndef NEW_FILE_MANAGER
	   #ifdef CBUILDER
	   pDDSurf = DDLoadBitmap(Screen->pDD,pathBmp.c_str(),PixWidth,PixHeight);
	   #elif VISUALC
	   pDDSurf = DDLoadBitmap(Screen->pDD,LPCSTR(pathBmp),PixWidth,PixHeight);
	   #endif
	   #else
	   //pDDSurf = DDLoadAnyBitmapFromFile(Screen->pDD, (char*) BitmapName, PixWidth, PixHeight);
	   DDReLoadAnyBitmapFromFile(pDDSurf, (char*) BitmapName);	
	   #endif // NEW_FILE_MANAGER
	   BmpLoadIntoMemory = true;                // bmp chargé en mémoire
       BmpAlwaysIntoMemory = true;
       // Couleur transparente suivant la résolution
       switch (SCREEN_BITS)
       { case  8 : ColorKey(CoulFond,CoulFond);break;
         case 16 : ColorKey(RGBto16(cfRGB),RGBto16(cfRGB)); break;
         case 32 : ColorKey(cfRGB,cfRGB);break;
         case 24 : ColorKey(cfRGB,cfRGB);break;
         default : ColorKey(0,0);  // Noir ou 1ère couleur de la palette
       }

    } else
    {  BmpLoadIntoMemory = false;               // bmp non chargé en mémoire
       BmpAlwaysIntoMemory = false;	  
    }

    // Informations de DDSurface
    DestRect.top = DestRect.left = SrcRect.top = SrcRect.left = 0;
    DestRect.bottom = SrcRect.bottom = PixHeight;
    DestRect.right = SrcRect.right = PixWidth;

    //--- On charge
    if (STLperso!=NULL)
    {	// --- S'occupe de répartir les sprites ds leur librairie ---
    	SprInfo SI;
    	SprInfo* SInfo = &SI;    	
		for (int compt=0; compt<NbSprites; compt++)
		{  
			#ifndef NEW_FILE_MANAGER
			fread(SInfo,sizeof(SprInfo),1,f);
			#else
			ReadSprInfo(*file, *SInfo);
			#endif
			((SpriteTileLib*) STLperso)->AddSprite(SI,CoulFond,CoulOmbr,cfRGB,coRGB,NbFrame,New_Frame);
    	}
    }
	#ifdef NEW_FILE_MANAGER
	fcloseFV(file);
	#endif	// NEW_FILE_MANAGER
}
////////////////////////////////////////////////////////////////////////////////


//=== Charge le bmp dans la IDirectDrawSurface ===============================//
void SpriteFrame::ReserveMemoryAndLoadBmp(LPDIRECTDRAW4 *pDD2)
{ if (!BmpLoadIntoMemory)  // Vérifie quand même si le bmp n'est pas déjà chargé
  {  // Alloue la mémoire nécessaire avant de charger le bitmap
     AllocateMemory(pDD2,VIDEO_MEMORY);
     // Charge le bmp
     DDReLoadBitmap(pDDSurf, BitmapPathName);

     // Couleur transparente suivant la résolution
       switch (SCREEN_BITS)
       { case  8 : ColorKey(CoulFond,CoulFond);break;
         case 16 : ColorKey(RGBto16(cfRGB),RGBto16(cfRGB)); break;
         case 32 : ColorKey(cfRGB,cfRGB);break;
         case 24 : ColorKey(cfRGB,cfRGB);break;
         default : ColorKey(0,0);  // Noir ou 1ère couleur de la palette
       }
     BmpLoadIntoMemory = true;   // Bmp chargé
  }
}
//----------------------------------------------------------------------------//

//=== Désalloue la mémoire utilisée par le bmp ===============================//
void SpriteFrame::DesallocateMemory(LPDIRECTDRAW4 *pDD2)
{ if (BmpLoadIntoMemory)         // Vérifie qu'un bmp est bien chargé en mémoire
  { pDDSurf->Release();          // Libère la DirectDrawSurface
    pDDSurf=NULL;
    BmpLoadIntoMemory = false;   // Mémoire libérée
  }
}
//----------------------------------------------------------------------------//

//=== Changement de Mode Vidéo ===============================================//
void SpriteFrame::ChangeVideoMode(LPDIRECTDRAW4 *pDD4)
{	// Libère la surface si un bmp est bien chargé en mémoire
	if (BmpLoadIntoMemory)
	{	pDDSurf->Release();          // Libère la DirectDrawSurface
		pDDSurf=NULL;
		BmpLoadIntoMemory = false;   // Mémoire libérée
	}

	// Alloue la mémoire nécessaire avant de charger le bitmap
	if (isTextureDirect3D)
	{	AllocateMemory(pDD4, TEXTURE_MEMORY);
	} else
	{	AllocateMemory(pDD4, VIDEO_MEMORY);
	}
	// Recharge le bmp
	DDReLoadBitmap(pDDSurf, BitmapPathName);

	// Couleur transparente suivant la résolution
	switch (SCREEN_BITS)
	{	case  8 : ColorKey(CoulFond,CoulFond);break;
		case 16 : ColorKey(RGBto16(cfRGB),RGBto16(cfRGB)); break;
		case 32 : ColorKey(cfRGB,cfRGB);break;
		case 24 : ColorKey(cfRGB,cfRGB);break;
		default : ColorKey(0,0);  // Noir ou 1ère couleur de la palette
	}
	BmpLoadIntoMemory = true;   // Bmp chargé
}
//----------------------------------------------------------------------------//

////////////////////////////////////////////////////////////////////////////////



////////////////////////////////////////////////////////////////////////////////
// Fonction Objet : SPRITEFRAMELIST                                           //
////////////////////////////////////////////////////////////////////////////////

SpriteFrameList::SpriteFrameList(void)      // Constructeur
{
    SF_List = NULL;                                // Pointe encore sur rien;
    NbFrame = 0;                                   // Encore aucune frame de chargée
}

// Ajoute une frame à la liste
//  => le numéro est souvent mis à -1 <=> n° donné automatiquement à la suite de la liste
SpriteFrame* SpriteFrameList::AddFrame(TDirectScreen *Screen,void* STLperso,const char* BitmapName,
                                const char* SpiName, int i_IDFrame,bool BmpToMem, bool texture)
{   SpriteFrame *New_Node;
    #ifndef NEW_FILE_MANAGER
	FILE *f;
	#else
	TFileVirtual *file;
	#endif	// NEW_FILE_MANAGER

	// Récupère la dimension de la frame contenue ds le BMP à l'offset 18 et 22
    unsigned short BmpWidth,BmpHeight;
    #ifndef NEW_FILE_MANAGER
    char temp[18];
    #endif	// NEW_FILE_MANAGER

	#ifndef NEW_FILE_MANAGER
    AnsiString path = CheminApplication + BitmapName;
	#ifdef CBUILDER
	if ((f = fopen(path.c_str(),"rb"))==NULL) MessageError("SpriteFrameList::AddFrame",path.c_str(),99);
	#elif VISUALC
	if ((f = fopen(LPCSTR(path),"rb"))==NULL) MessageError("SpriteFrameList::AddFrame",(char*) LPCSTR(path),99);
	#endif
    fread(temp,18,1,f); fread(&BmpWidth,2,1,f);
    fread(temp,02,1,f); fread(&BmpHeight,2,1,f);
    fclose(f);
	#else
	file = fopenFV((char*) BitmapName);
	if (file == NULL) MessageError("SpriteFrameList::AddFrame",(char*) BitmapName,99);
    if (file == NULL) return NULL;
    zg::skipBytes(*file, 18); zg::readLE(*file, BmpWidth);
    zg::skipBytes(*file, 2); zg::readLE(*file, BmpHeight);
    fcloseFV(file);
	#endif	// NEW_FILE_MANAGER

    // Si on doit charger le bmp en mémoire
    if (BmpToMem)
    { // Crée une nouvelle Frame de la taille requise ( dans l'éditeur seulement )
      if (!texture) 
	  {	New_Node = new SpriteFrame(Screen,BmpWidth,BmpHeight,VIDEO_MEMORY);
	  } else
      { New_Node = new SpriteFrame(Screen,BmpWidth,BmpHeight,TEXTURE_MEMORY);
	  }
    } else
    { New_Node = new SpriteFrame(BmpWidth,BmpHeight);
    };
    if (New_Node == NULL) MessageError("Problème de mémoire","SpriteFrameList::AddFrame",99);

    New_Node->CreateFrame(Screen,STLperso,BitmapName,SpiName,NbFrame,New_Node,i_IDFrame,BmpToMem);

    // Ajoute cette dernière à la liste
    New_Node->SF_Suiv = SF_List;
    New_Node->SF_Prec = NULL;
    if (SF_List!=NULL) SF_List->SF_Prec = New_Node;
    SF_List = New_Node;

    // Change quelques paramètres;
    SF_List->NumFrame = NbFrame;  // n° de frame suivante
    NbFrame++;

    return New_Node;
}
//----------------------------------------------------------------------------//

//=== Renvoie un ptr sur la frame ayant cet ID ===============================//
SpriteFrame* SpriteFrameList::GetFrame(int numIDFrame)
{   SpriteFrame* frame = SF_List;
    if ((frame!=NULL) && (frame->IDFrame!=numIDFrame)) frame = frame->SF_Suiv;
    return frame;
}
//----------------------------------------------------------------------------//

//=== Destructeur ============================================================//
SpriteFrameList::~SpriteFrameList(void)
{	// Supprime toutes les frames de la liste
	Clear();
}
//----------------------------------------------------------------------------//

//=== Supprime toutes les SpriteFrame de la liste ============================//
void SpriteFrameList::Clear()
{	SpriteFrame* frame = NULL;
	while (SF_List != NULL)
	{	frame = SF_List;
		SF_List = frame->SF_Suiv;
		delete frame;
		NbFrame--;
	}
}
//----------------------------------------------------------------------------//

//=== Fonction appelée après un chgt de Mode Vidéo ===========================//
void SpriteFrameList::ChangeSpriteFrameVideoMode(LPDIRECTDRAW4 *pDD4)
{	// Test les surfaces DirectDraw de la liste, et (si il le faut)
	// recrée les surfaces et recharge les bitmaps
	HRESULT hr;
	SpriteFrame* frame = SF_List;
	while (frame != NULL)
	{
		hr = frame->pDDSurf->IsLost();
		if (hr == DDERR_SURFACELOST)
		{	hr = frame->pDDSurf->Restore();
		}

		if (hr == DDERR_WRONGMODE)
		{	// Libère la surface si un bmp est bien chargé en mémoire et recharge le bmp
			frame->ChangeVideoMode(pDD4);
		}
			
		frame = frame->SF_Suiv;		// SpriteFrame suivante
	}
}
//----------------------------------------------------------------------------//

////////////////////////////////////////////////////////////////////////////////


////////////////////////////////////////////////////////////////////////////////
// Fonction Objet : SPRITETILE                                                //
////////////////////////////////////////////////////////////////////////////////

SpriteTile::SpriteTile(void)      // Constructeur
{
    Suiv = Prec = NULL;
    pFrame = NULL;
    TypeSprite = SPRITE_TILE_2D;
    NumFrame = NumSprite = 0;
}

// Affiche le sprite ds la surface choisie
void SpriteTile::DrawFast(int ScrX,int ScrY,DDSurface* pSurface)
{
    HRESULT hr;
    hr = pSurface->pDDSurf->BltFast(ScrX,ScrY,pFrame->pDDSurf,&SrcRect,DDBLTFAST_WAIT);
    if FAILED(hr) if (!pSurface->CheckSurfaces()) TraceErrorDD(hr,99);
};
////////////////////////////////////////////////////////////////////////////////

////////////////////////////////////////////////////////////////////////////////
// Fonction Objet : SPRITETILEPERSO                                           //
////////////////////////////////////////////////////////////////////////////////

SpriteTilePerso::SpriteTilePerso()    // Constructeur
{   GSprInf = new CGeneralSpriteInfos();   // Alloue la place requise
} 

SpriteTilePerso::~SpriteTilePerso()    // Destructeur
{   delete GSprInf;
}
////////////////////////////////////////////////////////////////////////////////


////////////////////////////////////////////////////////////////////////////////
// Fonction Objet : SPRITELIB                                                 //
////////////////////////////////////////////////////////////////////////////////

SpriteTileLib::SpriteTileLib(void)      // Constructeur
{
    SL_List = NULL;
    NbSprites = 0;
    SprIndex = NULL;
    nbFrames = 0;
    fileInaBmpName = NULL;
}

//=== Destructeur ============================================================//
SpriteTileLib::~SpriteTileLib()
{	// Vide toute la liste de sprites
	free(SprIndex);
	SpriteTile *sprite;
	while (SL_List!=NULL)
	{	sprite = SL_List;
		SL_List = SL_List->Suiv;
		delete sprite;
	}
}
//----------------------------------------------------------------------------//

// Rajoute un sprite de PERSONNAGE à la liste
// classe dérivée SPRITETILEPERSOLIB 
void SpriteTilePersoLib::AddSprite(SprInfo InfSprite,int CF,int CO,unsigned int RGBcf,unsigned int RGBco
                              ,int NumFr,SpriteFrame *pFr)
{
    SpriteTile *New_Node;

    // Crée un nouveau Sprite
    New_Node = new SpriteTilePerso();
    #ifdef DDLIB_DEBUG
    if (New_Node == NULL)
    { MessageError("Problème de mémoire","SpriteLib::AddSprite",99);
 	  #ifdef CBUILDER
	  Application->Terminate();
	  #else
	  _asm int 3;
	  #endif	  
    } 
    #endif
    // Lui injecte toutes les infos
    New_Node->CoordX = InfSprite.CoordX;
    New_Node->CoordY = InfSprite.CoordY;
    New_Node->Width  = InfSprite.Width;
    New_Node->Height = InfSprite.Height;
    New_Node->GravX  = InfSprite.GravX;
    New_Node->GravY  = InfSprite.GravY;
    New_Node->CoulFond = CF;
    New_Node->CoulOmbr = CO;
    New_Node->cfRGB = RGBcf;
    New_Node->coRGB = RGBco;
    New_Node->NumFrame = NumFr;
    New_Node->pFrame = pFr;

    New_Node->NumSprite = NbSprites;

    New_Node->SrcRect.left = InfSprite.CoordX;
    New_Node->SrcRect.top = InfSprite.CoordY;
    New_Node->SrcRect.right = InfSprite.CoordX+InfSprite.Width;
    New_Node->SrcRect.bottom = InfSprite.CoordY+InfSprite.Height;

    // Ajoute ce sprite à la liste
    New_Node->Suiv = SL_List;
    New_Node->Prec = NULL;
    if (SL_List!=NULL) SL_List->Prec = New_Node;
    SL_List = New_Node;

    NbSprites++; // Augmente le compteur de la liste
};

// Rajoute un sprite NORMAL à la liste
void SpriteTileLib::AddSprite(SprInfo InfSprite,int CF,int CO,unsigned int RGBcf,unsigned int RGBco
                              ,int NumFr,SpriteFrame *pFr)
{
    SpriteTile *New_Node;
                                             
    // Crée un nouveau Sprite 3D ou 2D
    if (pFr->isTextureDirect3D)
    { New_Node = new Sprite3DTile();
      ((Sprite3DTile*) New_Node)->Create3DSprite(D3DS->Get3DDevice(), 0x00001234,0x00001234, 0, 0, 1, 1, *pFr);
    }
    else
    { New_Node = new SpriteTile();
    }

    #ifdef DDLIB_DEBUG
    if (New_Node == NULL)
    {  MessageError("Problème de mémoire","SpriteLib::AddSprite",99);
       #ifdef CBUILDER
	   Application->Terminate();
	   #else
	   _asm int 3;
	   #endif
    }
    #endif
    // Lui injecte toutes les infos
    New_Node->CoordX = InfSprite.CoordX;
    New_Node->CoordY = InfSprite.CoordY;
    New_Node->Width  = InfSprite.Width;
    New_Node->Height = InfSprite.Height;
    New_Node->GravX  = InfSprite.GravX;
    New_Node->GravY  = InfSprite.GravY;
    New_Node->CoulFond = CF;
    New_Node->CoulOmbr = CO;
    New_Node->cfRGB = RGBcf;
    New_Node->coRGB = RGBco;
    New_Node->NumFrame = NumFr;
    New_Node->pFrame = pFr;

    New_Node->NumSprite = NbSprites;

    New_Node->SrcRect.left = InfSprite.CoordX;
    New_Node->SrcRect.top = InfSprite.CoordY;
    New_Node->SrcRect.right = InfSprite.CoordX+InfSprite.Width;
    New_Node->SrcRect.bottom = InfSprite.CoordY+InfSprite.Height;

    // Ajoute ce sprite à la liste
    New_Node->Suiv = SL_List;
    New_Node->Prec = NULL;
    if (SL_List!=NULL) SL_List->Prec = New_Node;
    SL_List = New_Node;

    NbSprites++; // Augmente le compteur de la liste
};

// Crée un tableau dynamique de pointers sur des sprites accessible par le n° du sprite
void SpriteTileLib::CreateSprIndex(void)
{
    // Vérifie si SprIndex est déjà utilisé
    if (SprIndex!=NULL)  free(SprIndex); // Ne peut libèrer la mémoire => à n'utiliser qu'1 fois

    // Alloue la mémoire nécessaire vers le tableau
    if ((SprIndex = (SpriteTile**) malloc(sizeof(SpriteTile*) * NbSprites)) == NULL)
    		MessageError("Problème de mémoire","SpriteTileLib::CreateSprIndex",99);
	TRACEDBG("SpriteTileLib::CreateSprIndex -  NbSprites = %d\n",NbSprites);
	for (int j=0 ; j < NbSprites ; j++) SprIndex[j]=NULL;
    // Y range les adresses des sprites
    SpriteTile* Sprite;
    Sprite = SL_List; // dernier sprite
    for (int i = NbSprites-1  ;  i >=0  ; i--)
       {
       	  SprIndex[i]=Sprite;
          Sprite = (SpriteTile*) Sprite->Suiv;
       }
}
//----------------------------------------------------------------------------//

//=== Changement du device3D de toute la liste ===============================//
void SpriteTileLib::ChangeD3DDevice(IDirect3DDevice3* device3D)
{	for (int i=0 ; i < vSprite3DList.size() ; i++)
	{	((Sprite3DTile*) vSprite3DList[i])->SetDirect3DDevice(device3D);
	}
}
//----------------------------------------------------------------------------//

//=== Ajoute un sprite 3D à la liste vSprite3DList ===========================//
void SpriteTileLib::AddSpriteTile3D(SpriteTile* sprite3D)
{	vSprite3DList.push_back(sprite3D);
}
//----------------------------------------------------------------------------//

////////////////////////////////////////////////////////////////////////////////

//======================= Fonctions annexes ==================================//

// SpriteDrawFast //////////////////////////////////////////////////////////////
// Dessine le sprite n° ??? dans la surface ??? en utilisant la transparence  //
void SpriteDrawFast(int ScX,int ScY,int NumSprite,DDSurface *pSurface,SpriteTileLib* STLperso)
{
    if ((NumSprite<0) || (STLperso==NULL) || (STLperso->SL_List==NULL)) return;  // vérifications
    if (NumSprite>=STLperso->NbSprites) return;

    // Remonte jusqu'au bon sprite de la SpriteListe
    SpriteTile *Sprite;
    HRESULT hr;
    // Sans "SprIndex", j'utilisais çà :
    // Sprite=STL->SL_List; for (int i=1; i < STL->NbSprites-NumSprite ; i++) Sprite=Sprite->Suiv;
    Sprite = STLperso->SprIndex[NumSprite];
    hr = pSurface->pDDSurf->BltFast(ScX,ScY,Sprite->pFrame->pDDSurf,&(Sprite->SrcRect),DDBLTFAST_WAIT | DDBLTFAST_SRCCOLORKEY);
    if FAILED(hr) if (!pSurface->CheckSurfaces()) TraceErrorDD(hr,99);
};
////////////////////////////////////////////////////////////////////////////////

// Sprite3DDraw ////////////////////////////////////////////////////////////////
void Sprite3DDraw(int ScX,int ScY,int NumSprite,DDSurface *pSurface,SpriteTileLib* STLperso)
{ if ((NumSprite<0) || (STLperso==NULL) || (STLperso->SL_List==NULL)) return;  // vérifications
    if (NumSprite>=STLperso->NbSprites) return;
    // Remonte jusqu'au bon sprite de la SpriteListe
    Sprite3DTile *Sprite3D;
    Sprite3D = (Sprite3DTile*) STLperso->SprIndex[NumSprite];
    Sprite3D->SpriteRender(ScX, ScY);
    //HRESULT hr = pSurface->pDDSurf->BltFast(ScX,ScY,Sprite->pFrame->pDDSurf,&(Sprite->SrcRect),DDBLTFAST_WAIT | DDBLTFAST_SRCCOLORKEY);
    //if FAILED(hr) if (!pSurface->CheckSurfaces()) TraceErrorDD(hr,99);
}
////////////////////////////////////////////////////////////////////////////////

// SpriteDraw //////////////////////////////////////////////////////////////////
void SpriteDraw(int ScX,int ScY,int NumSprite,DDSurface *pSurface,SpriteTileLib* STLperso)
{
    if ((NumSprite<0) || (STLperso==NULL) || (STLperso->SL_List==NULL)) return;  // vérifications
    if (NumSprite>=STLperso->NbSprites) return;

    // Remonte jusqu'au bon sprite de la SpriteListe
    SpriteTile *Sprite;
    HRESULT hr;
    // Sans "SprIndex", j'utilisais çà :
    // Sprite=STL->SL_List; for (int i=1; i < STL->NbSprites-NumSprite ; i++) Sprite=Sprite->Suiv;
    Sprite = STLperso->SprIndex[NumSprite];
    RECT DestRect;
    DestRect.top = ScY; DestRect.left = ScX;
    DestRect.bottom = ScY + Sprite->SrcRect.bottom - Sprite->SrcRect.top;
    DestRect.right  = ScX + Sprite->SrcRect.right - Sprite->SrcRect.left;
    hr = pSurface->pDDSurf->Blt(&DestRect,Sprite->pFrame->pDDSurf,&(Sprite->SrcRect),DDBLT_WAIT | DDBLT_KEYSRC , NULL);
    if FAILED(hr) if (!pSurface->CheckSurfaces()) TraceErrorDD(hr,99);
};
////////////////////////////////////////////////////////////////////////////////


int GravX(int NumSprite,SpriteTilePersoLib* STLperso)
{   SpriteTile *Sprite = STLperso->SprIndex[NumSprite];
    return -(Sprite->GravX);
};
int GravY(int NumSprite,SpriteTilePersoLib* STLperso)
{   SpriteTile *Sprite = STLperso->SprIndex[NumSprite];
/*  Sprite=STLperso->SL_List;
    for (int i=1; i < STLperso->NbSprites-NumSprite ; i++) Sprite=Sprite->Suiv; */
    return -(Sprite->GravY);
};

// CGENERALSPRITEINFOS /////////////////////////////////////////////////////////
float CGeneralSpriteInfos::Version = 1.00;               // n° de version

//=== Constructeur de la classe ----------------------------------------------//
CGeneralSpriteInfos::CGeneralSpriteInfos()
{

};
//----------------------------------------------------------------------------//

//=== Sauvegarde les informations contenue de cette structure ================//
void CGeneralSpriteInfos::SaveToFile(FILE &fichier)
{  // Sauve le rectangle de la zone au sol
   ZoneSol.SaveToFile(fichier);
   // Sauve ke centre de gravité du perso projeté au sol
   GravSol.SaveToFile(fichier);
   // Sauve la liste des sprites superposables
   ListAnimSuperp.SaveToFile(fichier);
   // Sauve le rectangle de la zone aux pieds
   ZonePied.SaveToFile(fichier);

   // Sauve les données tampons
   for (int i=0 ; i < 10 ; i++) fwrite(&temp[i],sizeof(int),1,&fichier);}
//----------------------------------------------------------------------------//

//=== Charge les informations contenue de cette structure ====================//
void CGeneralSpriteInfos::LoadFromFile(FILE &fichier)
{  // Charge le rectangle de la zone au sol
   ZoneSol.LoadFromFile(fichier);
   // Charge le centre de gravité du perso projeté au sol
   GravSol.LoadFromFile(fichier);
   // Charge la liste des sprites superposables
   ListAnimSuperp.LoadFromFile(fichier);
   // Charge le rectangle de la zone aux pieds
   ZonePied.LoadFromFile(fichier);

   // Charge les données tampons
   for (int i=0 ; i < 10 ; i++) zg::readLE(fichier, temp[i]);
}
void CGeneralSpriteInfos::LoadFromFile(TFileVirtual &fichier)
{  // Charge le rectangle de la zone au sol
   ZoneSol.LoadFromFile(fichier);
   // Charge le centre de gravité du perso projeté au sol
   GravSol.LoadFromFile(fichier);
   // Charge la liste des sprites superposables
   ListAnimSuperp.LoadFromFile(fichier);
   // Charge le rectangle de la zone aux pieds
   ZonePied.LoadFromFile(fichier);
   // Charge les données tampons
   for (int i=0 ; i < 10 ; i++) zg::readLE(fichier, temp[i]);
}
//----------------------------------------------------------------------------//


////////////////////////////////////////////////////////////////////////////////

// struct ZONERECT /////////////////////////////////////////////////////////////
//=== Sauvegarde les 4 coordonnées des 2 points du rectangle =================//
void ZoneRect::SaveToFile(FILE &fichier)
{  fwrite(&x1,sizeof(x1), 1, &fichier);
   fwrite(&y1,sizeof(y1), 1, &fichier);
   fwrite(&x2,sizeof(x2), 1, &fichier);
   fwrite(&y2,sizeof(y2), 1, &fichier);
}
//----------------------------------------------------------------------------//

//=== Charge les 4 coordonnées des 2 points du rectangle =====================//
void ZoneRect::LoadFromFile(FILE &fichier)
{  zg::readLE(fichier, x1);
   zg::readLE(fichier, y1);
   zg::readLE(fichier, x2);
   zg::readLE(fichier, y2);

   // Remplit le champs Enabled
   if ((x1!=-1) || (y1!=-1) || (x2!=-1) || (y2!=-1)) Enabled = true;
}
void ZoneRect::LoadFromFile(TFileVirtual &fichier)
{	zg::readLE(fichier, x1);
	zg::readLE(fichier, y1);
	zg::readLE(fichier, x2);
	zg::readLE(fichier, y2);
	// Remplit le champs Enabled
	if ((x1!=-1) || (y1!=-1) || (x2!=-1) || (y2!=-1)) Enabled = true;
}
//----------------------------------------------------------------------------//
////////////////////////////////////////////////////////////////////////////////

// struct ZONEORIENTRECT ///////////////////////////////////////////////////////
//=== Sauvegarde les 4 coordonnées des 2 points du rectangle =================//
void ZoneOrientRect::SaveToFile(FILE &fichier)
{  fwrite(&x1,sizeof(x1), 1, &fichier); fwrite(&y1,sizeof(y1), 1, &fichier);
   fwrite(&x2,sizeof(x2), 1, &fichier); fwrite(&y2,sizeof(y2), 1, &fichier);
   fwrite(&x3,sizeof(x3), 1, &fichier); fwrite(&y3,sizeof(y3), 1, &fichier);
   fwrite(&x4,sizeof(x4), 1, &fichier); fwrite(&y4,sizeof(y4), 1, &fichier);
}
//----------------------------------------------------------------------------//

//=== Charge les 4 coordonnées des 2 points du rectangle =====================//
void ZoneOrientRect::LoadFromFile(FILE &fichier)
{  zg::readLE(fichier, x1); zg::readLE(fichier, y1);
   zg::readLE(fichier, x2); zg::readLE(fichier, y2);
   zg::readLE(fichier, x3); zg::readLE(fichier, y3);
   zg::readLE(fichier, x4); zg::readLE(fichier, y4);

   // Remplit le champs Enabled
   if (   (x1!=-1) || (y1!=-1) || (x2!=-1) || (y2!=-1)
       || (x3!=-1) || (y3!=-1) || (x4!=-1) || (y4!=-1) ) Enabled = true;
}
void ZoneOrientRect::LoadFromFile(TFileVirtual &fichier)
{	zg::readLE(fichier, x1); zg::readLE(fichier, y1);
	zg::readLE(fichier, x2); zg::readLE(fichier, y2);
	zg::readLE(fichier, x3); zg::readLE(fichier, y3);
	zg::readLE(fichier, x4); zg::readLE(fichier, y4);
	// Remplit le champs Enabled
	if (   (x1!=-1) || (y1!=-1) || (x2!=-1) || (y2!=-1)
        || (x3!=-1) || (y3!=-1) || (x4!=-1) || (y4!=-1) ) Enabled = true;
}

//----------------------------------------------------------------------------//
////////////////////////////////////////////////////////////////////////////////

// struct ZONEPOINT ////////////////////////////////////////////////////////////
//=== Sauvegarde les 2 coordonnées ===========================================//
void ZonePoint::SaveToFile(FILE &fichier)
{  fwrite(&x,sizeof(x), 1, &fichier);
   fwrite(&y,sizeof(y), 1, &fichier);
}
//----------------------------------------------------------------------------//

//=== Charge les 2 coordonnées du point ======================================//
void ZonePoint::LoadFromFile(FILE &fichier)
{  zg::readLE(fichier, x);
   zg::readLE(fichier, y);
   // Remplit le champs Enabled
   if ((x!=-1) || (y!=-1)) Enabled = true;
}
void ZonePoint::LoadFromFile(TFileVirtual &fichier)
{	zg::readLE(fichier, x);
	zg::readLE(fichier, y);
	// Remplit le champs Enabled
	if ((x!=-1) || (y!=-1)) Enabled = true;
}
//----------------------------------------------------------------------------//
////////////////////////////////////////////////////////////////////////////////


// Classe ZONEANIMSUPERP ///////////////////////////////////////////////////////

//=== Ajoute un sprite superposable au vecteur ===============================//
void ZoneAnimSuperp::Add(int &i_x, int &i_y, int &i_numIDT, int &i_numIDS)
{  TabAnimSuperp.push_back(sanimsuperp(i_x,i_y,i_numIDT,i_numIDS));
}
//----------------------------------------------------------------------------//

//=== Sauvegarde le tableau d'anim superposées + un entier d'en-tête =========//
void ZoneAnimSuperp::SaveToFile(FILE &fichier)
{  // En-tête : entier (int) indiquant le nombre d'élément du vecteur
   int nbElem = TabAnimSuperp.size();
   fwrite(&nbElem,sizeof(nbElem), 1, &fichier);
   // Tout le vecteur
   for (int i=0; i < nbElem; i++)
   { fwrite(&TabAnimSuperp[i].x,sizeof(TabAnimSuperp[i].x), 1, &fichier);
     fwrite(&TabAnimSuperp[i].y,sizeof(TabAnimSuperp[i].y), 1, &fichier);
     fwrite(&TabAnimSuperp[i].numIDTypeObjSprite,sizeof(TabAnimSuperp[i].numIDTypeObjSprite), 1, &fichier);
     fwrite(&TabAnimSuperp[i].numIDSpriteSuperpose,sizeof(TabAnimSuperp[i].numIDSpriteSuperpose), 1, &fichier);
   }
}
//----------------------------------------------------------------------------//

//=== Charge le tableau d'anims superposées ==================================//
void ZoneAnimSuperp::LoadFromFile(FILE &fichier)
{  // Lit l'en-tête
   int nbElem;
   zg::readLE(fichier, nbElem);
   // Puis tout le vecteur
   int x, y, n, m;
   for (int i=0 ; i<nbElem; i++)
   {  // Lit 3 entiers
      zg::readLE(fichier, x);
      zg::readLE(fichier, y);
      zg::readLE(fichier, n);
      zg::readLE(fichier, m);
      Add(x,y,n,m);  // Puis les ajoute au vecteur
   }
}
void ZoneAnimSuperp::LoadFromFile(TFileVirtual &fichier)
{  // Lit l'en-tête
   int nbElem;
   zg::readLE(fichier, nbElem);
   // Puis tout le vecteur
   int x, y, n, m;
   for (int i=0 ; i<nbElem; i++)
   {  // Lit 3 entiers
      zg::readLE(fichier, x);
	  zg::readLE(fichier, y);
	  zg::readLE(fichier, n);
	  zg::readLE(fichier, m);
      Add(x,y,n,m);  // Puis les ajoute au vecteur
   }
}
//----------------------------------------------------------------------------//

//=== Renvoie vrai si le sAnimSuperp correspondant à ce n° existe ============//
bool ZoneAnimSuperp::Existe(int num_ID)
{ for (unsigned int i=0; i < TabAnimSuperp.size() ; i++)
  { if (TabAnimSuperp[i].numIDTypeObjSprite == num_ID) return true;
  }
  return false;
}
//----------------------------------------------------------------------------//

//=== Renvoie les coords du sprite de n°num_ID ===============================//
void ZoneAnimSuperp::GetCoord(int num_ID, int &xs,int &ys)
{ for (unsigned int i=0; i < TabAnimSuperp.size() ; i++)
  { if (TabAnimSuperp[i].numIDTypeObjSprite == num_ID)
    { xs = TabAnimSuperp[i].x;
      ys = TabAnimSuperp[i].y;
      return;
    }
  }  // Si on arrive ici, c'est que le sprite n'existe pas
}
//----------------------------------------------------------------------------//


//=== Renvoie les coords du sprite de n°num_ID ===============================//
void ZoneAnimSuperp::SetCoord(int num_ID, int &xs,int &ys)
{ for (unsigned int i=0; i < TabAnimSuperp.size() ; i++)
  { if (TabAnimSuperp[i].numIDTypeObjSprite == num_ID)
    { TabAnimSuperp[i].x = xs;
      TabAnimSuperp[i].y = ys;
      return;
    }
  }  // Si on arrive ici, c'est que le sprite n'existe pas
}
//----------------------------------------------------------------------------//

//=== Renvoie le n°ID du sprite superposable correspondant au n°ID du type d'objet
int ZoneAnimSuperp::GetIDS(int num_IDT)
{ for (unsigned int i=0; i < TabAnimSuperp.size() ; i++)
  { if (TabAnimSuperp[i].numIDTypeObjSprite == num_IDT)
    { return TabAnimSuperp[i].numIDSpriteSuperpose;
    }
  }
  return 0;
}
//----------------------------------------------------------------------------//


////////////////////////////////////////////////////////////////////////////////

