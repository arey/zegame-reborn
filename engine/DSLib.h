////////////////////////////////////////////////////////////////////////////////
//  Unité  "DSLib.h"  : Librarie regroupant diverses fonctions de gestion	  //
//								sonore et musicale sous DirectSound.		  //				
//                                                                            //  
//  Copyright (C) 1998 Antoine Rey    antoine.rey@insa-lyon.fr                //
//                                    elric@i-france.com                      //
//					                                                          //
//  Version      : beta 0.01                                                  //
//  Creation     : 10/04/1999                                                 //
//  Last upgrade : 10/04/1999                                                 //
////////////////////////////////////////////////////////////////////////////////

#ifndef DSLibH
#define DSLibH

// --------------------------------------------------------------------- Include
#include "win32_compat.h"	// HWND
#include <memory>
#include <string>
#include <vector>			// librairie STL de gestion de tableaux dynamiques

// ----------------------------------------------------------------------- Class
// Objets miniaudio qui remplacent ceux de DirectSound : voir platform/sdl3/DSLib.cpp
namespace zg::audio {
struct Engine;				// Sortie audio et fichiers sonores déjà lus
struct Voice;				// Un fichier en cours de lecture
}


// TDIRECTSOUND ////////////////////////////////////////////////////////////////
// Classe initialisation l'environnement sonore								  //
class TDirectSound  
{
  // ------------------------------------------------------------------ Méthodes
  public:
	// Constructeurs & Destructeurs
	TDirectSound();
	virtual ~TDirectSound();

	bool InitDSound(HWND hWnd);					// Initialise tout
	void SetPause(bool p = true);				// Fait une ch'tite pause
	bool IsPaused();							// Vrai si l'on est en pause

  // ----------------------------------------------------------------- Attributs
  public:
	std::shared_ptr<zg::audio::Engine>	pEngine;	// Partagé avec les sons ouverts
	bool					bPause;				// Indique si l'on doit jouer la zik
};

// Seul objet DirectSound du jeu
extern TDirectSound	*DSGame;

// TDSSOUNDFILE ////////////////////////////////////////////////////////////////
//	Classe s'occupant de jouer des fichiers sonores .wav ou .mp3		 	  //
class TDSSoundFile
{ protected:
	std::unique_ptr<zg::audio::Voice>	pVoice;			// Lecture du fichier ouvert

	std::string					soundName;				// Nom du fichier .wav ou .mp3
	std::string					soundPathName;			// Chemin du fichier .wav ou .mp3
	bool						bPlaying;				// Vrai si notre fichier est entrain d'être joué ou non
	bool						bPaused;				// Vrai quand le son est en pause
	int							iVolume;				// En 100ièmes de dB, de -10000 à 0
	int							iPan;					// En 100ièmes de dB, de -10000 à 10000

	int							iEndSoundSynchro;		// indique si l'on doit prévenir par mutex quand le son est fini

  // ----------------------------------------------------------------- Attributs	
  public:
	TDSSoundFile();								// Constructeur par défaut
	virtual ~TDSSoundFile();					// Destructeur

	virtual bool Open(char* soundPathName,  char* name = NULL);	// Ouvre un fichier sonore et se prépare à le lire
	virtual void SetPause(bool pause = true);	// Fait une p'tite pause	
	virtual void Play();						// Joue le .wav
	
	void DSWinMain();							// Méthode à inclure dans WinMain afin de gérer les messages
	bool isPlaying();							// Vrai si l'on est en-train de jouer le .wav
	void Beginning();							// Revient au début de la musique
	bool setVolume(int volume);					// Regle le volume du son : volume est exprime en 100iemes de decibels (0=son original et -10000=silence)
	bool increaseVolume(int dtVol);				// Augmente ou diminue le volume courant de dtVol/100 de dB
	int	getVolume();							// Renvoie le volume sonore courant (65535 si aucun son n'est ouvert)
	bool setPan(int pan);						// Volume relatif entre l'enceinte gauche et droite (-100dB a +100dB)
	int getPan();								// Renvoie le volume relatif entre les 2 enceintes

	//--- inline functions ---
	inline bool isPaused() { return bPaused; }	// Renvoie vrai quand le son est en pause
	inline void setEndSoundSynchro(int mutex) { iEndSoundSynchro = mutex; }
  
  protected:
	void stop();								// Arrete de jouer ce son

};



// TDSMUZIKLIB ////////////////////////////////////////////////////////////////
//	Librairie des musiques & des bruitages du jeu                           // 
class TDSMuzikLib
{	std::vector<TDSSoundFile*> vSoundMuzik;	// Liste des musiques du jeu
	int	iCurrentMuzik;						// Index de la musique jouée actuellement
	bool bMusikGame;						// Faut-il jouer la musique
	int	iMusikVolume;						// Volume des musiques (en 100ièmes de dB)

  public:
	TDSMuzikLib(bool musik=true);			// Constructeur par défaut
	virtual ~TDSMuzikLib();					// Destructeur

	void MuzikManage();						// Enchaîne les musiques
	void SetPause(bool pause = true);		// Stoppe toutes les musiques
	void setVolume(double percent);			// Volume des musiques, de 0 (muet) à 100
	static TDSSoundFile* AllocateSoundFile(char* filename); // Renvoi une instance d'un fichier sonore suivant son extension

	inline int getCurrentMuzik() { return iCurrentMuzik; }	// -1 avant la 1ère musique
	inline int getNbMuzik() { return (int) vSoundMuzik.size(); }
};
////////////////////////////// Fin de TDSMUZIKLIB ////////////////////////////

// Seul instance du jeu de la classe TDSMuzikLib
extern TDSMuzikLib *DSMuzikLib;


// --------------------------------------------------------- Fonctions externes
void InitGame_DirectSound(HWND hWnd);	// Initialize tout ce qui se rapporte au son
void CloseGame_DirectSound();			// Initialize tout ce qui se rapporte au son

#endif
