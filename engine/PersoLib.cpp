////////////////////////////////////////////////////////////////////////////////
//   UNITE : Définitions des Personnages 		"PersoLib.cpp"                //
//                                                                            //
//	 Begin 02/07/98															  //
////////////////////////////////////////////////////////////////////////////////

#include <cmath>
#include <algorithm>
#include <math.h>
#include "ZeNain.h"
#include "MapLib.h"
#include "GestFile.h"
#include "DDLibAsm.h"
#include "DIlib.h"
#include "WorldSimulation.h"
#include "GameDebug.h"
#include "Animall.h"
#include "TimeClock.h"			// Gestion de l'horloge du jeu
#include "ScnEvents.h"			// Constantes 
#include "FileVirtual.h"		// Fichiers virtuels (dans un .pak, en mémoire ou tout simplement sur le disk)
#include "MapZone.h"			// Zones au sol
#include "PNJLib.h"				// Gestion des PNJ
#include "SoundEffect.h"		// Designe le bruitage approprie suivant la situation
#include "SoundEffectID.h"		// ID de tous les effets sonores disponibles
#include "MemLib.h"				// Lib. d'outils de communications (semaphores...)
#include "ForceFeedbackEffectManager.h"	// Rassemble tous les effets pour joystick a retour de force
#ifdef CBUILDER
#include "DDLibEditor.h"
#endif
#include "PersoLib.h"			// Son Header


Personnage *Hero= NULL,*Ogre = NULL;

//#define PERSOLIB_DEBUG
eCollideMode COLLIDE_MODE = COLLIDE_ZONE;   // collisions utilisant la zone-perso au sol

#define MAX_DECAL_PIXELS  9					// Nb maximal de pixels que le perso ait droit de se décaler tout seul lors des collisions
const double RACINEde2 = sqrt(2);

//--- Liste de tous les modèles de personnages du jeu ---
Character* ListeCharacters[NbCharacters];   // Liste des personnages du jeu

// Constructeur --------------------------------------------------------------//
Character::Character(int characType, int status):
    CharacterType(characType), // Indique le type de modèle qu'il représente :  HERO, OGRE ...
	iCharacterStatus(status)
{   // Librairies d'animations ou de transitions non encore chargées
    AnimSpriteLib = NULL;
    AnimTransLib = NULL;
    peNbAnim = peNbTrans = 0;    	    // aucune animation ou transitions

    // défini la librairie de sprites à utiliser d'aprés son type de character
	// <=> STLPersonnage = STLModelePersos[CharacterType]
    switch (CharacterType)
    {   case (HERO1) : STLPersonnage = STLHero; break;
        case (OGRE1) : STLPersonnage = STLOgre; break;
		case (NAINRENEGAT1) : STLPersonnage = STLModelePersos[NAINRENEGAT1]; break;
		case (MOINE1) : STLPersonnage = STLModelePersos[CharacterType]; break;
		case (NAIN1) : STLPersonnage = STLModelePersos[CharacterType]; break;				
        default : STLPersonnage = NULL;  // à exclure
    }

    // S'occupe de la gestion des sprites superposables
    nbMembres = cNbMembresDuCorpsHumains;          // par défaut, on prends celui du corps humains
    ObjetFrame = new ClisteObjetFrame[nbMembres];  // Tableau de nbMembres d'un tableau d'ObjetFrame

    // Initialise la Librairie des frames superposées du personnage
    FrameSuperpList = new SpriteFrameList();
    // Initialise la Librairie des sprites à superposer sur le perso
    STLFrameSuperp = new SpriteTileLib();
}
//----------------------------------------------------------------------------//

// Charge les informations sur Transitions & Animations ----------------------//
void Character::LoadIna(const char *InaName,SpriteTilePersoLib **STLPerso)
{   //  appelle la fonction LoadFileIna de "Animall.cpp"
    // Attention : Répertoire NON complet    modifié le 5/12/98
    char InaNameTresShort[ZENAIN_MAX_CHAR];
	strcpy(InaNameTresShort, InaName);	
    LoadFileIna(InaNameTresShort, &AnimSpriteLib, &AnimTransLib, &peNbAnim, &peNbTrans, STLPerso, this);
};
//----------------------------------------------------------------------------//

//=== Sauvegarde toutes les informations sur les sprites d'un personnage =====//
void Character::SaveToFileInfoSprites(FILE &fichier)
{  // Remplissage de l'en-tête du bloc du fichier
   // Version du fichier
//   fichier << CGeneralSpriteInfos::Version;
    fwrite(&CGeneralSpriteInfos::Version,sizeof(CGeneralSpriteInfos::Version), 1, &fichier);
   // Nombre de sprites
 //  fichier << STLPersonnage->NbSprites;
    fwrite(&STLPersonnage->NbSprites,sizeof(STLPersonnage->NbSprites), 1, &fichier);

    SpriteTilePerso *Sprite;
    // Parcours toute la liste des sprites du perso
    for (int num = 0; num < STLPersonnage->NbSprites ; num++)
      {  Sprite = (SpriteTilePerso*) STLPersonnage->SprIndex[num];      // se place sur le bon sprite
         Sprite->GSprInf->SaveToFile(fichier);
      }
}
//----------------------------------------------------------------------------//

//=== Charge toutes les informations sur les sprites d'un personnage =========//
void Character::LoadFromFileInfoSprites(FILE &fichier)
{  // Remplissage de l'en-tête du bloc du fichier
   // Version du fichier
    float Version;
    zg::readLE(fichier, Version);
    // ATTENTION : Avant le 05/03/99 je mettais directement cette valeur dans STLPersonnage->NbSprites.
    //             Or, lorsque l'on rajoute des frames au fichier *.ina -> on rajoute des sprites
    int NbMdlSprites = 0;
    zg::readLE(fichier, NbMdlSprites);
    SpriteTilePerso *Sprite;
    // Parcours toute la liste des sprites du perso
    for (int num = 0; (num < NbMdlSprites) && (num < STLPersonnage->NbSprites) ; num++)
	{	Sprite = (SpriteTilePerso*) STLPersonnage->SprIndex[num];      // se place sur le bon sprite
		Sprite->GSprInf->LoadFromFile(fichier);
	}
}
void Character::LoadFromFileInfoSprites(TFileVirtual &fichier)
{  // Remplissage de l'en-tête du bloc du fichier
   // Version du fichier
    float Version;
    zg::readLE(fichier, Version);
    // ATTENTION : Avant le 05/03/99 je mettais directement cette valeur dans STLPersonnage->NbSprites.
    //             Or, lorsque l'on rajoute des frames au fichier *.ina -> on rajoute des sprites
    int NbMdlSprites = 0;
	zg::readLE(fichier, NbMdlSprites);
    SpriteTilePerso *Sprite = NULL;
    // Parcours toute la liste des sprites du perso
    for (int num = 0; (num < NbMdlSprites) && (num < STLPersonnage->NbSprites) ; num++)
	{	Sprite = (SpriteTilePerso*) STLPersonnage->SprIndex[num];      // se place sur le bon sprite
		Sprite->GSprInf->LoadFromFile(fichier);
	}
}
//----------------------------------------------------------------------------//




//=== Load fichier MDL =======================================================//
// Charge tout le contenu du fichier .mdl contenant toutes les informations
// de chaque tiles des anims du persos ...
void Character::LoadMdl(const char* MdlName)
{ 
  #ifndef NEW_FILE_MANAGER		
  FILE *f;
  // Ouvre le fichier binaire en lecture
  if ((f = fopen(MdlName,"rb"))==NULL)
           MessageBoxA(NULL,"Impossible de lire le fichier",MdlName,1);
  LoadFromFileInfoSprites(*f);
  fclose(f);
  #else
  TFileVirtual *file = NULL;
  // Ouvre le fichier binaire en lecture
  file = fopenFV((char*) MdlName);
  if (file == NULL)
  { MessageBoxA(NULL,"Impossible de lire le fichier",MdlName,1);
    return;
  }
  LoadFromFileInfoSprites(*file);
  fcloseFV(file);		
  #endif // NEW_FILE_MANAGER	
}
//----------------------------------------------------------------------------//
//=== Charge les bmp relié à cet objet =======================================//
void Character::AllocateObjetBmp(int NumObjet)
{  // Recherche pour chaque membres du personnage dans la liste des bmp si l'image
   // est chargé ou non et la charge dans ce cas
   // Pour chaque membre du perso
   for (int m=0; m<nbMembres; m++)
   { // Pour chaque frame correspondant à l'un de ces membres
     for (uint i=0; i < ObjetFrame[m].TabObjetFrame.size() ; i++)
     { // Si cette frame correspond à l'objet
       if (ObjetFrame[m].TabObjetFrame[i].numIDTypeObjet == NumObjet)
       { int numFrame = ObjetFrame[m].TabObjetFrame[i].numFrameAnimSuperposee;
         // On cherche la bonne frame
         SpriteFrame* frame = FrameSuperpList->SF_List;
         if ((frame!=NULL) && (frame->IDFrame!=numFrame)) frame = frame->SF_Suiv;
         #ifdef PERSOLIB_DEBUG
         if (frame==NULL)
         {  MessageBoxA(NULL,"Frame non trouvée !","Personnage::AllocateObjetBmp",1);
            Application->Terminate();
         }
         #endif
         // Regarde si la frame n'est pas déjà chargée
         if (!frame->BmpAlwaysIntoMemory)
         { if ((!frame->BmpLoadIntoMemory) && (frame->Semaphore==0))
           {  // On doit charger la frame en mémoire à partir du bmp sur DD
              frame->ReserveMemoryAndLoadBmp(&DS->pDD);
           }
           frame->Semaphore++;     // Un autre user utilise cette frame
         }
       }
     }
   }
}
//----------------------------------------------------------------------------//

//=== Désalloue la mémoire occupée par les bmp représentant cet objet ========//
void Character::DesallocateObjetBmp(int NumObjet)
{  // Recherche pour chaque membres du personnage dans la liste des bmp si l'image
   // est chargé ou non et la désalloue s'il il faut
   // Pour chaque membre du perso
   for (int m=0; m<nbMembres; m++)
   { // Pour chaque frame correspondant à l'un de ces membres
     for (uint i=0; i < ObjetFrame[m].TabObjetFrame.size() ; i++)
     { // Si cette frame correspond à l'objet
       if (ObjetFrame[m].TabObjetFrame[i].numIDTypeObjet == NumObjet)
       { int numFrame = ObjetFrame[m].TabObjetFrame[i].numFrameAnimSuperposee;
         // On cherche la bonne frame
         SpriteFrame* frame = FrameSuperpList->SF_List;
         if ((frame!=NULL) && (frame->IDFrame!=numFrame)) frame = frame->SF_Suiv;
         #ifdef PERSOLIB_DEBUG
         if (frame==NULL)
         {  MessageBoxA(NULL,"Frame non trouvée !","Personnage::DesallocateObjetBmp",1);
            Application->Terminate();
         }
         #endif
         // Regarde si la frame n'est pas déjà chargée
         if (!frame->BmpAlwaysIntoMemory)
         { if ((frame->BmpLoadIntoMemory) && (frame->Semaphore==1)) // Si c'est le seul à utiliser cette frame
           {  // On doit charger la frame en mémoire à partir du bmp sur DD
              frame->DesallocateMemory(&DS->pDD);
           }
           frame->Semaphore--;     // Un user de moins utilise cette frame
         }
       }
     }
   }
}
//----------------------------------------------------------------------------//
///////////////////////// FIN DE LA CLASSE CHARACTER ///////////////////////////

//=== Chgt de mode vidéo en plein cours du jeu ===============================//
void  ChangeListeCharactersVideoMode()
{	for (int i=0 ; i < NbCharacters ; i++)
	{	ListeCharacters[i]->FrameSuperpList->ChangeSpriteFrameVideoMode(&DS->pDD);
	}
}
//----------------------------------------------------------------------------//


////////////////////////////////////////////////////////////////////////////////
// Fonctions Objets : PERSONNAGE											  //
////////////////////////////////////////////////////////////////////////////////

// Constructeur --------------------------------------------------------------//
Personnage::Personnage(int PersoType):
	PhysicObject(PHYSICOBJECT_ORGANIC),
	GameObject(START_ID_ANY_PERSOS),
    ModelePersoType(PersoType)     // Type de personnage : HERO, OGRE, NAIN	
{
    peEtat = peFutEtat = peOldEtat = ARRET1;
    peCollideEtat = NOSTATE;
    peCollideDirection = -1;	// Aucune collision initialement
    ArmeEnMain = NOWEAPON;
    peSpeed = peFutSpeed = peOldSpeed = pedVit = 0;
	peOldUserFutSpeed = peUserFutSpeed = 100;
    peAccelerate = true;
    peSpeedTrans = false;
    peAllCollisions = true;     // Toutes les collisions sont activées
	peHasJustCollide = false;
    peNumSprite = 0;
	peSprNumLib = 0;
    peDirection = peFutDirection = or_S;
	SetCoords(5,4.5);
    
    //--- Attribue un modèle/squelette à ce nouveau perso ---
    ModelePerso = ListeCharacters[ModelePersoType];
	
	uLastActionUse = 0;
	uTimeIntActionUse = 1200;	// 1.2 s
	uLastActionHit = 0;
	uTimeIntActionHit = 800;	// 0.8 s

	peAnimSpeed = 1.0;			// Vitesse d'animation par défaut
	peNumSpriteInterm = 0;

	iEndAnimSynchro = -1;		// Aucune synchronisation de fin d'anim

	uLastCollisionTime = 0;		
	uTimeIntCollision = 5000;	// 5 sec

	uLastHurtTime = uLastHealTime = 0;
	bKeyKDown = false;
}
//----------------------------------------------------------------------------//

//=== Positionne le perso sur le niveau ======================================//
void Personnage::SetPosition(double x, double y)
{  PersoNivX = x;
   PersoNivY = y;
   PersoNivXY2UV();
   PersoNivXYtoPeXY();
}
//----------------------------------------------------------------------------//

