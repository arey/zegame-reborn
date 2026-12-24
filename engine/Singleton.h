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
	static S* ms_Singleton;			// Ptr sur l'unique instance de la classe singleton
	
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
template <typename S> S* Singleton <S>::ms_Singleton = NULL;

//---------------------------------------------------------------------- Methodes 

//=== Constructeur par defaut =================================================//
template <typename S> Singleton <S>::Singleton()
{	// La classe derivee de Singleton peut deriver d'autres classes (heritage multiple) :
	// static_cast corrige alors l'ecart entre le this de Singleton<S> et celui de S
	ms_Singleton = static_cast<S*>(this);
}
//-----------------------------------------------------------------------------//

//=== Destructeur =============================================================//
template <typename S> Singleton <S>::~Singleton()
{	ms_Singleton = NULL;
}
//-----------------------------------------------------------------------------//

//=== Recupere une reference sur le singleton =================================//
template <typename S> S& Singleton<S>::getSingleton()
{	return *ms_Singleton;
}
//-----------------------------------------------------------------------------//

//=== Recupere un pointeur sur le singleton ===================================//
template <typename S> S* Singleton<S>::getSingletonPtr()
{	return ms_Singleton;
}
//-----------------------------------------------------------------------------//


//------------------------------------------------------------- Fonctions annexes


#endif	// SingletonH

