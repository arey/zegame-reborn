////////////////////////////////////////////////////////////////////////////////
// Fichier : PNJLib.cpp  créé le 01/04/1999                                   //
// Classe  : PersoPNJ dérivée de la classe Personnage                         //
// Rôle    : traite tout ce qui au Personnages Non Joueurs :                  //
//           IA, Comportements & réaction, Combats ...                        //
////////////////////////////////////////////////////////////////////////////////

//----------------------------------------------------------- fichiers à inclure
#include <math.h>
#include <algorithm>
#include "ZeNain.h"			// Fichier commun à tout le projet
#include "WorldSimulation.h"
#include "Animall.h"
#include "Consts.h"			// Constantes globales au projet
#include "PNJLib.h"			// fichier d'en-tête
#include "TimeClock.h"		// Horloge du jeu
#include "SoundEffect.h"	// Bruitages des coups

#ifdef VISUALC
#pragma warning(disable : 4063)  
#endif


//=== Unique liste des persos du jeu ===
GamePersos LGP;  // Liste Game Persos



////////////////////////////////////////////////////////////////////////////////
// Classe PNJLib                                                              //
////////////////////////////////////////////////////////////////////////////////

//=== Constructeur ===========================================================//
PersoPNJ::PersoPNJ(int persoType)
   : Personnage(persoType)   // Appelle le constructeur de sa classe racine
{  PNJAction = PASSIF;       // Perso inactif au début
   PNJDeplac = INACTIF;      // Aucun déplacement en cours
   correctdx = correctdy = 0;
   NbCorrect = 0;
   etapeDirX = etapeDirY = 0;
   uFinColere = uProchainChemin = 0;
   CibleU = CibleV = -1;

   //--- Variables d'état changeant par rapport au personnage joueur ---
   peAllCollisions = false;  // Désactive les collisions !
   #ifdef CBUILDER
   randomize();
   #endif
}
//----------------------------------------------------------------------------//

//=== Calcule le chemin à suivre pour aller au point (DestU,DestV) à partir ==//
//    de la position actuelle du PNJ : renvoie un chemin linearisé
bool PersoPNJ::LetsGo(int DestU, int DestV)
{  CheminTrouve.clear();  // Reinitialise le chemin 
   TMap *pMap  = MapNiveau->PrincEtage->LayerDecors;
   PFStats = RechercheChemin(*pMap,GridCoord(peU,peV), GridCoord(DestU,DestV), CheminTrouve, true);

   // Si on n'a pas trouvé de chemins
   if (PFStats.chem_long==0) return false;
   return true;
}
//----------------------------------------------------------------------------//