// Correspondance Clavier / Etats --------------------------------------------//
void Personnage::Keyb2FutEtat(void)
{
    // Une pression sur K ne compte qu'une fois : maintenue, elle retuait le héros à peine relevé
    // Utiliser le relève aussi : K n'a pas d'équivalent sur la manette
    bool bKeyK = (Key_K || ((peEtat == MORT1) && Key_SPACE)) && !bKeyKDown;
    bKeyKDown = Key_K || Key_SPACE;
    // Rien n'empêche le héros de mourir : frapper au même moment l'en sauvait
    if ((peFutEtat == MEURT1) || (peEtat == MEURT1))
    {	peFutEtat = MEURT1; peFutDirection = peDirection;
		return;
    }

    // ** Nouvelles positions demandées
    if ((bKeyK) && (peFutEtat != MEURT1) && (peEtat != MEURT1))
    {	if ((peFutEtat != MORT1) && (peEtat != MORT1))
		{	peFutEtat = MEURT1; peFutDirection = peDirection; 
		} else
		if ((peFutEtat != RESSUSCITE1) && (peEtat != RESSUSCITE1))
		{	peFutEtat = RESSUSCITE1; peFutDirection = peDirection; 
		}
	}
	else
    if (Key_SPACE)	// Se prend un coup ds la tetê
     { peFutEtat = PRENDCOUP1; peFutDirection= peDirection;

       //*** [ACF] [TEST] [DEBUG] ***
       // Si il est devant un objet du décors qui est un vase, on le casse
       if (FrontObject.occupee)
       {  // SANS L'UTILISATION DES SCRIPTS
		  /*if (FrontObject.decors->Element != NULL)
          if (FrontObject.decors->Element->numAnimTileDecorsID == 1) // BOCAL1
          {	if ((FrontObject.decors->peEtat==ARRET1) && (FrontObject.decors->peFutEtat==ARRET1)
          		&& (FrontObject.decors->peFutDirection==FrontObject.decors->peDirection))
       		{ if ((rand() % 2) == 1) FrontObject.decors->peFutEtat=BRISE1;
         	  else FrontObject.decors->peFutEtat=BRISE2;
       		}
          }*/
		  
		  // Vérifie si le personnage peut réitérer son action 'utiliser'
		  // -> l'intervalle de temps entre ces 2 mêmes actions doit dépasser son tps de réponse
		  unsigned int currentTime = GameHistory->GetTime();
		  if ((currentTime - uLastActionUse) > uTimeIntActionUse)
		  {	  
 			  uLastActionUse = currentTime;
			  CreateEvent( EVENTS_STATUS_DIRECT, EVENTS_TYPE_JOUEUR, 
 						   SCN_TRIGGER_PLAYER_UTILISER, FrontObject.decors);
		  }
       }
     }
    else
    if (Key_LCTRL)	// Donne un coup
    {  switch (ArmeEnMain)
       {	case NOWEAPON	: peFutEtat = DONNECOUP1; break;
			case EPEE1		: peFutEtat = COUPEPEE1; break;
			case PETOIRE1	: peFutEtat = TIRER1; break;
       }
       peFutDirection = peDirection;
    }
    else
    if (Key_GRAVE == EVENTKEY_APPUYE)  // Change d'arme
    {  ArmeEnMain++;
       if (ArmeEnMain >= NbWeapons) ArmeEnMain = 0;
    }
    else
        //  Aucune touche de direction appuyée, ni entrain de tourner, ni dans un état d'attente ou d'arrêt
        //  => on s'arrête
    if (    (!Key_K) && (!Key_SPACE) && (!Key_LCTRL) && (!Key_GRAVE) 
         && (!Key_UP) && (!Key_DOWN) && (!Key_RIGHT) && (!Key_LEFT)
     	 && (!Key_npE) && (!Key_npSE) && (!Key_npS) && (!Key_npSO)
         && (!Key_npO) && (!Key_npNO) && (!Key_npN) && (!Key_npNE)
         //&& (peFutDirection==peDirection)
         && ((peFutEtat!=TOURNER1) || (peFutEtat!=TOURNER2) || (peFutEtat!=DEMITOUR1))
         && (peEtat!=ARRET1) && (peEtat!=STAND1) && (peEtat!=MORT1) && (peEtat!=SAUTE1)
         && (peEtat!=DEMITOUR1) && (peEtat!=RESSUSCITE1)
		 && (peFutEtat!=MEURT1))
      { peFutEtat = ARRET1; peFutDirection= peDirection;
      }
    else
	// On le fait sauter sans trop d'élan
	if ( (Key_BACKSLASH) &&  
	 	 ( (peEtat==ARRET1) || (peEtat==MARCHE1) || (peEtat==COURSE1) || (peEtat==STAND1))
		 )
	{	peFutEtat = SAUTE1;
	} 
	else
	
	// PRIORITE aux touches fléchées
	// Si une des touches de direction est appuyée :
    if ((Key_UP) || (Key_DOWN) || (Key_RIGHT) || (Key_LEFT))
      {
        if ((Key_UP) && (!Key_DOWN) && (!Key_RIGHT) && (!Key_LEFT)) peFutDirection = or_N;
        else if ((Key_UP) && (!Key_DOWN) && (Key_RIGHT) && (!Key_LEFT)) peFutDirection = or_NE;
        else if ((Key_UP) && (!Key_DOWN) && (!Key_RIGHT) && (Key_LEFT)) peFutDirection = or_NO;

        else if ((!Key_UP) && (Key_DOWN) && (!Key_RIGHT) && (!Key_LEFT)) peFutDirection = or_S;
        else if ((!Key_UP) && (Key_DOWN) && (Key_RIGHT) && (!Key_LEFT)) peFutDirection = or_SE;
        else if ((!Key_UP) && (Key_DOWN) && (!Key_RIGHT) && (Key_LEFT)) peFutDirection = or_SO;

        else if ((!Key_UP) && (!Key_DOWN) && (Key_RIGHT) && (!Key_LEFT)) peFutDirection = or_E;
        else if ((!Key_UP) && (!Key_DOWN) && (!Key_RIGHT) && (Key_LEFT)) peFutDirection = or_O;

        //  Si le perso MARCHE ou le perso est à l'ARRET et ds même DIRECTION
        //  et la touche Shift n'est pas appuyée => le perso va MARCHER
        if ( (!Key_LSHIFT) &&
              (   (peEtat==MARCHE1) || ((peEtat==ARRET1) && (peFutDirection==peDirection))
			   || (peEtat==SAUTE1) || (peEtat==COURSE1)
			) )			peFutEtat = MARCHE1;
        else
        //    Si le perso MARCHE et la touche shift appuyée
        // ou Si le perso COURT et la touche shift est appuyée
        // ou Si le perso est à l'ARRET et la touche shif est appuyée        
        // => le perso va COURIR
        if ( (Key_LSHIFT) &&
              (     (peEtat==MARCHE1)
                 || ((peEtat==ARRET1) && (peFutDirection==peDirection))
                 || (peEtat==COURSE1) || (peEtat==SAUTE1)
              )
            ) peFutEtat = COURSE1;
        else  
        // si il n'est pas en train d'attendre, il demande à s'ARRETER
		if ((peFutEtat!=STAND1) && (peEtat!=DEMITOUR1)) peFutEtat= ARRET1; 
   }
   else if (   (Key_npE) || (Key_npSE) || (Key_npS) || (Key_npSO)
            || (Key_npO) || (Key_npNO) || (Key_npN) || (Key_npNE) )
     {
        if (   (Key_npN) && (!Key_npNE) && (!Key_npE) && (!Key_npSE)  // vers le Nord
            && (!Key_npS) && (!Key_npSO) && (!Key_npO) && (!Key_npNO) ) peFutDirection = or_N;
        else if
         (   (   (Key_npN) && (!Key_npNE) && (!Key_npE) && (!Key_npSE) // vers le Nord-Ouest
              && (!Key_npS) && (!Key_npSO) && (Key_npO) && (!Key_npNO) )
          || (   (!Key_npNE) && (!Key_npS) && (!Key_npSO) && (!Key_npE)
              && (Key_npNO) && (!Key_npSE) )
          )  peFutDirection = or_NO;
        else if
         (  (!Key_npN) && (!Key_npNE) && (!Key_npE) && (!Key_npSE)  // vers l'Ouest
            && (!Key_npS) && (!Key_npSO) && (Key_npO) && (!Key_npNO) ) peFutDirection = or_O;
        else if
         (   (   (!Key_npN) && (!Key_npNE) && (!Key_npE) && (!Key_npSE) // vers le Sud-Ouest
              && (Key_npS) && (!Key_npSO) && (Key_npO) && (!Key_npNO) )
          || (   (!Key_npNE) && (!Key_npN) && (Key_npSO) && (!Key_npE)
              && (!Key_npNO) && (!Key_npSE) )
          )  peFutDirection = or_SO;
        else if
         (  (!Key_npN) && (!Key_npNE) && (!Key_npE) && (!Key_npSE)     // vers le Sud
            && (Key_npS) && (!Key_npSO) && (!Key_npO) && (!Key_npNO) ) peFutDirection = or_S;
        else if
         (   (   (!Key_npN) && (!Key_npNE) && (Key_npE) && (!Key_npSE) // vers le Sud-Est
              && (Key_npS) && (!Key_npSO) && (!Key_npO) && (!Key_npNO) )
          || (   (!Key_npNE) && (!Key_npN) && (!Key_npSO) && (!Key_npO)
              && (!Key_npNO) && (Key_npSE) )
          )  peFutDirection = or_SE;
        else if
         (  (!Key_npN) && (!Key_npNE) && (Key_npE) && (!Key_npSE)     // vers l'Est
            && (!Key_npS) && (!Key_npSO) && (!Key_npO) && (!Key_npNO) ) peFutDirection = or_E;
        else if
         (   (   (Key_npN) && (!Key_npNE) && (Key_npE) && (!Key_npSE) // vers le Nord-Est
              && (!Key_npS) && (!Key_npSO) && (!Key_npO) && (!Key_npNO) )
          || (   (Key_npNE) && (!Key_npS) && (!Key_npSO) && (!Key_npO)
              && (!Key_npNO) && (!Key_npSE) )
          )  peFutDirection = or_NE;

       /*

        if ((Key_UP) && (!Key_DOWN) && (Key_RIGHT) && (!Key_LEFT)) peFutDirection = or_NE;
        if ((Key_UP) && (!Key_DOWN) && (!Key_RIGHT) && (Key_LEFT)) peFutDirection = or_NO;

        if ((!Key_UP) && (Key_DOWN) && (!Key_RIGHT) && (!Key_LEFT)) peFutDirection = or_S;
        if ((!Key_UP) && (Key_DOWN) && (Key_RIGHT) && (!Key_LEFT)) peFutDirection = or_SE;
        if ((!Key_UP) && (Key_DOWN) && (!Key_RIGHT) && (Key_LEFT)) peFutDirection = or_SO;

        if ((!Key_UP) && (!Key_DOWN) && (Key_RIGHT) && (!Key_LEFT)) peFutDirection = or_E;
        if ((!Key_UP) && (!Key_DOWN) && (!Key_RIGHT) && (Key_LEFT)) peFutDirection = or_O;
     */
        //	Si le perso MARCHE ou le perso est à l'ARRET et ds même DIRECTION
        //	=> le perso va MARCHER
/*        if ((peEtat==MARCHE1)
             || ((peEtat==ARRET1) && (peFutDirection==peDirection)) )
   							peFutEtat = MARCHE1;
        else peFutEtat= ARRET1;  // sinon il demande à s'ARRETER*/
	}
          //=== Mouvements automatiques ====
     // Si le perso est à l'état ARRET1, on peut le faire attendre
     if ((peEtat==ARRET1) && (peFutEtat==ARRET1))
     {  if ((rand() % 100) == 0) peFutEtat=STAND1;
     }

	if (Key_LALT)
	{	if (DI->isAnalogic())
		{	if (peUserFutSpeed!=DI->getAnalogicPercent())
			{	peOldUserFutSpeed = peUserFutSpeed;
				peUserFutSpeed = DI->getAnalogicPercent();
			}
		} else
		{	if (peUserFutSpeed!=40)
			{	peOldUserFutSpeed = peUserFutSpeed;
				peUserFutSpeed = 40;
			}
		}
	} else
	{	peOldUserFutSpeed = peUserFutSpeed;
		peUserFutSpeed = 100;
	}

}
//----------------------------------------------------------------------------//

