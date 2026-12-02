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
};

#include "Port.hpp"


// *** D E F I N E S ******************************************************************************

#define SESSION_FLAG_OPEN					0x00000001UL	// Session is Open


// ************************************************************************************************
// ***                                       CSession                                           ***
// ************************************************************************************************

class CSession
{
public:		// Public Virtual Functions

	static CSession*	pSessions;

						CSession();
	virtual			   ~CSession();

public:		// Public Functions

	BOOL				Open(void);
	BOOL				Close(void);

public:		// Public Variables

	uint32_t			u32Flags;							// Session Flags
	CPort*				pPort;
	char				szConnection[64];					// The Connection it was opened from ("" - none)

	CSession*			pNext;
};
// class CSession

// Session.hpp