//=== Gère PROVISOIREMENT l'IA du PNJ ========================================//
void PersoPNJ::Update()
{  // Un perso mort ne se déplace plus : l'état de marche demandé plus bas l'empêchait de finir de mourir
   if (!isAlive())
   { // Tué pendant qu'il se retournait, il oubliait de tomber et restait debout
     if (peEtat != MORT1)
     { peFutDirection = peDirection;
       peFutEtat = MEURT1;
     }
     PNJAction = PASSIF;
     PNJDeplac = INACTIF;
     return;
   }

   // Un ogre frappé ne pense plus qu'à rendre les coups
   if (Riposte()) return;

   // Si le perso est inactif, on essaye de le faire aller quelque part
   if (PNJAction == PASSIF)
   { if ((peEtat==ARRET1) && (peFutEtat==ARRET1))
     {  if ((rand()  %  120)== 0)
        { peFutEtat=STAND1;
          PNJAction = ATTENDRE;
        }
     }
   }

   if (PNJAction == ATTENDRE)
   { if (peEtat==ARRET1)
     {  PNJAction = PASSIF;
     }
   }

   static int pt1u = 5,
              pt1v = 5,
              pt2u = 23,
              pt2v = 35;
   static bool Aller = true;

   // On peut faire déplacer le perso si il a un script et si SE_BALLADE_LIBREMENT_SUR_LA_CARTE est présent
   if (   (hasScript() && isInMemory(106))  // SE_BALLADE_LIBREMENT_SUR_LA_CARTE = 106
	   || ((ModelePersoType==HERO1) && (CFG_DEMO_TOURNANTE)))
   {	if (PNJAction == PASSIF)
		if ((rand() % 100)==0)  // Une chance sur 100 de se déplacer
		{ // On récupère un point au hazard sur la map
		  int ptW = rand() % MapNiveau->PrincEtage->EtageWidth;
		  int ptH = rand() % MapNiveau->PrincEtage->EtageHeight;

		  if (LetsGo(ptW,ptH))
		  { PNJAction = DEPLACEMENT;      // On peut y aller
			PNJDeplac = CHERCHEPOSITION;  // Il faut commencer par se trouner dans la bonne direction
		  }
		}
   }

   // Si le perso est en train de se déplacer vers un point
   if (PNJAction == DEPLACEMENT)
   { // Selon les sous-états dans lesquels il se trouve
     switch (PNJDeplac)
     { case (CHERCHEPOSITION):  //  Recherche la bonne direction
       { // Récupère les 2 points de départ et d'arrivée et détermine la direction à prendre
         GridCoord gDep, gArr;
         gDep = CheminTrouve.back();
         CheminTrouve.pop_back();  // Supprime le point de départ
         gArr = CheminTrouve.back();
         CheminTrouve.push_back(gDep);  // Supprime le point de départ
         MapDirection2 dirASuivre;
         SearchDirection(gDep, gArr, dirASuivre);
         // dirASuivre = M_DROITE;
         // Change de repère : carte vue du dessus -> vue du jeu
         int FutOrient = DirectionMap2Vue(dirASuivre);
         peFutDirection = FutOrient;
         // Rmq: Suivant son orientation actuelle, Fut2PresEtat d"termine si le
         // perso va devoir tourner à gauche, à droite ou carrément se retourner.

         PNJDeplac = POSITIONNEMENT;
       } break; // ** Rmq: peut-être pas indispensable
       case (POSITIONNEMENT):   // En cours de repositionnement
       { // On regarde si le perso est dans la bonne direction
         if (peFutDirection == peDirection)
         {  peFutEtat=MARCHE1;   // On avance
            PNJDeplac = AVANCE;

            // Cible exactement le point d'arrivée en ajustement le déplcament du perso
            GridCoord gDep = CheminTrouve.back();
            CheminTrouve.pop_back();  // Supprime le point de départ
            double diffX = ((double)gDep.x+0.5)*WorldModel.SQR_LENGTH - PersoNivX;
            double diffY = ((double)gDep.y+0.5)*WorldModel.SQR_LENGTH - PersoNivY;
            GridCoord gArr = CheminTrouve.back();
            double distX = ((double)gArr.x+0.5)*WorldModel.SQR_LENGTH - PersoNivX;
            double distY = ((double)gArr.y+0.5)*WorldModel.SQR_LENGTH - PersoNivY;
            double longueur = sqrt(distX*distX + distY*distY);

            // Au moins une correction, même pour une étape d'une seule case : sans elle les écarts
            // s'accumulaient et le perso finissait par manquer sa case
            NbCorrect = std::max(1, (int) (longueur*10));
            correctdx = diffX / NbCorrect;
            correctdy = diffY / NbCorrect;
            etapeDirX = (gArr.x > gDep.x) - (gArr.x < gDep.x);
            etapeDirY = (gArr.y > gDep.y) - (gArr.y < gDep.y);
         }
       } break;
       case (AVANCE):
       { // On regarde si l'on est pas arrivé proche d'un point de destination
         GridCoord gArr = CheminTrouve.back();
         peFutEtat=MARCHE1;   // On avance
         // Corrige sa trajectoire
         if (NbCorrect>0)
         { PersoNivX += correctdx;
           PersoNivY += correctdy;
           PersoNivXY2UV();
           PersoNivXYtoPeXY();
           NbCorrect--;
         }
         // Attention : On fait çà grossièrement pour l'instant
         //if ((peU == gArr.x) && (peV == gArr.y))
         //double longueur = peSpeed * 2 *3/ peNbSprite;
         // Une case dépassée compte comme atteinte : sinon le perso continuait tout droit, hors de la carte
         if (IsHere(gArr,0.2) || IsPast(gArr))
         {
            peFutEtat = ARRET1;
            peEtat = ARRET1;

            if (CheminTrouve.size()>1)  // Si on est pas encore arrivé au bout
            { PNJDeplac = CHERCHEPOSITION;  // Il faut commencer par se trouner dans la bonne direction
            }
            else // On est arrivé au bout du chemin
            { PNJAction = PASSIF;
              PNJDeplac = INACTIF;
              peFutEtat = ARRET1;
//              Application->Terminate();
            }
         }
       } break;
     }

   }
}
//----------------------------------------------------------------------------//