// Transitions FUTUR ETAT -> ETAT PRESENT ------------------------------------//
// à partir des Directions Futures & Présentes du perso, regarde les transitions
// possibles données par le *.ina et les effectuent si possible
void Personnage::Fut2PresEtat(void)
{   peChangeAnim = false;

    // Regarde si l'on peut Faire le changement de direction && d'Etat
    if ((peFutDirection!=peDirection) // on doit Tourner ...
         && ((peFutEtat!=TOURNER1) && (peFutEtat!=TOURNER2)) )  // si c'est pas déjà fait !
    {   int Compar = peFutDirection - peDirection;
            // Peut-être un demi-tour
        if ((abs(Compar)==4) && (peEtat!=ARRET1))
        { peFutEtat=DEMITOUR1;
          peChangeAnim = true;
        }
        else // Choix du sens 1 ou 2
        if (Compar>0)
        { if (Compar<=3) peFutEtat=TOURNER1;   // sens Positif
          else peFutEtat=TOURNER2;             // sens Négatif
          peChangeAnim = true;
        }
        else
        { if (Compar>=-3) peFutEtat=TOURNER2;
          else peFutEtat=TOURNER1;
          peChangeAnim = true;
        }
    } else
    { if ((peFutEtat==TOURNER1) || (peFutEtat==TOURNER2) || (peFutEtat==DEMITOUR1))
      {  peFutEtat = ARRET1;
      }
    }

    BOOL sort = FALSE;
    // scrute toutes les transitions possibles
    for ( int i=0 ; (i < ModelePerso->peNbTrans) && (sort==FALSE); i++)
    {  // CAS PARTICULIERS du perso entrain de TOURNER ou DEMITOUR }
       if (    ((peFutEtat==TOURNER1) || (peFutEtat==TOURNER2) || (peFutEtat==DEMITOUR1) )
            && (ModelePerso->AnimTransLib[i]->NumActFut==peFutEtat)     // si les actions présentes et futures
            && (ModelePerso->AnimTransLib[i]->NumActCour==peEtat)       // correspondent bien à ce que l'on souhaite
            && (   (ModelePerso->AnimTransLib[i]->ImageA==peNumSprite)  // et si l'on est à la bonne image
                || (ModelePerso->AnimTransLib[i]->ImageA== -1) )        // ou cas où ImageA = "n"
           ) // fin du if
       {
           switch (peFutEtat)
            { case TOURNER1 :
                   peDirection++;
                   if (peDirection > 7) peDirection = 0;
                   peCollideEtat = NOSTATE;
                   break;
               case TOURNER2 :
                   peDirection--;
                   if (peDirection < 0) peDirection = 7;
                   peCollideEtat = NOSTATE;
                   break;
               case DEMITOUR1 :	// en plein demi-tour
                   if (peDirection!=peFutDirection)                          // si la direction a encore changé
                   { peOldEtat = peEtat;                                     // conserve l'ancien état
                     peEtat = ModelePerso->AnimTransLib[i]->NumActInterm;    // état voulu
                     if ((peOldEtat==MARCHE1) || (peOldEtat==COURSE1)) peFutEtat = peOldEtat;
                     peCollideEtat = NOSTATE;
                     if (ModelePerso->AnimTransLib[i]->ImageB!=-1)
                         peNumSprite = ModelePerso->AnimTransLib[i]->ImageB; //  sprite voulu
                     peDirection = peFutDirection;  	                     //  direction voulue
                   };
                   break;
            }  // switch
            sort = TRUE;
       }  // if

       // TOUT DROIT
       if (peFutEtat!=peEtat)  // Si l'état voulu n'est plus ds le même état que précédemment
       {       
           if ( (ModelePerso->AnimTransLib[i]->NumActFut==peFutEtat)
           && ( ModelePerso->AnimTransLib[i]->NumActCour==peEtat)
           && (    (ModelePerso->AnimTransLib[i]->ImageA==peNumSprite)
                || (ModelePerso->AnimTransLib[i]->ImageA== -1)   // cas où ImageA = "n"
              ) )
           {
              // Si il vient d'y avoir collision
              // et que le joueur essaye de refaire la même action ayant provoquée la collision
              if ((peCollideEtat!=NOSTATE) &&(peCollideEtat==peFutEtat))
              {  // On ne fait rien !
              }
              else  // Sinon, on le fait avancer
              {  peOldEtat = peEtat;                       // conserve l'ancien état
                 peEtat = ModelePerso->AnimTransLib[i]->NumActInterm;
                 peNumSprite = ModelePerso->AnimTransLib[i]->ImageB;
                 sort = TRUE;
                 peChangeAnim = true;

                 if ((peEtat!=ARRET1) && (peEtat!=STOPNET1))
                 { peCollideEtat = NOSTATE;
                 }
              }
           }
       }
       else
       // CHGT AUTONOME DE TRANSITION NumActFut==NumActCour   (ex: MEURT1->MORT1)
       if (    (ModelePerso->AnimTransLib[i]->NumActCour==peEtat)
            &&	(ModelePerso->AnimTransLib[i]->NumActFut==ModelePerso->AnimTransLib[i]->NumActCour)
            &&  (    (ModelePerso->AnimTransLib[i]->ImageA==peNumSprite)
                 || (ModelePerso->AnimTransLib[i]->ImageA==-1) ))
          { peOldEtat = peEtat;                       // conserve l'ancien état
            peEtat = ModelePerso->AnimTransLib[i]->NumActInterm;
            peFutEtat = peEtat;
            peNumSprite = ModelePerso->AnimTransLib[i]->ImageB;
            sort = TRUE;
            peChangeAnim = true;
          }

     } // for

    // Hero.ina n'a pas toutes les sorties du gigotement a l'arret (STAND1 : ni demi-tour ni
    // saut), et aucune pour le coup recu (PRENDCOUP1), que donne la barre d'espace : le heros
    // restait alors fige, jusqu'a la fin de la partie apres un Espace. Il repasse a l'arret.
    if (!sort && ModelePersoType==HERO1 && peFutEtat!=peEtat && (peEtat==STAND1 || peEtat==PRENDCOUP1))
    {   peOldEtat = peEtat;
        peEtat = ARRET1;
        peNumSprite = 0;
        peNumSpriteInterm = 0;
        peChangeAnim = true;
    }

    // Ni de quoi mourir pendant un saut, un arret net ou un coup recu
    if (!sort && ModelePersoType==HERO1 && peFutEtat==MEURT1 && peEtat!=MEURT1 && peEtat!=MORT1)
    {   peOldEtat = peEtat;
        peEtat = MEURT1;
        peNumSprite = 0;
        peNumSpriteInterm = 0;
        peChangeAnim = true;
        sort = TRUE;
    }

    // Ni de quoi tourner, faire demi-tour, utiliser ou tirer a la fin d'un saut (SAUTE1). La demande
    // reste en attente meme touche relachee : le heros sautait alors sur place sans fin.
    if (!sort && ModelePersoType==HERO1 && peEtat==SAUTE1 && peNumSprite==peNbSprite-1)
    {   peOldEtat = peEtat;
        peEtat = ARRET1;
        peNumSprite = 0;
        peNumSpriteInterm = 0;
        peChangeAnim = true;
    }

    // Ni de quoi s'arreter net en revivant (RESSUSCITE1) : releve contre un decor, le heros
    // tremblait sans fin entre les 2 images de cette animation. Il passe a l'arret.
    if (!sort && ModelePersoType==HERO1 && peEtat==RESSUSCITE1 && peFutEtat!=RESSUSCITE1)
    {   peOldEtat = peEtat;
        peEtat = ARRET1;
        if (peFutEtat==STOPNET1) peFutEtat = ARRET1;
        peNumSprite = 0;
        peNumSpriteInterm = 0;
        peChangeAnim = true;
    }

    // De meme, Hero.ina n'a aucune attaque apres un arret net (STOPNET1) : le heros colle contre
    // un ogre n'attaquait plus tant que la touche restait enfoncee. Il repasse a l'arret.
    if (!sort && ModelePersoType==HERO1 && peEtat==STOPNET1
        && (peFutEtat==DONNECOUP1 || peFutEtat==COUPEPEE1 || peFutEtat==TIRER1))
    {   peOldEtat = peEtat;
        peEtat = ARRET1;
        peNumSprite = 0;
        peNumSpriteInterm = 0;
        peChangeAnim = true;
    }
};
//----------------------------------------------------------------------------//


// BOUGE LE PERSO ------------------------------------------------------------//
// Remarque : Attention, à cause de la restructuration de persolib.cpp, ce qui
//            se trouve ds cette méthode est reporté dans Personnage::Update()
//            et ne sert que pour les PNJ et non plus au héros.
void Personnage::peBouge()
{
    // Transfert des informations de l'action courante vers le perso
    ResultAction();

    // Calcul le déplacement et affecte les nouvelles coordonnées au perso
    if (ModelePerso->iCharacterStatus!=Character::CHARACTER_STATUE)
	{	DeplacementRealist();
	}
    //Deplacement();

    //** New : on dessine le perso à part, comme çà on peut calculer ses coordonnées qd on veut
    // Puis dessine le perso avec le scrolling
    // peFastDraw(DS->pDDSBack);

    // Si l'on arrive à la fin de l'animation et rien n'a changé,
    //   => on revient à son début
    // On prends ici en compte la vitesse d'animation
	 peNumSpriteInterm += peAnimSpeed;
	 peNumSprite = (int) peNumSpriteInterm;
  

    if (peNumSprite>=peNbSprite)
	{	peNumSprite=0;
		peNumSpriteInterm = 0;
		// Mecanisme de synchronisation sur fin d'anim
		if (iEndAnimSynchro != -1) 
		{	MemMutexLib->FreeMutex(iEndAnimSynchro);
			iEndAnimSynchro = -1;
		}
	}
};
//----------------------------------------------------------------------------//

//== Affiche sur <pScreen> le perso ==========================================//
void Personnage::peFastDraw(DDSurface *pScreen)
{
    if (DS->HardwareClipping)
    { // GravX(peSprNumLib,STLPersonnage)
      SpriteDraw(peX-ViewMap->ScreenX-GravSolX(),peY-ViewMap->ScreenY-GravSolY(),peSprNumLib,pScreen,ModelePerso->STLPersonnage);
    } else
    {   //peSprNumLib = 0;
        if (SHADOW_PERSO) SpriteDrawShadowClip(peX-ViewMap->ScreenX-GravSolX(),peY- ViewMap->ScreenY-GravSolY(),peSprNumLib,pScreen,ModelePerso->STLPersonnage);
        else SpriteDrawFast(peX-ViewMap->ScreenX-GravSolX(),peY- ViewMap->ScreenY-GravSolY(),peSprNumLib,pScreen,ModelePerso->STLPersonnage);

        //==== On regarde si il n'y a pas un sprite superposable à afficher ===
        // Récupère le numéro du type d'objet que le perso a en main
        int numIDTypeObjSprite = ArmeEnMain;

        SpriteTilePerso *SpritePers = (SpriteTilePerso*) ModelePerso->STLPersonnage->SprIndex[peSprNumLib];
        // Regarde dans le PersoSprite courant si ce sprite superposable n'a pas déjà été supperposé par ailleurs
        // [BUG] [A CORRIGER] [PREVENTION] ->Milia2000
		if (ModelePerso->iCharacterStatus != Character::CHARACTER_STATUE)
		if (SpritePers->GSprInf->ListAnimSuperp.Existe(numIDTypeObjSprite))
        {  // Récupère le bon numéro de sprite à afficher
           int num = SpritePers->GSprInf->ListAnimSuperp.GetIDS(numIDTypeObjSprite);
           SpriteTile *SpriteSuperp = ModelePerso->STLFrameSuperp->SprIndex[num];
           int posX, posY;
           SpritePers->GSprInf->ListAnimSuperp.GetCoord(numIDTypeObjSprite, posX, posY);
           int numIDSprSuperp = SpritePers->GSprInf->ListAnimSuperp.GetIDS(numIDTypeObjSprite);
           int pX = peX-ViewMap->ScreenX-GravSolX() + SpritePers->GravX + posX - SpriteSuperp->GravX;
           int pY = peY- ViewMap->ScreenY-GravSolY() + SpritePers->GravY + posY - SpriteSuperp->GravY;
           SpriteDrawShadowClip(pX,pY,numIDSprSuperp,pScreen,ModelePerso->STLFrameSuperp);
        }
    }
};
//----------------------------------------------------------------------------//

// N° SPRITE DS LIBRAIRIE ----------------------------------------------------//
void Personnage::ResultAction(void)
{
    // Trouve le n° de l' ACTION COURANTE
    int anm = -1,  i = 0;
    while ( (i < ModelePerso->peNbAnim) && (anm==-1) )
      {  if (ModelePerso->AnimSpriteLib[i]->Numero==peEtat) anm = i;
      	 i++;  };

	//******** Encore un BUG inexpliqué *******
	if (anm==-1) return;

    // renvoie les informations de l'ACTION
    peNbSprite=ModelePerso->AnimSpriteLib[anm]->NbSprites;
    //********* Y'AVAIS UN BUG ICI jusqu'au 7/04/99 *********//
    // Si l'animation a changée, il se peut que l'on doit revenir au départ
    if (peNumSprite>=peNbSprite)
	{	peNumSprite=0;
		// Mecanisme de synchronisation sur fin d'anim
		if (iEndAnimSynchro != -1) 
		{	MemMutexLib->FreeMutex(iEndAnimSynchro);
			iEndAnimSynchro = -1;
		}
	}

    // renvoie le n° du sprite correspondant
    switch (ModelePerso->AnimSpriteLib[anm]->Type)
       {	// 8 directions
    		case 1 : peSprNumLib = peNumSprite
           			+ peNbSprite * peDirection
					+ ModelePerso->AnimSpriteLib[anm]->FirstSprite;
					break;
			// 1 direction
     		case 3 : peSprNumLib = peNumSprite + ModelePerso->AnimSpriteLib[anm]->FirstSprite;
					break;
			// 8 directions
	   		case 2 :  peSprNumLib = ModelePerso->AnimSpriteLib[anm]->SprRepertoire[peDirection][peNumSprite];
           			break;
			// 1 direction
	   		case 4 :  peSprNumLib = ModelePerso->AnimSpriteLib[anm]->SprRepertoire[0][peNumSprite];
	       			break;
            default : peSprNumLib = 0;  // au pire des cas

       };

	// Prévient son adversaire qu'il l'a touché
	// Le tir touche de nouveau comme dans la v1.62 : depuis la v1.70 il ne faisait plus que du bruit
	if (    ((peEtat == DONNECOUP1) || (peEtat == COUPEPEE1) || (peEtat == TIRER1))
		 && (peNumSprite == 10) )	// [ACF]
	{
		unsigned int lastActionHit = uLastActionHit;
		// a) Si il y'a un objet devant lui
		if (FrontObject.decors != NULL)
		{
			  // Vérifie si le personnage peut réitérer son action 'frapper'
			  // -> l'intervalle de temps entre ces 2 mêmes actions doit dépasser son tps de réponse
			  unsigned int curentTime = GameHistory->GetTime();
			  if ((curentTime - lastActionHit) > uTimeIntActionHit)
			  {	  // Envoi un PLAYER_FRAPPER event pour prevenir le decors que le 
				  // perso vient de le frapper
 				  uLastActionHit = curentTime;
				  CreateEvent( EVENTS_STATUS_DIRECT, EVENTS_TYPE_JOUEUR, 
 							   SCN_TRIGGER_PLAYER_FRAPPER, FrontObject.decors);

			  }
		}
		
		// b) Si y'a un enemi devant
		Personnage *perso = GetPersoTouche();
		if ((perso != NULL) && (perso->isAlive()))
		{	  unsigned int curentTime = GameHistory->GetTime();
			  if ((curentTime - lastActionHit) > uTimeIntActionHit)
			  {	  // Envoi un PLAYER_FRAPPER event pour prevenir le personnage
				  // qu'on vient de le frapper
 				  uLastActionHit = curentTime;
				  CreateEvent( EVENTS_STATUS_DIRECT, EVENTS_TYPE_JOUEUR, 
 							   SCN_TRIGGER_PLAYER_FRAPPER, perso);
				  
				  // Calcul des degats causes et deduction des points de vie
				  perso->hitBy(this);

				  // Joue le bruitage approprie suivant l'arme qu'il a en main,
				  // le personnage d'en face, l'arme que le perso a, ou il l'a touche ...
				  GameSoundEffectManager->playFightSoundAttack(this, perso);
			  }
		}
	} else
	if ((peEtat == TIRER1) && (peNumSprite == 8))
	{	GameSoundEffectManager->playShootSound(this);
	}
}
//----------------------------------------------------------------------------//

