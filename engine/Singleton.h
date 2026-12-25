////////////////////////////////////////////////////////////////////////////////
//  Unité "Singleton.h" : interface et implementation de la classe generique  //
//						  Singleton (template)								  //
//                                                                            //
//	Description : Patron dont on peut faire deriver chaque classe singleton	  //
//				  devant etre un Singleton.									  //
//                                                                            //
//																			  //
//  Copyright (C) 2000 Antoine Rey    antoine.rey@insa-lyon.fr                //
//                                    elric@ifrance.com		                  //
//																			  //
//	Ref : cette classe a ete reconcue a partir de l'article de Scott Bilas	  //
//		  present dans "Game Programming Gems" (chapitre 1.3)				  //
//																			  //
//  Version      : 1.00														  //
//  Creation     : 03/09/2000 		                                          //
//  Last upgrade : <none>                                                     //
////////////////////////////////////////////////////////////////////////////////

#ifndef SingletonH
#define SingletonH

//---------------------------------------------------------------------- Include
#include <cstddef>		// NULL

//----------------------------------------------------------------- Define & enum

////////////////////////////////////////////////////////////////////////////////
// Classe SINGLETON															  //
template <typename S>
class Singleton
{ // --------------------------------------------------------- Attributs priivés
  protected:
	static Singleton* ms_Singleton;	// Ptr sur l'unique instance de la classe singleton
	
	// -------------------------------------------------------- Méthodes publiques
  public:
  	//--- Constructeurs & Destructeurs ---
	Singleton();					// Constructeur par defaut
	virtual ~Singleton();			// Destructeur
	
	//--- Accesseurs sur le singleton ---
	static S& getSingleton();		// Recupere une reference sur le singleton
	static S* getSingletonPtr();	// Recupere un pointeur sur le singleton
};
//======================= Fin de la classe SINGLETON ==========================//


//--------------------------------------------------------------------- Variables 
template <typename S> Singleton<S>* Singleton <S>::ms_Singleton = NULL;

//---------------------------------------------------------------------- Methodes 

//=== Constructeur par defaut =================================================//
template <typename S> Singleton <S>::Singleton()
{	// S n'est pas encore construite ici : la conversion vers S* se fait a la lecture.
	// static_cast corrige l'ecart entre Singleton<S> et S en cas d'heritage multiple
	ms_Singleton = this;
}
//-----------------------------------------------------------------------------//

//=== Destructeur =============================================================//
template <typename S> Singleton <S>::~Singleton()
{	ms_Singleton = NULL;
}
//-----------------------------------------------------------------------------//

//=== Recupere une reference sur le singleton =================================//
template <typename S> S& Singleton<S>::getSingleton()
{	return *static_cast<S*>(ms_Singleton);
}
//-----------------------------------------------------------------------------//

//=== Recupere un pointeur sur le singleton ===================================//
template <typename S> S* Singleton<S>::getSingletonPtr()
{	return static_cast<S*>(ms_Singleton);
}
//-----------------------------------------------------------------------------//


//------------------------------------------------------------- Fonctions annexes


#endif	// SingletonH