void PersoPNJ::Keyb2FutEtat(void)
{	Update();
}

////////////////////////////////////////////////////////////////////////////////
// Riposte des ogres : prévue dès 1999 (animation DONNECOUP1 d'Ogre.ina), jamais écrite
////////////////////////////////////////////////////////////////////////////////

// Distances en mètres, durées en ms
const double DISTANCE_ARRET   = 1.15;	// Il s'arrête à cette distance du héros...
const double DISTANCE_CONTACT = 1.4;	// ... et ne repart que si le héros la dépasse
const double DISTANCE_COUP    = 1.6;	// Son coup n'atteint pas plus loin
const double DISTANCE_ABANDON = 6.0;	// Il laisse filer le héros
const double DISTANCE_OGRES   = 0.9;	// Ecart entre deux ogres qui se suivent
const unsigned int DUREE_COLERE = 5000;	// Il poursuit le héros ce temps là, compté du dernier coup donné ou reçu
const unsigned int DUREE_ENTRE_COUPS = 1200;
const unsigned int DUREE_ENTRE_CHEMINS = 400;
const int IMAGE_COUP = 5;				// Le bras est tendu sur cette image, l'anim n'en a que 10

//=== Direction à prendre sur la carte pour un déplacement (dx,dy) ===========//
static int DirectionVers(double dx, double dy)
{ static const int directions[8] = { Map_E, Map_SE, Map_S, Map_SO, Map_O, Map_NO, Map_N, Map_NE };
  int secteur = (int) floor(atan2(dy, dx) / (M_PI/4) + 0.5);
  return directions[(secteur + 8) % 8];
}
//----------------------------------------------------------------------------//

//=== Un ogre frappé par le héros se met en colère ===========================//
void PersoPNJ::hitBy(Personnage* opponent)
{ Personnage::hitBy(opponent);
  if ((ModelePersoType == OGRE1) && isAlive() && (opponent != NULL) && (opponent->ModelePersoType == HERO1))
  { uLastHurtTime = GameHistory->GetTime();
    uFinColere = uLastHurtTime + DUREE_COLERE;
  }
}
//----------------------------------------------------------------------------//

//=== S'arrête sur place =====================================================//
void PersoPNJ::Arrete()
{ PNJAction = PASSIF;
  PNJDeplac = INACTIF;
  if ((peEtat == MARCHE1) || (peEtat == DEMITOUR1))
  { peEtat = ARRET1;
    peNumSprite = 0;
    peNumSpriteInterm = 0;
  }
  peFutEtat = ARRET1;
  peSpeed = 0;
  peSpeedTrans = false;
}
//----------------------------------------------------------------------------//

//=== Un autre ogre, plus près du héros, barre-t-il le chemin ? ==============//
bool PersoPNJ::OgreDevant()
{ double dist = hypot(Hero->PersoNivX - PersoNivX, Hero->PersoNivY - PersoNivY);
  for (int i=0; i < LGP.getCharacterCount(); i++)
  { Personnage* perso = LGP.getPersoAtIndex(i);
    if ((perso == NULL) || (perso == this) || (perso->ModelePersoType != OGRE1) || (!perso->isAlive())) continue;
    double autre = hypot(Hero->PersoNivX - perso->PersoNivX, Hero->PersoNivY - perso->PersoNivY);
    if ((autre < dist) && perso->isInsideCircle(PersoNivX, PersoNivY, DISTANCE_OGRES)) return true;
  }
  return false;
}
//----------------------------------------------------------------------------//