// DEPLACEMENT ---------------------------------------------------------------//
//   => calcul des nouvelles coordonnées du perso à partir de divers facteurs
// pour l'instant BIDON : au FEELING
void Personnage::Deplacement(void)
{   // **** ATTENTION : vieille procédure à 2 sous *****
    int peXOld = peX, peYOld = peY; // sauvegarde des coordonées du perso avant déplacement

    int avX = 4,avY = 4, avXY =3; // Données bidons
    if (peEtat == MARCHE1)
      switch (peDirection)
        {
            case 0 : peX-=avX; break;
            case 1 : peX-=avXY; peY+=avXY; break;
            case 2 : peY+=avY;  break;
            case 3 : peY+=avXY; peX+=avXY; break;
            case 4 : peX+=avX; break;
            case 5 : peX+=avXY; peY-=avXY;   break;
            case 6 : peY-=avY; break;
            case 7 : peX-=avXY; peY-=avXY;   break;
        };

    // Calcule ses coordonées sur la Map
    //  => +30 pour avoir les coordonnées des pieds
    ViewMap->TransXYtoUV(peX/*-GravSolX()*/ , peY/*-GravSolY()*/, &peU, &peV);

    // Regarde si il ne marche pas sur un MUR
    if ((peU>=0) && (peV>=0) && (peU<MapNiveau->NivWidth) && (peV<MapNiveau->NivHeight))
    if (!MapNiveau->PrincEtage->LayerDecors->Carte[peU][peV].isAccessible())
      { peX = peXOld; peY = peYOld; };

    // fait suivre la caméra pour que le perso soit tjs au milieu
    // pour le moment
	// [JARTE]  07/04/2000
/*  ViewMap->OldScreenX = ViewMap->ScreenX;	// sauvegarde les anciennes valeures pour le scrolling du sol
    ViewMap->OldScreenY = ViewMap->ScreenY;
    ViewMap->OldScreenU = ViewMap->ScreenU;
    ViewMap->OldScreenU = ViewMap->ScreenV;

    ViewMap->ScreenX = peX - ViewMap->ScreenViewX/2;
    ViewMap->ScreenY = peY - ViewMap->ScreenViewY/2;
    ViewMap->PosCoinUV(); */

};
//----------------------------------------------------------------------------//


//=== Va chercher les coordonnées du point représentant le centre de gravité ===
//    du personnage projeté au sol
int Personnage::GravSolX()
{   return (((SpriteTilePerso*) ModelePerso->STLPersonnage->SprIndex[peSprNumLib])->GSprInf->GravSol.x);
}
int Personnage::GravSolY()
{   return (((SpriteTilePerso*) ModelePerso->STLPersonnage->SprIndex[peSprNumLib])->GSprInf->GravSol.y);
}
//----------------------------------------------------------------------------//

//--- Outils de convertion des divers coordonnées du perso -------------------//
//--- et fonctions suplémentaires de convertion ------------------------------//
//=== Convertion des PersoNiv(X,Y) en PersoNiv(U,V) ==========================//
void Personnage::PersoNivXY2UV()
{    PersoNivU = PersoNivX / WorldModel.SQR_LENGTH;
     PersoNivV = PersoNivY / WorldModel.SQR_LENGTH;
	 peU = (int) PersoNivU;
	 peV = (int) PersoNivV;
}
void ConvNivXY2UV(double X, double Y, double &U, double &V)
{	 U = X / WorldModel.SQR_LENGTH;
     V = Y / WorldModel.SQR_LENGTH;
}
//----------------------------------------------------------------------------//

//=== Convertion des PersoNiv(U,V) en PersoNiv(X,Y) ==========================//
void Personnage::PersoNivUV2XY()
{     PersoNivX = PersoNivU * WorldModel.SQR_LENGTH;
      PersoNivY = PersoNivV * WorldModel.SQR_LENGTH;
}
void ConvNivUV2XY(double U, double V, double &X, double &Y)
{	 X = U * WorldModel.SQR_LENGTH;
     Y = V * WorldModel.SQR_LENGTH;
}
//----------------------------------------------------------------------------//

//=== Convertion des PersoNiv(X,Y) en pe(X,Y)=================================//
void Personnage::PersoNivXYtoPeXY()
{    PersoNivXY2UV();
     peX = (int) (( PersoNivU - PersoNivV ) * ISO_WIDTH_HALF);
     peY = (int) (( PersoNivU + PersoNivV ) * ISO_HEIGHT_HALF);
}
void ConvNivUVtoPeXY(double U, double V, int &pex, int &pey)
{	 pex = (int) (( U - V ) * ISO_WIDTH_HALF);
     pey = (int) (( U + V ) * ISO_HEIGHT_HALF);
}
//----------------------------------------------------------------------------//


//=== Convertion de pe(X,Y) en PersoNiv(U,V) =================================//
void ConvNivPeXYtoUV(int pex, int pey, double &U, double &V)
{	 double rx = pex* ISO_HEIGHT_HALF;
     double ry = pey * ISO_WIDTH_HALF;
     U = ( rx + ry ) / ISO_DENOMINATEUR;
     V = ( ry - rx ) / ISO_DENOMINATEUR;
}
//----------------------------------------------------------------------------//

//=== Convertion de pe(X,Y) en PersoNiv(X,Y) =================================//
void Personnage::PersoPeXYtoNivXY()
{    double rx = peX* ISO_HEIGHT_HALF;
     double ry = peY * ISO_WIDTH_HALF;
     PersoNivU = floor( ( rx + ry ) / ISO_DENOMINATEUR );
     PersoNivV = floor( ( ry - rx ) / ISO_DENOMINATEUR );
     PersoNivUV2XY();
}
//----------------------------------------------------------------------------//

//--- Convertions Totales ----------------------------------------------------//
//=== Convertion de PersoNiv(X,Y) en PersoNiv(U,V) et pe(X,Y) ================//
void ConvNivXYtoAll(double X, double Y, double &U, double &V, int &pex, int &pey)
{	ConvNivXY2UV(X, Y, U, V);
	ConvNivUVtoPeXY(U, V, pex, pey);
}
//=== Convertion de PersoNiv(U,V) en PersoNiv(X,Y) et pe(X,Y) ================//
void ConvNivUVtoAll(double U, double V, double &X, double &Y, int &pex, int &pey)
{	ConvNivUV2XY(U, V, X, Y);
	ConvNivUVtoPeXY(U, V, pex, pey);
}
//=== Convertion de pe (X,Y) en PersoNiv(U,V) et PersoNiv(X,Y) ===============//
void ConvNivUVtoAll(int pex, int pey, double &U, double &V, double &X, double &Y)
{	ConvNivPeXYtoUV(pex, pey, U, V);
	ConvNivUV2XY(U, V, X, Y);
}
//----------------------------------------------------------------------------//

//=== Effectue les réglages de transitions entre 2 anims =====================//
void Personnage::ChangementAnim(void)
{   // Vérifie si le perso ne vient pas tout juste de changer d'anim
    if (peChangeAnim)  // if (peEtat!=peOldEtat)
    {  peAnimSpeed = 1.0;	// par defaut
		
	   // a) Transition MARCHE->COURSE
       if ((peEtat==COURSE1) && (peOldEtat==MARCHE1))
       {  // Transition sur 2 pas
          peFutSpeed = WorldModel.PAS_HOMME_COURSE;
		  if (peUserFutSpeed!=100)
		  {	peFutSpeed = peFutSpeed*peUserFutSpeed/100;
			peAnimSpeed = computeAnimSpeed(peUserFutSpeed);
		  }
          pedVit = (peFutSpeed - WorldModel.PAS_HOMME_MARCHE)*2 / (peNbSprite*2);
          peOldSpeed = peSpeed;
          peAccelerate = true;
          peSpeedTrans = true;
       }
       else // d) Transition COURSE->MARCHE
       if ((peEtat==MARCHE1) && (peOldEtat==COURSE1))
       {  // Transition en 2 pas
          peFutSpeed = WorldModel.PAS_HOMME_MARCHE;
		  if (peUserFutSpeed!=100)
		  {	peFutSpeed = peFutSpeed*peUserFutSpeed/100;
			peAnimSpeed = computeAnimSpeed(peUserFutSpeed);
		  }
          pedVit = (peFutSpeed - WorldModel.PAS_HOMME_COURSE) / peNbSprite;
          peOldSpeed = peSpeed;
          peAccelerate = false;
          peSpeedTrans = true;
       }
       else // c) Tansition ARRET->MARCHE
       if ((peEtat==MARCHE1) && (peOldEtat==ARRET1))
       {  // Tansition sur 1 pas
          peFutSpeed = WorldModel.PAS_HOMME_MARCHE;
		  if (peUserFutSpeed!=100)
		  {	peFutSpeed = peFutSpeed*peUserFutSpeed/100;
			peAnimSpeed = computeAnimSpeed(peUserFutSpeed);
		  }
          pedVit = (peFutSpeed - 0) * 2 / peNbSprite;
          peOldSpeed = peSpeed;
          peAccelerate = true;
          peSpeedTrans = true;
       }
       else // d) Transition MARCHE->ARRET  !!!!!  pas prise en compte !!!!!!
       if ((peEtat==ARRET1) && (peOldEtat==MARCHE1))
       {  // Transition immédiate
          peFutSpeed = 0;
          pedVit = -peSpeed;
          peOldSpeed = peSpeed;
          peAccelerate = false;
          peSpeedTrans = true;
       }
       else // e) Transition ARRET->COURSE
       if ((peEtat==COURSE1) && (peOldEtat==ARRET1))
       {  // Transition sur 3 pas
          peFutSpeed = WorldModel.PAS_HOMME_COURSE;
          pedVit = (peFutSpeed - 0)*2 / (peNbSprite*3);
          peOldSpeed = peSpeed;
          peAccelerate = true;
          peSpeedTrans = true;
       }
       else // f) Transition COURSE->ARRET
       if ((peEtat==ARRET1) && (peOldEtat==COURSE1))
       {  // Transition sur 2 pas
          peFutSpeed = 0;
          pedVit = (0 - WorldModel.PAS_HOMME_COURSE)*2 / (peNbSprite*2);
          peOldSpeed = peSpeed;
          peAccelerate = false;
          peSpeedTrans = true;
       }
       else // g) Transition COURSE->DEMITOUR1
       if ((peEtat==DEMITOUR1) && (peOldEtat==COURSE1))
       {  // Transition sur 2 pas
          peFutSpeed = 0;
          pedVit = (0 - WorldModel.PAS_HOMME_COURSE)*2 / (peNbSprite*2);
          peOldSpeed = peSpeed;
          peAccelerate = false;
          peSpeedTrans = true;
       }
       else // h) Transition MARCHE->DEMITOUR1
       if ((peEtat==DEMITOUR1) && (peOldEtat==MARCHE1))
       {  // Transition sur 1 retournement
          peFutSpeed = 0;
          pedVit = (0 - peSpeed) / (peNbSprite);
          peOldSpeed = peSpeed;
          peAccelerate = false;
          peSpeedTrans = true;
       }
       else // i) Transition DEMITOUR1->MARCHE
       if ((peEtat==MARCHE1) && (peOldEtat==DEMITOUR1))
       {  // Tansition sur 1 pas
          peFutSpeed = WorldModel.PAS_HOMME_MARCHE;
          pedVit = (peFutSpeed - 0) * 2 / peNbSprite;
          peOldSpeed = peSpeed;
          peAccelerate = true;
          peSpeedTrans = true;
       }
	   else // j) Transition MARCHE->SAUT
	   if ((peEtat==SAUTE1) && (peOldEtat==MARCHE1))
	   {  // Sursaut d'accélération à l'amorce du saut
          peSpeed += peSpeed/2;
		  // Puis légère déccélération au fur et à mesure
		  // Transition sur 4 pas 
		  peFutSpeed = 0;
		  pedVit = (peFutSpeed - peSpeed) / (peNbSprite*2); 	
		  peOldSpeed = peSpeed;
		  peAccelerate = false;
		  peSpeedTrans = true;
	   } 
	   else // k) Transition SAUT->MARCHE
	   if ((peEtat==MARCHE1) && (peOldEtat==SAUTE1))
	   {  // Reprise de l'allure normale de marche
		  // Transition sur 2 pas 
		  peFutSpeed = WorldModel.PAS_HOMME_MARCHE;
		  pedVit = (peFutSpeed - peSpeed) / peNbSprite; 	
		  peOldSpeed = peSpeed;
		  peAccelerate = (peFutSpeed > peSpeed);
		  peSpeedTrans = true;
	   }
   	   else // l) Transition SAUT-> ARRET,DONNECOUP 
	   if ( (peOldEtat==SAUTE1) 
			&& ((peEtat==ARRET1) || (peEtat == DONNECOUP1))    )
	   {  // On s'arrête en douceur en glissant sur 1 pas
		  peFutSpeed = 0;
		  pedVit = (peFutSpeed - peSpeed) * 2 / peNbSprite; 	
		  peOldSpeed = peSpeed;
		  peAccelerate = false;
		  peSpeedTrans = true;
	   }
	   else // m) Transition COURSE->SAUT
	   if ((peEtat==SAUTE1) && (peOldEtat==COURSE1))
	   {  // Sursaut d'accélération à l'amorce du saut
          peSpeed += peSpeed/2;
		  // Puis légère déccélération au fur et à mesure
		  // Transition en douceur sur 5 pas 
		  peFutSpeed = 0;
		  pedVit = (peFutSpeed - peSpeed) * 2 / (peNbSprite*5); 	
		  peOldSpeed = peSpeed;
		  peAccelerate = false;
		  peSpeedTrans = true;
	   }
	   else // n) Transition SAUT->COURSE
	   if ((peEtat==COURSE1) && (peOldEtat==SAUTE1))
	   {  // Recommance à courrir a allure normale
		  // Transition sur 2 pas 
		  peFutSpeed = WorldModel.PAS_HOMME_COURSE;
		  pedVit = (peFutSpeed - peSpeed) / peNbSprite; 	
		  peOldSpeed = peSpeed;
		  peAccelerate = (peFutSpeed > peSpeed);
		  peSpeedTrans = true;
	   } 
	   else // o) Transition ARRET1, DONNECOUP, STAND ... ->SAUT
	   if ( (peEtat==SAUTE1) &&
		    ((peOldEtat==ARRET1) || (peOldEtat==STAND1) || (peOldEtat==DONNECOUP1) || (peOldEtat==COUPEPEE1))
		  )
	   {  // Sursaut d'accélération à l'amorce du saut
          peSpeed += 2*WorldModel.PAS_HOMME_MARCHE/3;
		  // Puis légère déccélération au fur et à mesure
		  // Transition sur 4 sauts 
		  peFutSpeed = 0;
		  pedVit = (peFutSpeed - peSpeed) / (peNbSprite*2); 	
		  peOldSpeed = peSpeed;
		  peAccelerate = false;
		  peSpeedTrans = true;
	   } 
       // Des sauts enchaînés s'ajoutaient sans fin : le héros finissait hors de la carte et le jeu plantait
       if (peEtat==SAUTE1)
       {  peSpeed = std::min(peSpeed, WorldModel.PAS_HOMME_COURSE*1.5);
       }
       //peOldEtat = peEtat;    // Changement effectué
    } else
	// Si aucune animation n'a changee, c'est peut-etre seulement la vitesse
	// qui a changee
	if (peOldUserFutSpeed!=peUserFutSpeed)
	{	
	   // Perso en train de marcher ou de courir
	   if ((peEtat==MARCHE1) || (peEtat==COURSE1))
       {  // Transition en 2 pas
		  if      (peEtat==MARCHE1) peFutSpeed = WorldModel.PAS_HOMME_MARCHE;
		  else if (peEtat==COURSE1) peFutSpeed = WorldModel.PAS_HOMME_COURSE;
		  peFutSpeed = peFutSpeed*peUserFutSpeed/100;
          pedVit = (peFutSpeed - peSpeed) / peNbSprite;
          peOldSpeed = peSpeed;
          peAccelerate = peSpeed>peOldSpeed;
          peSpeedTrans = true;
		  peAnimSpeed = computeAnimSpeed(peUserFutSpeed);
       }

		peOldUserFutSpeed = peUserFutSpeed;
	}
}
//----------------------------------------------------------------------------//

