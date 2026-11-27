// ************************************************************************************************
//
//	Copyright:  ChimeraTekk (Syntactics) @ 2023
//
//	File:		Session.h
//
//	Author:		A. Jones
//
//	Date:		13 Sep/2023
//
//	Brief:		
//
//	Notes:		
//
// ************************************************************************************************

#pragma once

// *** I N C L U D E S ****************************************************************************

extern "C" {
	#include "Base.h"
	#include "Port.h"
};


// *** M A C R O S ********************************************************************************


// ************************************************************************************************
// ***                                       CPanel                                             ***
// ************************************************************************************************

class CSession
{
public:		// Public Virtual Functions

						CSession();
	virtual			   ~CSession();

public:		// Public Functions

	BOOL				Open(void);
	BOOL				Close(void);

public:		// Public Variables

	Port_t*				pPort;

};
// class CSession

// Session.hpp