//=== Suit et frappe le héros ================================================//
// Renvoie faux si le perso doit suivre son chemin, ou si il n'est pas en colère
bool PersoPNJ::Riposte()
{ if (uFinColere == 0) return false;

  unsigned int curentTime = GameHistory->GetTime();
  double dx = Hero->PersoNivX - PersoNivX;
  double dy = Hero->PersoNivY - PersoNivY;
  double dist = hypot(dx, dy);
  int direction = DirectionVers(dx, dy);

  // Il encaisse un coup : son script demande PRENDCOUP1 à l'image suivante, sans effet si il se tourne
  if ((peEtat == PRENDCOUP1) || (peFutEtat == PRENDCOUP1) || (curentTime - uLastHurtTime < 100))
  { PNJAction = PASSIF;
    PNJDeplac = INACTIF;
    peFutDirection = peDirection;
    return true;
  }

  // Il donne un coup : le héros peut l'esquiver en reculant à temps
  if (peEtat == DONNECOUP1)
  { if ((peNumSprite == IMAGE_COUP) && (dist < DISTANCE_COUP) && (direction == peDirection) && Hero->isAlive())
    { uFinColere = curentTime + DUREE_COLERE;
      Hero->hitBy(this);
      GameSoundEffectManager->playFightSoundAttack(this, Hero);
    }
    peFutEtat = ARRET1;
    peFutDirection = peDirection;
    return true;
  }

  // Sa colère retombe
  if (Hero->isDead() || (curentTime >= uFinColere) || (dist > DISTANCE_ABANDON))
  { uFinColere = 0;
    Arrete();
    peFutDirection = peDirection;
    return true;
  }

  // Le héros est à portée
  if (dist < ((PNJAction == DEPLACEMENT) ? DISTANCE_ARRET : DISTANCE_CONTACT))
  { Arrete();
    peFutDirection = direction;
    if ((peDirection == direction) && (peEtat == ARRET1) && (curentTime - uLastActionHit >= DUREE_ENTRE_COUPS))
    { uLastActionHit = curentTime;
      peFutEtat = DONNECOUP1;
    }
    return true;
  }

  // Le héros s'éloigne : il le suit
  bool attend = OgreDevant();
  if (!attend && (curentTime >= uProchainChemin)
	  && ((PNJAction != DEPLACEMENT) || (Hero->peU != CibleU) || (Hero->peV != CibleV)))
  { CibleU = Hero->peU;
    CibleV = Hero->peV;
    uProchainChemin = curentTime + DUREE_ENTRE_CHEMINS;
    // Hors de la carte, la recherche de chemin lirait n'importe où
    bool trouve = (CibleU >= 0) && (CibleV >= 0) && (CibleU < MapNiveau->NivWidth) && (CibleV < MapNiveau->NivHeight)
                  && LetsGo(CibleU, CibleV);
    // Il ne marque un arrêt que pour tourner
    MapDirection2 dirASuivre = M_NONE;
    if (trouve) SearchDirection(CheminTrouve.back(), CheminTrouve[CheminTrouve.size()-2], dirASuivre);
    if (!trouve || (DirectionMap2Vue(dirASuivre) != peDirection)) Arrete();
    if (trouve)
    { PNJAction = DEPLACEMENT;
      PNJDeplac = CHERCHEPOSITION;
    }
  }
  if (attend || (PNJAction != DEPLACEMENT))
  { Arrete();
    peFutDirection = direction;
    return true;
  }
  return false;
}
//----------------------------------------------------------------------------//

////////////////////////////////////////////////////////////////////////////////
// Fonctions Annexes                                                          //
////////////////////////////////////////////////////////////////////////////////

//--- Change de repère : carte vue du dessus -> vue du jeu -------------------//
int DirectionMap2Vue(MapDirection2 mp)
{ switch (mp)
  { case (M_GAUCHE)    : return or_NO;
    case (M_GAUCHAUT)  : return or_N;
    case (M_HAUT)      : return or_NE;
    case (M_DROITHAUT) : return or_E;
    case (M_DROITE)    : return or_SE;
    case (M_DROITBAS)  : return or_S;
    case (M_BAS)       : return or_SO;
    case (M_GAUCHBAS)  : return or_O;
  }
  return -1;
}
int DirectionMap2Vue(MapDirection mp)
{ switch (mp)
  { case (G_GAUCHE) : return or_NO;
    case (G_HAUT)   : return or_NE;
    case (G_DROITE) : return or_SE;
    case (G_BAS)    : return or_SO;
    case (G_NONE)   : break;
  }
  return -1;
}
//----------------------------------------------------------------------------//

bool PersoPNJ::IsHere(GridCoord gc, double diam)
{ // Calcule en mètres les coords du milieu du trapèze situé en 'gc'
  double midleNivX = ((double)gc.x+0.5)*WorldModel.SQR_LENGTH;
  double midleNivY = ((double)gc.y+0.5)*WorldModel.SQR_LENGTH;

  double dim = sqrt((PersoNivX-midleNivX)*(PersoNivX-midleNivX)+(PersoNivY-midleNivY)*(PersoNivY-midleNivY));

  return (dim < diam);
}
//----------------------------------------------------------------------------//