// userFutSpeed en %
float Personnage::computeAnimSpeed(int userFutSpeed)
{	if (userFutSpeed<50)
	{	if (userFutSpeed<20) return 0.25;
		return 0.5;
	}
	return 1.0;
}


//=== Deplacement "réaliste" du personnage ===================================//
//=> tiens compte des coordonnées du niveau
void Personnage::DeplacementRealist(void)
{   // Coordonnées sur lesquelles on va travailler
	double newPersoNivX = PersoNivX,
    	   newPersoNivY = PersoNivY,
           newPersoNivU = PersoNivU,
    	   newPersoNivV = PersoNivV;
   	int newPeX = peX, newPeY = peY,
        newPeU = peU, newPeV = peV;

    bool AvancePerso = true;		// Permet de faire avancer le perso si il n'y a pas eu de collisions


    // 0) Vérifie si le perso ne vient pas tout juste de changer d'anim
    ChangementAnim();

    // 1) Calcul des petits déplacements du personnage d'aprés :
    //  - le type de personnage : Homme, loup, tortue ...
    //  - le nombre de frame composant une anim de marche : 12, 16 ...
    //  - l'état du personnage : fatigué, blessé, dopé ...
    //  - le type de marche : discrète, course, lent, rapide, pressé ...

    // a) longeur réelle à parcourir entre 2 frames d'anim
    // Calcule de la vitesse actuelle du perso
    if (peSpeedTrans)
    { peSpeed+=pedVit;
      if ((peAccelerate) && (peSpeed>=peFutSpeed))
      { peSpeed = peFutSpeed;
        pedVit = 0;
        peSpeedTrans = false;
      }
      else if ((!peAccelerate) && (peSpeed<=peFutSpeed))
      { peSpeed = peFutSpeed;
        pedVit = 0;
        peSpeedTrans = false;
      }
    }

    //peSpeed = WorldModel.PAS_HOMME_MARCHE;
    double longueur = peSpeed * 2 / peNbSprite;

    // b) déplacements horizontaux, verticaux & diagonaux
    double av_HV   = longueur;
    double av_Diag = longueur / sqrt(2);

    // c) Modification des coordonnées du perso sur la Map du niveau
    if (   (peEtat == MARCHE1) || (peEtat == COURSE1) || (peEtat == SAUTE1)
        || ((peEtat == ARRET1) && (peSpeedTrans))
        || (peEtat == DEMITOUR1) )
    { // Convertion Direction Ecran -> Direction Carte
      eMapDirection peDirectionMap = (eMapDirection) peDirection;
      switch (peDirectionMap)   // Direction à l'écran
        {   // Deplacement en diagonal sur la Carte
            case Map_SO : newPersoNivX-=av_Diag; newPersoNivY+=av_Diag; break;
            case Map_SE : newPersoNivX+=av_Diag; newPersoNivY+=av_Diag; break;
            case Map_NE : newPersoNivX+=av_Diag; newPersoNivY-=av_Diag; break;
            case Map_NO : newPersoNivX-=av_Diag; newPersoNivY-=av_Diag; break;
            // Déplacements horizontaux
            case Map_E : newPersoNivX+=av_HV; break;
            case Map_O : newPersoNivX-=av_HV; break;
            // Déplacements verticaux
            case Map_S : newPersoNivY+=av_HV; break;
            case Map_N : newPersoNivY-=av_HV; break;
        };
    }
    // Convertion des cordonnées (newPersoNivX, newPersoNivY) dans la vue du jeu et dans la vue 3D ISO
    ConvNivXYtoAll(newPersoNivX, newPersoNivY, newPersoNivU, newPersoNivV, newPeX, newPeY),
    // Calcule ses coordonnées sur la Map formees de trapezes
    newPeU = (int) newPersoNivU;  newPeV = (int) newPersoNivV;

    // Regarde si les coordonnées de ses pieds n'est pas sur un mur
/*    if (COLLIDE_MODE==COLLIDE_PIXEL)
    { if ( (PersoNivU>=0) && (PersoNivV>=0)
           && (PersoNivU<MapNiveau->NivWidth) && (PersoNivV<MapNiveau->NivHeight))
          if (!MapNiveau->PrincEtage->LayerDecors->Carte[(int) PersoNivU][(int) PersoNivV].isAccessible())
          {  PersoNivX = persoNivXOld;
             PersoNivY = persoNivYOld;
             PersoNivXY2UV();
          //   peEtat = ARRET1;
          }
    }       */


    //*** Si c'est le personnage joueur, on teste les collisions ***
    if (peAllCollisions)
    {
      //=== Autre test de collisions ===
      if (COLLIDE_MODE==COLLIDE_ZONE)
      { // 0) Au départ, on suppose qu'il n'y a pas de collisions
        bool Collision = false;

        // 1) Si l'on a détecté une collision la fois d'avant et que le perso va tjs dans la même direction -> collision
        if ( (!Collision) && (peDirection == peCollideDirection))
        {	// Si l'on a souhaité marcher, sauter ou courir -> pas la peine d'aller + loin
			if ((peEtat==MARCHE1) || (peEtat==COURSE1) || (peEtat==SAUTE1))
        	{	Collision = true;
	        }
        }

        // 2) TEST COLLISIONS avec des Objets circulaires ***
        if (!Collision)
        if ((peEtat==MARCHE1) || (peEtat==ARRET1))
        {  Collision = DetectColis_DecorsCircle(newPersoNivX, newPersoNivY, newPersoNivU, newPersoNivV, newPeX, newPeY, newPeU, newPeV);
        }

         // 1) Regarde tout d'abord si les pieds du persos ne sont pas sur un décors infranchissable
        // => Si les pieds du perso sont sur la carte
        if (!Collision)
        if (    (newPersoNivU>=0) && (newPersoNivV>=0)
             && (newPersoNivU<MapNiveau->NivWidth) && (newPersoNivV<MapNiveau->NivHeight))
        { // => On regarde si le centre des pieds du perso se trouve sur la carte
          TCase *Case = &MapNiveau->PrincEtage->LayerDecors->Carte[newPeU][newPeV];
          if (!Case->isAccessible())
          {	// *** TEST COLLISIONS ***
           	Collision = true;

            // Si c'est un objet ayant une zone de collision circulaire, on n'en tient pas compte
            if ((Case->ptrObjet!=NULL) && (Case->ptrObjet->DecorsAnime) && (Case->ptrObjet->SecondTile!=NULL) && (Case->ptrObjet->SecondTile->CircleCollision)) Collision = false;
            else if ((Case->ptrObjet!=NULL) && (!Case->ptrObjet->DecorsAnime) && (Case->ptrObjet->DecTileObj!=NULL) && (Case->ptrObjet->DecTileObj->CircleCollision)) Collision = false; 

          }
        }

        // 3.1) Si l'on n'a pas de collisions a ce niveau là, on pousse le test en essayant
		//	  de detecter les collisions avec des objets du decors
        if (!Collision)
        { // *** TEST COLLISIONS ***
           
		  // [AVIRER] Juste en attendant que les collisions ne soient pas faites
		  if ((peEtat!=COURSE1) && (peEtat!=SAUTE1))
			Collision = DetectColis_Decors(newPersoNivX, newPersoNivY, newPersoNivU, newPersoNivV, newPeX, newPeY, newPeU, newPeV);
           //if (Collision) Totale = true;       // Rmq : on peut enlever le "if (collision)"
        }

		// 3.2) Detection des collisions avecd d'autres personnages
		// Un coup porté sur place n'est pas arrêté : un ogre en marche l'annulait, puis le bloquait
		bool bAttaque = (peEtat == DONNECOUP1) || (peEtat == COUPEPEE1) || (peEtat == TIRER1);
		if (!Collision && !bAttaque && isAlive())
		{	Collision = DetectColis_Personnages(newPersoNivX, newPersoNivY, newPersoNivU, newPersoNivV, newPeX, newPeY, newPeU, newPeV);	
		}

        // 4) Si l'on a rencontré des collisions dans une de ces 2 phases, on doit revenir
        //    à la position précédente du perso et l'arrêter NET
        if ((Collision) && (peEtat!=ARRET1)) 
        {  // On NE change PAS les coordonnées du perso : on ne tient pas compte des nouvelles
           // Mais on change les ETATS du perso
           peCollideEtat = peEtat; // Conserve l'état dans lequel on a détecté une collision totale
           peCollideDirection = peDirection;
           peFutEtat = STOPNET1;   // On stop net le perso
		   peHasJustCollide = true;
           peOldSpeed = peSpeed;   // On sauvegarde l'ancienne vitesse actuelle du perso
           peSpeed   = 0;
           peFutSpeed =0;
           peSpeedTrans = false;
           // Change la frame d'animation à afficher
           Fut2PresEtat();
           ResultAction();
           // On ne doit pas faire avancer le personnage
           AvancePerso = false;
		   
		   // Declenche : effets a retour de force, bruitages, ...
		   collisionDetected();
        }
        else
        {	peCollideDirection = -1;	// Aucune Collision de détectée
			peHasJustCollide = true;
        }	
      }
      else
      {


         #ifdef PERSOLIB_DEBUG
         DS->pDDSBack->Lock2();
         if (ModelePersoType==HERO1) DS->pDDSBack->PutPixel(peX-ViewMap->ScreenX,peY-ViewMap->ScreenY,0x08E308);
         DS->pDDSBack->UnLock();
         #endif
      }
    }

    // Rétablit les nouvelles coordonnées du perso si il n'y a pas eu de collisions
    if (AvancePerso)
    {    SetCoords(newPersoNivX, newPersoNivY, newPersoNivU, newPersoNivV, newPeX, newPeY, newPeU, newPeV);
    }

    // fait suivre la caméra pour que le perso soit tjs au milieu
    if (ModelePersoType==HERO1)
    { ViewMap->OldScreenX = ViewMap->ScreenX;
	  ViewMap->OldScreenY = ViewMap->ScreenY;
	  ViewMap->ScreenX = peX - ViewMap->ScreenViewX/2;
      ViewMap->ScreenY = peY - ViewMap->ScreenViewY/2;
      ViewMap->PosCoinUV();
    }
}
//----------------------------------------------------------------------------//

//=== Calcul les coords (U,V) des points (px,py) =============================//
//=== et retourne le coin du losange dans lequel il se trouve ================//
void Personnage::ConvertXYCtoUVC(int px, int py,int &pu, int &pv, eVertical &vert, eHorizontal &horiz,
                                 bool strictGauche, bool strictBas)
{   // Calcul pu et pv
    double rx = px* ISO_HEIGHT_HALF;
    double ry = py * ISO_WIDTH_HALF;
    // Arrondi vers le bas : int() rapprochait de 0 les points situes hors de la carte,
    // qui tombaient alors en dehors du losange calcule
    pu = int( std::floor( ( rx + ry ) / ISO_DENOMINATEUR ) );
    pv = int( std::floor( ( ry - rx ) / ISO_DENOMINATEUR ) );
    // puis calcul la difference
    int tempX = ( pu - pv ) * ISO_WIDTH_HALF;
    int tempY = ( pu + pv ) * ISO_HEIGHT_HALF;
    int difX = px - tempX;
    int difY = py - tempY;

/*   int lX, lY;
   ViewMap->TransXYtoUV(px,py,&pu,&pv);
   ViewMap->TransUVtoXY(pu,pv,&lX,&lY);
   int difX = px - lX;
   int difY = py - lY; */


	if (   (difX>ISO_WIDTH_HALF) ||  (difX<-ISO_WIDTH_HALF) 
	    || (difY<0) || (difY>ISO_HEIGHT) )
	{
		#ifdef CBUILDER
		Application->Terminate();
		#else
		ZG_BREAK();
		#endif
	}

    if (strictGauche)
    { if (difX >=0) horiz = DROITE;   // point à DROITE du losange
      else          horiz = GAUCHE;   // point à GAUCHE du losange
    } else
    { if (difX >0)  horiz = DROITE;   // point à DROITE du losange
      else          horiz = GAUCHE;   // point à GAUCHE du losange
    }
    if (strictBas)
    { if (difY > ISO_HEIGHT_HALF) vert = BAS;   // point en BAS du losange
      else                        vert = HAUT;  // point en HAUT du losange
    } else
    { if (difY >=ISO_HEIGHT_HALF) vert = BAS;   // point en BAS du losange
      else                        vert = HAUT;  // point en HAUT du losange
    }
}
//----------------------------------------------------------------------------//

//--- Structure représentant les coordonnées d'un point (U,V) sur la map ---
struct tPoint
{ int u, v;
  void SetPoint(int i_u, int i_v) { u = i_u; v = i_v; };
  bool Equal(int &u2,int &v2) { return ((u==u2) && (v==v2)); };
};
//--- Tableau  de points à 2 colonnes et N lignes ---
const unsigned int MAX_LIGNES  = 50,
                   NB_COLONNES = 2;
tPoint Tab [MAX_LIGNES][NB_COLONNES];


//=== Collisions du perso avec le décors =====================================//
bool Personnage::DetectColis_Decors(double &newPersoNivX, double &newPersoNivY, double &newPersoNivU, double &newPersoNivV, int &newPeX, int &newPeY, int &newPeU, int &newPeV)
{  // Récupère les coordonnées du rectangle de la zone au sol du perso
   int pt_x1 = ((SpriteTilePerso*) ModelePerso->STLPersonnage->SprIndex[peSprNumLib])->GSprInf->ZoneSol.x1,
       pt_y1 = ((SpriteTilePerso*) ModelePerso->STLPersonnage->SprIndex[peSprNumLib])->GSprInf->ZoneSol.y1,
       pt_x2 = ((SpriteTilePerso*) ModelePerso->STLPersonnage->SprIndex[peSprNumLib])->GSprInf->ZoneSol.x2,
       pt_y2 = ((SpriteTilePerso*) ModelePerso->STLPersonnage->SprIndex[peSprNumLib])->GSprInf->ZoneSol.y2;
   // Et les coordonnées du centre des pieds ddu perso
   int gravX = ((SpriteTilePerso*) ModelePerso->STLPersonnage->SprIndex[peSprNumLib])->GSprInf->GravSol.x,
       gravY = ((SpriteTilePerso*) ModelePerso->STLPersonnage->SprIndex[peSprNumLib])->GSprInf->GravSol.y;
   // Convertit les coordonnées du rectangle dans le repère de l'écran
   int pX1 = newPeX - (gravX - pt_x1),
       pY1 = newPeY - (gravY - pt_y1),
       pX2 = newPeX - (gravX - pt_x2),
       pY2 = newPeY - (gravY - pt_y2);

   //*** Debug ***
   #ifdef PERSOLIB_DEBUG
   DS->pDDSBack->Lock2();
   if (ModelePersoType==HERO1)
   { DS->pDDSBack->PutPixel(pX1-ViewMap->ScreenX,pY1-ViewMap->ScreenY,0x08E308);
     DS->pDDSBack->PutPixel(pX2-ViewMap->ScreenX,pY1-ViewMap->ScreenY,0x08E308);
     DS->pDDSBack->PutPixel(pX1-ViewMap->ScreenX,pY2-ViewMap->ScreenY,0x08E308);
     DS->pDDSBack->PutPixel(pX2-ViewMap->ScreenX,pY2-ViewMap->ScreenY,0x08E308);
   }
   DS->pDDSBack->UnLock();
   #endif

   // Convertit ces coordonnées de type (X,Y) en (U,V) et récupère le coin
   // du losange dans lequel ils se trouvent
   int U1, V1, U2, V2, U3, V3, U4, V4;
   eVertical   vert1,  vert2,  vert3,  vert4;
   eHorizontal horiz1, horiz2, horiz3, horiz4;

   // Point en HAUT à GAUCHE (U1,V1)
   ConvertXYCtoUVC(pX1, pY1, U1, V1, vert1, horiz1, false, false);
   // Point en HAUT à DROITE (U2,V2)
   ConvertXYCtoUVC(pX2, pY1, U2, V2, vert2, horiz2, true, false);
   // Point en BAS à GAUCHE (U3,V3)
   ConvertXYCtoUVC(pX1, pY2, U3, V3, vert3, horiz3, false, true);
   // Point en BAS à DROITE (U4,V4)
   ConvertXYCtoUVC(pX2, pY2, U4, V4, vert4, horiz4, true, true);

   //=== Début de l'algo ===
   // Index du tableau
   int indexG=0, indexD=0;
   const int cGAUCHE = 0,
             cDROITE = 1;

   //--- I] Remplissage des 1ères lignes du tableau ---
   // 0) Si les 2 points du haut (U1,V1) et (U2,V2) sont sur la même CASE
   if ((U1==U2) && (V1==V2))
   {  Tab[indexG][cGAUCHE].SetPoint(U1,V1);
      Tab[indexD][cDROITE].SetPoint(U2,V2);
      indexG = indexD = 0;
   }
   else
   { // 1) Si les 2 points du haut (U1,V1) et (U2,V2) sont sur la même LIGNE
     if ((U1+V1)==(U2+V2))
     {  // 1.a) Si ils sont en HAUT
        if (vert1==HAUT)
        {  Tab[indexG][cGAUCHE].SetPoint(U1,V1-1);
           Tab[indexD][cDROITE].SetPoint(U2-1,V2);
           Tab[indexG+1][cGAUCHE].SetPoint(U1,V1);
           Tab[indexD+1][cDROITE].SetPoint(U2,V2);
           indexG = indexD = 1;  // index sur la 2nde ligne du tableau
        }
        else  // 1.b) Sinon ils sont en BAS
        {  Tab[indexG][cGAUCHE].SetPoint(U1,V1);
           Tab[indexD][cDROITE].SetPoint(U2,V2);
           indexG = indexD = 0;   // index sur la 1ère ligne du tableau
        }
     }
     // 2) Sinon un des 2 Points est plus haut que l'autre
     else
     {  // 2.a)  Si c'est le point en HAUT à DROITE qui est le plus haut
        if ((U1+V1)>(U2+V2))
        {  Tab[indexG][cGAUCHE].SetPoint(U1,V1-1);
           Tab[indexD][cDROITE].SetPoint(U2,V2);
           Tab[indexG+1][cGAUCHE].SetPoint(U1,V1);
           indexG = 1; indexD = 0;
        }
        else  // 2.b) Sinon c'est le point en HAUT à GAUCHE qui est le plus haut
        {  Tab[indexG][cGAUCHE].SetPoint(U1,V1);
           Tab[indexD][cDROITE].SetPoint(U2-1,V2);
           Tab[indexD+1][cDROITE].SetPoint(U2,V2);
           indexG = 0; indexD = 1;
        }
     }
   }

   //--- II] Remplissage des 2 colonnes du tableau ---
   for (int col = 0; col < NB_COLONNES; col++)  // Pour chacune des 2 colonnes faire
   {  // 1) Détermine l'index à utiliser dépendant des colonnes et le point d'arrêt
      int index = 0, termU = 0, termV = 0;
      eHorizontal  horiz = horiz1;
      switch (col)
      {  case cGAUCHE : index = indexG; termU = U3; termV = V3; horiz = horiz1; break;
         case cDROITE : index = indexD; termU = U4; termV = V4; horiz = horiz2; break;
      }
      // 2) Détermine le sens de descente du tableau
      eHorizontal direct;
      direct = horiz;     // Si le coin est à Gauche alors on va à Gauche, sinon on va à Droite

      // 3) Tant que l'on est pas arrivé en bas de la colonne -> on descend
      int tempU, tempV;
      while (!Tab[index][col].Equal(termU,termV))
      {  // 3.a) On récupère les coordonnées de l'ancienne case
         tempU = Tab[index][col].u;
         tempV = Tab[index][col].v;
         index++;     // On descend d'une ligne

         // Hors de la carte, les arrondis peuvent empecher d'atteindre la case du bas : la
         // colonne debordait du tableau. On refuse alors le deplacement.
         if (index >= static_cast<int>(MAX_LIGNES) - 1) return true;

         // 3.b) On choppe la new case
         switch (direct)
         {  case GAUCHE : Tab[index][col].SetPoint(tempU,tempV+1); direct = DROITE; break;
            case DROITE : Tab[index][col].SetPoint(tempU+1,tempV); direct = GAUCHE; break;
         }
      }

      // 4) On remet les index gauche & droite au bon niveau
      switch (col)
      {  case cGAUCHE : indexG = index; break;
         case cDROITE : indexD = index; break;
      }
      // Normalement, en principe, on a ici :
      //   -  Tab[indexG,cGAUCHE] = (U3,V3)
      //   -  Tab[indexD,cDROITE] = (U4,V4)
   }

   //--- III] Remplissage de la dernière ligne ---
   int indexMax;
   // 0) => si les 2 points (U3,V3) et (U4,V4) ne sont pas confondu alors
   if (!((Tab[indexG][cGAUCHE].u==Tab[indexD][cDROITE].u) && (Tab[indexG][cGAUCHE].v==Tab[indexD][cDROITE].v)))
   // <=> !(U3==U4 && V3==V4)
   {  //  1) Si ces 2 points sont sur la même ligne
      if ((U3+V3)==(U4+V4))
      {  // 1.a) Si ils sont en HAUT, c'est fini
         if (vert3==HAUT) { indexMax = indexG; }
         else
         { // 1.b) Sinon, ils sont en BAS et faut complète la dernière ligne
           Tab[indexG+1][cGAUCHE].SetPoint(U3+1,V3);
           Tab[indexD+1][cDROITE].SetPoint(U4,V4+1);
           indexMax = indexG+1;
         }
      }
      else // 2) Si ils ne sont pas sur la même ligne
      {  // 2.a) Si c'est le point en bas à droite (U4,V4) qui est le plus haut
         if (indexG>indexD)
         {  Tab[indexD+1][cDROITE].SetPoint(U4,V4+1);
            indexMax = indexG;
         }
         else // 2.b) c'est le point (U3,V3) qui est le plus haut des 2
         {  Tab[indexG+1][cGAUCHE].SetPoint(U3+1,V3);
            indexMax = indexD;
         }
      }
   }
   else
   {  indexMax = indexG;
   }

   // IV]  Affichage des résultats => Debuggage
   int cU, cV, cUMax, cVMax;

   // 1) Pour toutes les lignes remplies du tableau
   for (int index=0; index <= indexMax ; index++)
   {  // 2) On scrute toutes les cases de la ligne de gauche à droite
      cU = Tab[index][cGAUCHE].u;
      cV = Tab[index][cGAUCHE].v;
      cUMax = Tab[index][cDROITE].u;
      cVMax = Tab[index][cDROITE].v;
     //*** Debuggage *** if ((cU+cV)!=(cUMax+cVMax)) return false;
      bool finalLigne = false;
      while (!finalLigne)
      {  // Pour l'instant, affiche les losanges
         int lX, lY;
         if ((cU>0) && (cV>0))
         {  ViewMap->TransUVtoXY(cU,cV,&lX,&lY);
            #ifdef PERSOLIB_DEBUG
            if (ModelePersoType==HERO1) DS->BackISOTrapeze(lX-ViewMap->ScreenX,lY-ViewMap->ScreenY, 0x001C8C,0);
            #endif
         }

         // Le bord de la carte est un mur : dans l'original le personnage pouvait en sortir
         // par les endroits sans mur, puis le jeu s'arretait ou debordait en memoire
         if ( (cU<0) || (cV<0) || (cU>=MapNiveau->NivWidth) || (cV>=MapNiveau->NivHeight))
           return true;

         // Regarde si cette case se trouve sur un mur
         if (  // Si c'est sur un losange du décors Infranchissable
               (!MapNiveau->PrincEtage->LayerDecors->Carte[(int) cU][(int) cV].isAccessible())
               // Et si il faut des collisions totales
              &&(MapNiveau->PrincEtage->LayerDecors->Carte[(int) cU][(int) cV].TrapCollide == TOTALE) )
         { return true;
         }

         if ((cU==cUMax) && (cV==cVMax)) finalLigne = true;
         cV--; cU++;   // Avance d'une case sur la droite
      }
   }

   return false;       // Tout c'est bien passé ! aucune collisions rencontrées ...
}
//----------------------------------------------------------------------------//

//=== Met à jour tous les paramètres du personnage joueur (Héros) ============//
void Personnage::Update()
{  // Récupère ce que souhaite faire le joueur : état du clavier et du joypad
   Keyb2FutEtat();

   // Transforme ses désirs en réalité (du moins essaye ...)
   Fut2PresEtat();
   updateLife();

   // Le fait avancer <=> peBouge();
   // Transfert des informations de l'action courante vers le perso
   ResultAction();

   // Calcul le déplacement et affecte les nouvelles coordonnées au perso
   DeplacementRealist();   //Deplacement();

   // Itération de l'animation courante
   // Si l'on arrive à la fin de l'animation et rien n'a changé => on revient à son début
   peNumSpriteInterm += peAnimSpeed;
   peNumSprite = (int) peNumSpriteInterm;
   if (peNumSprite>=peNbSprite)
   {	peNumSprite=0;
		peNumSpriteInterm = 0;
		// Mecanisme de synchronisation sur fin d'anim
		if (iEndAnimSynchro != -1) 
		{	MemMutexLib->FreeMutex(iEndAnimSynchro);
			iEndAnimSynchro = -1;
		}
   }

   // Regarde si il n'est pas en face d'un objet du décors
   if (!DetectObjet_Rayon(2, FrontObject))
   {	FrontObject.occupee = false;	// Aucun objet du décors devant le perso 
		FrontObject.decors = NULL;
   }
}
//----------------------------------------------------------------------------//

struct CircleDecors
{	DecorsObjet*  objet;	 //  ptr vers un décors intervenant dans les collisions circulaires
	TileDecors*	  tile;		 //  ptr vers le tile sur lequel le décors s'appuye
	int cercleX, cercleY;	 //  coordonnées du centre du cercle sur la carte
    int rayon;				 //  rayon du cercle

    CircleDecors(DecorsObjet* obj, TileDecors* til, int x, int y, int r):		// Constructeur
    	objet(obj),tile(til),cercleX(x),cercleY(y),rayon(r) {};
};

//=== Changement de repère : ISO -> Cartésien ================================//
void TransUVtoXY(int U, int V, int *X, int *Y)
{   // Coordonnées de l'angle supérieur du trapèze
    *X = ( U - V ) * ISO_WIDTH_HALF;
    *Y = ( U + V ) * ISO_HEIGHT_HALF;
}
//----------------------------------------------------------------------------//

bool isInCircle(int cX, int cY, int rayon, int pX, int pY)
{  int dx = pX - cX;
   int dy = pY - cY;
   return (sqrt(dx*dx + dy*dy) <= rayon);
}

int nbPixel(int cercleX, int cercleY, int rayon, int X1, int Y1, int X2, int Y2, int direction, int &dX, int &dY)
{   int compteur = 0;
	dX = dY = 0;

 	switch (direction)
    { case 0 :  // Ouest    ->  droite verticale
      case 4 :  // Est
			if (Y2>Y1)
            {  for (int y=Y1 ; y <= Y2 ; y++, dY++)
               {  if (isInCircle(cercleX, cercleY, rayon, X1, y)) compteur++;
                  else return compteur;
               }
            } else
            {  for (int y=Y1 ; y >= Y2 ; y--, dY--)
               {  if (isInCircle(cercleX, cercleY, rayon, X1, y)) compteur++;
                  else return compteur;
               }
            }
            break;
      case 2 :  // Sud    ->  droite horizontale
      case 6 :  // Nord
			if (X2>X1)
            {  for (int x=X1 ; x <= X2 ; x++, dX++)
               {  if (isInCircle(cercleX, cercleY, rayon, x, Y1)) compteur++;
                  else return compteur;
               }
            } else
            {  for (int x=X1 ; x >= X2 ; x--, dX--)
               {  if (isInCircle(cercleX, cercleY, rayon, x, Y1)) compteur++;
                  else return compteur;
               }
            }
            break;
      case 1 :  // Sud-Ouest   -> diagonale à partie de haut-gauche
      case 5 :  // Nord-Est
      		if (X2>X1)
            {  for (int x=X1, y=Y1 ; (x<=X2) && (y<=Y2) ; x++, y++, dX++, dY++)
               {  if (isInCircle(cercleX, cercleY, rayon, x, y)) compteur++;
                  else return compteur;
               }
            } else
            {  for (int x=X1, y=Y1 ; (x>=X2) && (y>=Y2) ; x--, y--, dX--, dY--)
               {  if (isInCircle(cercleX, cercleY, rayon, x, y)) compteur++;
                  else return compteur;
               }
            }
      		break;
      case 3 :  // Sud-Est   -> diagonale à partie de haut-droite
      case 7 :  // Nord-Ouest
      		if (X2<X1)
            {  for (int x=X1, y=Y1 ; (x>=X2) && (y<=Y2) ; x--, y++, dX--, dY++)
               {  if (isInCircle(cercleX, cercleY, rayon, x, y)) compteur++;
                  else return compteur;
               }
            } else
            {  for (int x=X1, y=Y1 ; (x<=X2) && (y>=Y2) ; x++, y--, dX++, dY--)
               {  if (isInCircle(cercleX, cercleY, rayon, x, y)) compteur++;
                  else return compteur;
               }
            }
      		break;
    }
    return -1;
}