bool PersoPNJ::IsPast(GridCoord gc)
{ double midleNivX = ((double)gc.x+0.5)*WorldModel.SQR_LENGTH;
  double midleNivY = ((double)gc.y+0.5)*WorldModel.SQR_LENGTH;

  return ((PersoNivX-midleNivX)*etapeDirX + (PersoNivY-midleNivY)*etapeDirY >= 0);
}
//----------------------------------------------------------------------------//

//=== Déplace le perso sur la case (DestU,DestV) =============================//
bool PersoPNJ::MoveTo(int DestU,int DestV)
{	if (LetsGo(DestU,DestV))
    {	PNJAction = PersoPNJ::DEPLACEMENT;      // On peut y aller
		PNJDeplac = PersoPNJ::CHERCHEPOSITION;  // Il faut commencer par se trouner dans la bonne direction
		return true;
    }
	return false;
}
//----------------------------------------------------------------------------//

////////////////////////////////////////////////////////////////////////////////
// Classe GamePersos                                                          //
////////////////////////////////////////////////////////////////////////////////

//=== Constructeur par défaut ================================================//
GamePersos::GamePersos()
{
}
//----------------------------------------------------------------------------//

//=== Destructeur par défaut =================================================//
GamePersos::~GamePersos()
{  Vide();   // Vide la liste des persos
}
//----------------------------------------------------------------------------//

//=== Vide la liste des PNJ ==================================================//
void GamePersos::Vide()
{ for (unsigned int i=0; i < ListePersos.size(); i++)
  {  delete ListePersos[i];
  }
  ListePersos.clear();
}
//----------------------------------------------------------------------------//

//=== Fait vivre tous les persos =============================================//
void GamePersos::Update()
{ Personnage* perso = NULL;
  for (unsigned int i=0; i < ListePersos.size(); i++)
  {  // Certaines actions ne doivent pas être faites pour le joueur humain
	 perso = ListePersos[i];
	 if (perso != NULL)
	 if ((perso->ModelePersoType != HERO1) || (CFG_DEMO_TOURNANTE))
	 {	
		perso->Fut2PresEtat();
		perso->Update();  // <=> Keyb2FutEtat()
		perso->peBouge();
	 }
  }

}
//----------------------------------------------------------------------------//

//=== Ajoute un personnage déjà créé à la liste ==============================//
void GamePersos::AddPerso(Personnage* perso)
{ ListePersos.push_back(perso);
}
//----------------------------------------------------------------------------//

//=== Supprime un personnage déjà créé à la liste ============================//
// Rmq : mais ne détruit pas son ptr (travail de la liste de GameObject)
void GamePersos::DelPerso(int id)
{	Personnage* perso = NULL;
	// [A MODIFIER]
	for (unsigned int i=0; i < ListePersos.size(); i++)
	{	perso = ListePersos[i];
		if ((perso!=NULL) && (perso->GetID() == id))
		{	ListePersos[i] = NULL;
			return;
		}
	}
}
//----------------------------------------------------------------------------//

//=== Renvoi rel personnage ==================================================//
Personnage* GamePersos::GetPersonnage(int id)
{	for (unsigned int i=0; i < ListePersos.size(); i++)
	{	if ((ListePersos[i]!=NULL) && (ListePersos[i]->GetID() == id))
		{ return ListePersos[i];	
		}
	}
	return NULL;
}
//----------------------------------------------------------------------------//

//=== Renvoi le 1er personnage trouvé dans ce cerlce n'étant pas celui ayant =//
//    le n°'noID'
Personnage* GamePersos::GetFirstPersoInCircle(double& centX, double &centY, double &rayon, int noID)
{	
	for (unsigned int i=0; i < ListePersos.size(); i++)
	{	Personnage *perso = ListePersos[i];
		// Un mort ne protège pas des coups le perso vivant qui se trouve à côté
		if ((perso!=NULL) &&(perso->GetID() != noID) && (perso->isAlive()))
		{	if (perso->isInsideCircle(centX, centY, rayon)) return perso;
		}
	}
	return NULL;
}
//----------------------------------------------------------------------------//