// échange 2 integers  (utilisé par l'algo de lignes)
void swap(int &a, int&b)
{   int Temp = a;
    a = b;
    b = Temp;
}

//=== Detecte les collisions avec les petits décors circulaires ==============//
bool Personnage::DetectColis_DecorsCircle(double &newPersoNivX, double &newPersoNivY, double &newPersoNivU, double &newPersoNivV, int &newPeX, int &newPeY, int &newPeU, int &newPeV)
{    const int BlocPerimetre = 4;          // S'intéresse à une zone rectangulaire formée de blocs autour du personnage
     std::vector<CircleDecors> DecorsList; // Liste des décors se trouvant autour du perso
     TMap * MapDecors = MapNiveau->PrincEtage->LayerDecors;    // Carte des décors sur laquelle le perso se trouve [A MODIFIER]

     // 1) Récupération des objets du décors présents à côté du perso et servant lors des tests de collisions circulaires
     int posU, posV;
     DecorsObjet* decors;
     for (int u = -BlocPerimetre ; u <= +BlocPerimetre ; u++)
     { for (int v = -BlocPerimetre ; v <= +BlocPerimetre ; v++)
       { // Position d'un bloc autour du perso
         posU = u + newPeU;
         posV = v + newPeV;
         // Si cette case est dans le niveau
         if ((posU>= 0) && (posV>=0) && (posU<MapDecors->MapWidth) && (posV<MapDecors->MapHeight))
         {  decors = MapDecors->Carte[posU][posV].ptrObjet;
            if (decors!=NULL)  // Si cettte case est occupée par un Objet du décors
            { // Si cet objet tient compte des collisions circulaires
              if (decors->DecorsAnime)  // Objets animés
              { if (decors->SecondTile->CircleCollision)  // Un objet susceptible d'intervenir ds les collisions circulaires trouvé
                {  int cX, cY;
      			   TransUVtoXY(decors->PosU, decors->PosV, &cX, &cY);
                   cX += decors->SecondTile->CircleCenterX - decors->SecondTile->DecorsCornerX - decors->SecondTile->TrapPrincX;
                   cY += decors->SecondTile->CircleCenterY - decors->SecondTile->DecorsCornerY - decors->SecondTile->TrapPrincY;
                   DecorsList.push_back(CircleDecors(decors, decors->SecondTile, cX, cY, decors->SecondTile->CircleRadius));
                }
              } else  // Décors statique
              { if (decors->DecTileObj->CircleCollision)
                {  int cX, cY;
      			   TransUVtoXY(decors->PosU, decors->PosV, &cX, &cY);
                   cX += decors->DecTileObj->CircleCenterX - decors->DecTileObj->DecorsCornerX - decors->DecTileObj->TrapPrincX;
                   cY += decors->DecTileObj->CircleCenterY - decors->DecTileObj->DecorsCornerY - decors->DecTileObj->TrapPrincY;
                   DecorsList.push_back(CircleDecors(decors, decors->DecTileObj, cX, cY, decors->DecTileObj->CircleRadius));
                }
              }
       		}
         }
       }
     }
     if (DecorsList.size()==0) return false;         // Si on n'a pas trouvé d'objets, pas la peine de continuer

     // 2) Elimination des objets situés derrières le perso


     // 3) On récupère les 2 points de la droite située devant le perso
     int x1=0, y1=0, x2=0, y2=0;
     ZoneOrientRect &zonePied = ((SpriteTilePerso*) ModelePerso->STLPersonnage->SprIndex[peSprNumLib])->GSprInf->ZonePied;
     int points[4][2];
     int pointX1=0, pointY1=0, pointX2=0, pointY2=0;

     // Réorientation des points dans le rectangle
 	 if ((peDirection==7) || (peDirection==5) || (peDirection==3) || (peDirection==1))	  // Rectangles Diagonaux
     { points[0][0] = zonePied.x1; points[0][1] = zonePied.y1;
	   points[1][0] = zonePied.x2; points[1][1] = zonePied.y2;
	   points[2][0] = zonePied.x3; points[2][1] = zonePied.y3;
       points[3][0] = zonePied.x4; points[3][1] = zonePied.y4;

       // On arrange ces points de tel manière à ce que le 1er pt soit en haut et que les suivant suivent le sens des aiguilles d'une montre
       for (int i=0 ; i < 4 ; i++)	// on fait monter le point le plus haut en 0 et descendre le pt le plus bas en 3
       { if (points[i][1] < points[0][1]) { swap(points[i][1],points[0][1]); swap(points[i][0],points[0][0]); }
         if (points[i][1] > points[2][1]) { swap(points[i][1],points[2][1]); swap(points[i][0],points[2][0]); }
       }
       // on range les 2 points du milieu
       if (points[1][0]<points[3][0]) { swap(points[1][0],points[3][0]); swap(points[1][1],points[3][1]); }
     } else	     // Rectangles droits
     { pointX1 = zonePied.x1; pointY1 = zonePied.y1; pointX2 = zonePied.x3; pointY2 = zonePied.y3;
       if (pointX1>pointX2) { swap(pointX1,pointX2); swap(pointY1,pointY2); };
     }

     // -> On les récupère suivant son orientation dans la vue du jeu
     switch (peDirection)
     {  case 7 : // Nord-Ouest
              x1 = points[3][0]; y1 = points[3][1]; x2 = points[0][0]; y2 = points[0][1];  break;
        case 1 :  // Sud-Ouest
              x1 = points[2][0]; y1 = points[2][1]; x2 = points[3][0]; y2 = points[3][1];  break;
        case 3 :  // Sud-Est
              x1 = points[1][0]; y1 = points[1][1]; x2 = points[2][0]; y2 = points[2][1];  break;
        case 5 :  // Nord-Est
              x1 = points[0][0]; y1 = points[0][1]; x2 = points[1][0]; y2 = points[1][1];  break;
        case 4 :  // Est
              x1 = pointX2; y1 = pointY1;  x2 = pointX2; y2 = pointY2;  break;
       	case 6 :  // Nord
       		  x1 = pointX1; y1 = pointY1;  x2 = pointX2; y2 = pointY1;  break;
       	case 2 :  // Sud
       		  x1 = pointX1; y1 = pointY2;  x2 = pointX2; y2 = pointY2;  break;
       	case 0 :  // Ouest
              x1 = pointX1; y1 = pointY1;  x2 = pointX1; y2 = pointY2;  break;
     }
     // Et les coordonnées du centre des pieds ddu perso
     int gravX = ((SpriteTilePerso*) ModelePerso->STLPersonnage->SprIndex[peSprNumLib])->GSprInf->GravSol.x,
         gravY = ((SpriteTilePerso*) ModelePerso->STLPersonnage->SprIndex[peSprNumLib])->GSprInf->GravSol.y;

     x1 += newPeX - gravX;
     y1 += newPeY - gravY;
     x2 += newPeX - gravX;
     y2 += newPeY - gravY;

	 #ifdef PERSOLIB_DEBUG
     // Convertit les coordonnées du rectangle dans le repère de l'écran
     int pX1 = x1 - ViewMap->ScreenX,
         pY1 = y1 - ViewMap->ScreenY,
         pX2 = x2 - ViewMap->ScreenX,
         pY2 = y2 - ViewMap->ScreenY;

	 //  TRACEDBG("x1 : %d / y1 : %d  / x2 : %d / y2 : %d / Orientation : %d\n", x1, y1, x2, y2, peDirection);
	 DS->pDDSBack->Line(pX1, pY1, pX2, pY2, (0<<11) & (0<<5) & (15) );
	 #endif

     // 4) Pour chacun des cercles, on va déterminer si un des points de cette droite est à l'intérieur
     bool pt1, pt2;
     for (uint i=0 ; i < DecorsList.size() ; i++)
     {	// Regarde si l'un des 2 points est inscrit dans le cercle
        int cercleX = DecorsList[i].cercleX;
        int cercleY = DecorsList[i].cercleY;
        int rayon = DecorsList[i].rayon;
     	pt1 = isInCircle(cercleX, cercleY, rayon, x1, y1);
        pt2 = isInCircle(cercleX, cercleY, rayon, x2, y2);
        //TRACEDBG("i : %d  /  pt1 : %b  /pt 2 : %b  / cercleX : %d / cercleY : %d\n", i, pt1, pt2,DecorsList[i].cercleX,DecorsList[i].cercleY);

        // Si l'un des 2 points est à l'intérieur du cercle, on regarde de combien de pixels on doit décaler le perso pour qu'il ne soit plus dedans
        if ( (pt1 && !pt2)  || (!pt1 && pt2) )
        {  int beginX, beginY, endX, endY;
           if (pt1) { beginX = x1; beginY = y1; endX = x2; endY = y2; }
           else     { beginX = x2; beginY = y2; endX = x1; endY = y1; }

           int DX, DY;
           nbPixel(cercleX, cercleY, rayon, beginX, beginY, endX, endY, peDirection, DX, DY);

           // Longueur du décalage, quel que soit son sens : la somme signée ne laissait glisser
           // le héros que vers la droite ou le bas
           int DXY = abs(DX)+abs(DY);
           if ((DX!=0) && (DY!=0)) DXY = (int) ((double) DXY / RACINEde2);
           // On décale le perso et on change ses coordonnées
           if ((DXY > 0) && (DXY <= MAX_DECAL_PIXELS))
           {  newPeX+=DX;
              newPeY+=DY;
              // -> En partant des coordonnées exprimées en pixels, on arrive aux coords du monde
			  ConvNivPeXYtoUV(newPeX, newPeY, newPersoNivU, newPersoNivV);
              ConvNivUV2XY(newPersoNivU, newPersoNivV, newPersoNivX, newPersoNivY);
              newPeU = (int) newPersoNivU;  newPeV = (int) newPersoNivV;

                 //TRACEDBG("dX : %d  dY : %d  dXY : %d\n", DX, DY, DXY);
           } else
           // Le nb de pixels afin de décaler le perso est trop important et l'on doit le stopper net
           if (DXY > MAX_DECAL_PIXELS)
           {  return true;
           }
        } else
        if ( pt1 && pt2 )	// Les 2 points sont dans le cercle -> Vrai collision indétournable
        {  return true;
        }
     }
     return false;
}
//----------------------------------------------------------------------------//

//=== Detection des collisions avec les autres personnages ===================//
bool Personnage::DetectColis_Personnages(double &newPersoNivX, double &newPersoNivY, double &newPersoNivU, double &newPersoNivV, int &newPeX, int &newPeY, int &newPeU, int &newPeV)
{	// [PROVISOIRE] Rayon a determiner d'apres les caracteristiques des 2 persos
	static double rayon = 1.0;
	// Pour l'instant, on detecte seulement si il y'a un ou plusieurs personnages dans
	// un certains perimetre autour des ce personnage
	for (unsigned int i=0; i < LGP.getCharacterCount(); i++)
	{	Personnage *perso = LGP.getPersoAtIndex(i);
		// Le corps d'un perso mort ne barre plus le passage le temps qu'il disparaisse
		if ((perso!=NULL) &&(perso->GetID() != GetID()) && (perso->isAlive()))
		{	// On a trouve un personnage dans ce cercle qui est potentiellement 
			// en collision avec ce personnage
			if (perso->isInsideCircle(newPersoNivX, newPersoNivY, rayon))
			{	bool collision = false;
				// On peut toujours s'eloigner : sinon un ogre au contact retenait le heros
				double oldX = PersoNivX - perso->PersoNivX, oldY = PersoNivY - perso->PersoNivY;
				double newX = newPersoNivX - perso->PersoNivX, newY = newPersoNivY - perso->PersoNivY;
				if (newX*newX + newY*newY > oldX*oldX + oldY*oldY) continue;
				// Si ils sont tous les 2 a l'arret -> pas de collision
				// -> ca permet au personnage de quand-meme tourner sur lui-meme
				collision = !((peSpeed==0) && (perso->peSpeed==0));
				if (collision) return true;

				// Si ils se dirigent dans des direction opposees
				collision = isMovingTowards(perso);
				if (collision) return true;
			}
		}
	}
	return false;
}
//----------------------------------------------------------------------------//

bool isCloseDirection(eMapDirection dir1, eMapDirection dir2)
{	if (dir1 == dir2) return true;
	switch (dir1)
	{	case Map_N : if ((dir2==Map_NE) || (dir2==Map_NO)) return true;
		case Map_S : if ((dir2==Map_SE) || (dir2==Map_SO)) return true;
		case Map_E : if ((dir2==Map_NE) || (dir2==Map_SE)) return true;
		case Map_O : if ((dir2==Map_NO) || (dir2==Map_SO)) return true;
		case Map_NE: if ((dir2==Map_N ) || (dir2==Map_E )) return true;
		case Map_NO: if ((dir2==Map_N ) || (dir2==Map_O )) return true;
		case Map_SE: if ((dir2==Map_S ) || (dir2==Map_E)) return true;
		case Map_SO: if ((dir2==Map_S ) || (dir2==Map_O)) return true;
	}
	return false;
}

// === Renvoi vrai si l'un des 2 persos (au moins) se dirige dans la  ========//
// direction de l'autre
bool Personnage::isMovingTowards(Personnage *perso)
{	
	// Attention : getDirection() utilise les coordonnees actuelles des persos
	// et non les futures. Ca devrait marcher parcequ'ils ne se teletransportent
	// pas et que les deplacements sont de petits ordres de grandeur
	eMapDirection dir = getDirection(perso);
	if ((peSpeed!=0) && (isCloseDirection(dir, (eMapDirection) peFutDirection))) return true;
	
	dir = perso->getDirection(this);
	if ((perso->peSpeed!=0) && (isCloseDirection(dir, (eMapDirection) perso->peFutDirection))) return true;
	
	return false;
}
//----------------------------------------------------------------------------//

// === Renvoi la direction cardinale la plus coherente entre les positions ===//
// de 2 personnages : de ce personnage -> vers le personnage @dest
eMapDirection Personnage::getDirection(Personnage* dest)
{	double xB = dest->PersoNivX - PersoNivX;
	double yB = dest->PersoNivY - PersoNivY;
	
	if ((xB>0) && (yB<=-2*xB)) return Map_S;
	if ((xB<0) && (yB<= 2*xB)) return Map_S;

	if ((xB<0) && (yB>=-2*xB)) return Map_N;
	if ((xB>0) && (yB>= 2*xB)) return Map_N;

	if (xB>0)
	{	if ((yB>0) && (yB<= xB/2)) return Map_E;
		if ((yB<0) && (yB>=-xB/2)) return Map_E;
	} else
	{	if ((yB>0) && (yB<=-xB/2)) return Map_O;
		if ((yB<0) && (yB>= xB/2)) return Map_O;
	}

	if ((xB>0) && (yB>0)) return Map_NE;
	if ((xB>0) && (yB<0)) return Map_SE;
	if ((xB<0) && (yB>0)) return Map_NO;
	if ((xB<0) && (yB<0)) return Map_SO;
	
	return Map_N;
}


//=== Modifie les coordonnées du personnage ==================================//
void Personnage::SetCoords(const double &X,const double &Y, const double &U, const double &V, int pex, int pey, int peu, int pev)
{	PersoNivX = X;	PersoNivY = Y;
    PersoNivU = U;	PersoNivV = V;
    peX = pex; peY = pey;
    peU = peu; peV = pev;	
}
void Personnage::SetCoords(double X, double Y)
{	PersoNivX = X;
    PersoNivY = Y;
    PersoNivXY2UV();
    PersoNivXYtoPeXY();
}
//----------------------------------------------------------------------------//


//=== Vérifie si il y'a des obstacles
bool Personnage::DetectColis_Possibility(double posNivX, double posNivY, int direction)
{	return false;
}

//== Détecte si un objet du décors est présent devant lui à un certains rayon //
bool Personnage::DetectObjet_Rayon(int rayon, CaseOccupee& BlocObjet)
{
    TMap * MapDecors = MapNiveau->PrincEtage->LayerDecors;    // Carte des décors sur laquelle le perso se trouve [A MODIFIER]

    // 1) Détermination du nb de cases à explorer d'après le rayon de recherche
    int NbCases = rayon*3;
    std::vector<CaseOccupee> cases(NbCases);	// l'original ne liberait jamais son tableau

	// 2) Convertion de la direction "Ecran" vers la direction "Carte"
    eMapDirection peDirectionMap = (eMapDirection) peDirection;

    // 3) A partir de la direction du perso, on recherche si les cases qu'il va falloir scruter
    int DepU, DepV,  // pt de départ à gauche devant le perso
    	IncU=0, IncV=0,  difU=0, difV=0;
    bool diag = false;
    switch (peDirectionMap)   // Direction à l'écran
    {	// Deplacement en diagonal sur la carte réelle du monde
        case Map_SO : difU = 0; difV = 1; IncU =-1;  IncV = 1; diag = true; break;
        case Map_SE : difU = 1; difV = 0; IncU = 1;  IncV = 1; diag = true; break;
        case Map_NE : difU = 0; difV =-1; IncU = 1;  IncV =-1; diag = true; break;
        case Map_NO : difU =-1; difV = 0; IncU =-1;  IncV =-1; diag = true; break;
        // Déplacements horizontaux
        case Map_E : IncU = rayon;  IncV = 3; difU = 1; difV =-1; break;
        case Map_O : IncU =-rayon;  IncV =-3; difU =-1; difV = 1; break;
        // Déplacements verticaux
        case Map_S : IncV = rayon;  IncU =-3; difU = 1; difV =  1; break;
        case Map_N : IncV =-rayon;  IncU = 3; difU =-1; difV = -1; break;
    }
	DepU = peU + difU;
	DepV = peV + difV;

    // 4) On détermine (d'après un petit algo) si les cases qui nous intéressent sont occupées ou non
    int cU = DepU;
  	int cV = DepV;
    int ind = 0;
    TCase *bloc;
    DecorsObjet* dec;
    //   - Cas d'une orientation en diagonale
	if (diag)
    {   for (int j=0 ; j < 3 ; j++)
    	{
        	for (int i=0 ; i < rayon ; i++)
    		{
                if ((cU>=0) && (cV>=0) && (cU<MapDecors->MapWidth) && (cV<MapDecors->MapHeight))
                {
                	bloc = &MapDecors->Carte[cU][cV];
                	dec = bloc->ptrObjet; 
                	if (dec!=NULL)
                	{	// On a trouvé un bloc sur lequel se trouve un objet du décors
                        cases[ind].occupee = true;
                        cases[ind].posU = cU;
                        cases[ind].posV = cV;
                        cases[ind].decors = dec;
                        cases[ind].decID = dec->NumObjet;
                        // Calcul de la distance
                        float difu = (float) (cU + 0.5 - PersoNivU);
                        float difv = (float) (cV + 0.5 - PersoNivV);
                        cases[ind].dist = difu*difu + difv*difv;
                        //TRACEDBG("Occupe en (%d, %d) par n°%d a une dist de %f\n", cU, cV, dec->NumObjet, cases[ind].dist);
                    }
                }
        		cU += IncU;
            	cV += IncV;
                ind++;
        	}
            if (j==0)
            {	DepU += (difU==0) ?  IncU : 0;
            	DepV += (difV==0) ?  IncV : 0;
            } else  // (j==1)
            {	DepU += (difV==0) ? -IncU : 0;
            	DepV += (difU==0) ? -IncV : 0;
            }
            cU = DepU;
  			cV = DepV;
        }
    }
    else
    //   - Cas d'une orientation horizontale ou verticale
    {   int iU = (IncV >0) ? 1 : -1;
        int iV = (IncU >0) ? 1 : -1;
    	for (int i=0 ; i < abs(IncU) ; i++)
        {  	for (int j=0 ; j < abs(IncV) ; j++)
        	{   if ((cU>=0) && (cV>=0) && (cU<MapDecors->MapWidth) && (cV<MapDecors->MapHeight))
                {
                	bloc = &MapDecors->Carte[cU][cV];
                	dec = bloc->ptrObjet;
                	if (dec!=NULL)
                	{	// On a trouvé un bloc sur lequel se trouve un objet du décors
                        cases[ind].occupee = true;
                        cases[ind].posU = cU;
                        cases[ind].posV = cV;
                        cases[ind].decors = dec;
                        cases[ind].decID = dec->NumObjet;
                        // Calcul de la distance
                        float difu = (float) (cU + 0.5 - PersoNivU);
                        float difv = (float) (cV + 0.5 - PersoNivV);
                        cases[ind].dist = difu*difu + difv*difv;
                    }
                }
                cV += iV;
                ind++;
            }
            cU += iU;
        }
    }

    // 5) On recherche le décors le plus proche du perso, d'abord parmi ceux qui ont un script :
    //    un simple élément de décor posé devant un vase empêchait de le briser
    int indice = -1;
    bool scriptmin = false;
    float distmin = -1;
    for (int i=0; i < NbCases ; i++)
    {	if (cases[i].occupee)
    	{	bool script = (cases[i].decors->GetScriptID() != 0);
    		if ((indice==-1) || (script && !scriptmin) || ((script==scriptmin) && (cases[i].dist < distmin)))
        	{	indice = i;
            	scriptmin = script;
            	distmin = (float) cases[i].dist;
            }
        }
    }

    // 6) Si l'on a trouvé un décors, on renvoie ses coordonnées
    if (indice != -1)
    {   BlocObjet = cases[indice];
    	BlocObjet.dist = sqrt(BlocObjet.dist);	//
        return true;
    }

	return false;	// aucun décors à proximité
}


//=== Classe ClisteObjetFrame ================================================//
//== Gère une liste d'objets de couple numObjet-numFrame                    ==//

//=== recherche du numéro de la frame d'aprés un type d'objet renvoi ===
//  - 0 si pas trouvé dans la liste
//  - ou numFramAnimlSuperposee.
int ClisteObjetFrame::Search(int numTypObj)
{  for (uint i=0; i < TabObjetFrame.size(); i++)
   {  if (TabObjetFrame[i].numIDTypeObjet == numTypObj)
      { return TabObjetFrame[i].numFrameAnimSuperposee;
      }
   }
   return 0;
};
//----------------------------------------------------------------------------//

//=== Indique si ce personnage est à l'intérieur de la zone n°zoneID =========//
bool Personnage::isCharacterInZone(MapZone *zone)
{	return (zone->isPointInZone(PersoNivX, PersoNivY));
}
//----------------------------------------------------------------------------//


////////////////////////////////////////////////////////////////////////////////
// Fonctions liées aux zones dans lesquelles se trouve le perso				  //
////////////////////////////////////////////////////////////////////////////////

//=== Renvoi vrai si le perso est dans la zone n°'id' ========================//
bool Personnage::isInInsideZone(int id)
{	std::list<int>::iterator iter;
	for (iter = lInsideZone.begin(); iter != lInsideZone.end() ; iter++)
	{	if ((*iter) == id) return true;
	}
	return false;
}
//=== Efface telle zone ======================================================//
void Personnage::DelInsideZone(int id)
{	lInsideZone.remove(id);	
}
//=== Ajoute une zone ========================================================//
void Personnage::AddInsideZone(int id)
{	lInsideZone.push_back(id);
}
//----------------------------------------------------------------------------//


//=== Renvoi un ptr vers le personnage que l'on vient de toucher =============//
Personnage* Personnage::GetPersoTouche()
{	// Vérifie si y'a pas un perso juste en face de soi
	// -> regarde si devant soi, dans un cercle de rayon 1 mètre, il y'a pas un perso
	// La portee depend aussi de l'arme dont il s'est servi (lance vs poignard)
	
	double portee = 1;		// Portee et rayon par defaut	
	double rayon = 0.7;
	
	switch (ArmeEnMain)
	{	case EPEE1:
			portee = 1.2;
			rayon = 0.8;
			break;
		case NOWEAPON:
		default:
			break;
			
	}


	double portee_HV   = portee;
    double portee_Diag = portee / sqrt(2);

	// Convertion Direction Ecran -> Direction Carte
	eMapDirection peDirectionMap = (eMapDirection) peDirection;
	
	// Direction à l'écran
	double circleX = PersoNivX; 
	double circleY = PersoNivY;
	switch (peDirectionMap)   
	{   // Deplacement en diagonal sur la Carte
		case Map_SO : circleX-=portee_Diag; circleY+=portee_Diag; break;
		case Map_SE : circleX+=portee_Diag; circleY+=portee_Diag; break;
		case Map_NE : circleX+=portee_Diag; circleY-=portee_Diag; break;
		case Map_NO : circleX-=portee_Diag; circleY-=portee_Diag; break;
		// Déplacements horizontaux
		case Map_E : circleX+=portee_HV; break;
		case Map_O : circleX-=portee_HV; break;
		// Déplacements verticaux
		case Map_S : circleY+=portee_HV; break;
		case Map_N : circleY-=portee_HV; break;
	};

	return LGP.GetFirstPersoInCircle(circleX, circleY, rayon, GetID());
}
//----------------------------------------------------------------------------//

//=== Indique si le personnage se trouve dans ce cercle ou pas ===============//
bool Personnage::isInsideCircle(double& centX, double &centY, double rayon)
{	return ( (  (PersoNivX - centX)*(PersoNivX - centX) 
			   +(PersoNivY - centY)*(PersoNivY - centY)) 
			< rayon*rayon); 
}
//----------------------------------------------------------------------------//

//=== Comportement du joueur en cas de collisions ============================//
// Declenchement des effets a retour de force, bruitages, ...
void Personnage::collisionDetected(void)
{	// Effet a retour de force si :
	// - c'est le joueur que le perso dirige,
	// - le perso etait en train de courir
	// - on n'en a pas joue un depuis 5 sec
	if (DI->isForceFeedback())
	{	if ((ModelePersoType==HERO1) && (peOldEtat==COURSE1))
		{	
			unsigned int curentTime = GameHistory->GetTime();
			if ((curentTime - uLastCollisionTime) > uTimeIntCollision)
			{	uLastCollisionTime = curentTime;
				g_ForceFeedbackEffectManager.playBumpIntoWall(this, NULL);
			}
		}
	}
}
//----------------------------------------------------------------------------//


////// Methodes heritees de PhysicGame /////////////////////////////////////////

//=== Calcul des degats causes et deduction des points de vie ================//
void Personnage::hitBy(Personnage* opponent)
{	// Cas provisoire pour tous les Ogres
	if (ModelePersoType == OGRE1)
	{	iLife -=  (rand() % 50);
		if (iLife<=0) bDead = true;	
		
		if (bDead)
		{	CreateEvent(EVENTS_STATUS_DIRECT, EVENTS_TYPE_JOUEUR, SCN_TRIGGER_PERSO_DEAD, this);
		}
	} else
	// Le héros encaisse de 10 à 20 points par coup d'ogre
	if ((ModelePersoType == HERO1) && isAlive())
	{	iLife -= 10 + (rand() % 11);
		uLastHurtTime = uLastHealTime = GameHistory->GetTime();
		if (iLife <= 0)
		{	iLife = 0;
			bDead = true;
			peFutEtat = MEURT1; peFutDirection = peDirection;
			GameSoundEffectManager->playSoundFrom(ID_SOUNDEFFECT_DEATH_SCREAMS_1, PersoNivX, PersoNivY);
		}
	}
}
//----------------------------------------------------------------------------//

//=== Fait mourir, revivre et se remettre de ses blessures le héros ==========//
void Personnage::updateLife(void)
{	const unsigned int TPS_REPOS = 5000;	// Tps (en ms) sans coup avant de se remettre
	const unsigned int TPS_POINT = 200;		// Tps (en ms) pour regagner 1 point de vie
	unsigned int curentTime = GameHistory->GetTime();

	// Tué par un ogre, par le robot ou par la touche K
	if ((peEtat == MEURT1) || (peEtat == MORT1))
	{	iLife = 0;
		bDead = true;
		peSpeed = 0;
		peSpeedTrans = false;
	} else
	if (peEtat == RESSUSCITE1)
	{	iLife = 100;
		bDead = false;
	} else
	if (isAlive() && (iLife < 100) && (curentTime - uLastHurtTime >= TPS_REPOS)
		&& (curentTime - uLastHealTime >= TPS_POINT))
	{	iLife++;
		uLastHealTime = curentTime;
	}
}
//----------------------------------------------------------------------------//




