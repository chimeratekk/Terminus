// ************************************************************************************************
//
//	Copyright (C) 2021 - Syntactics
//
//	File:		Token.h
//
//	Author:		A. Jones
//
//	Date:		3 July/2018
//
//	Brief:		
//
//	Notes:		CToken class for Lexicon
//
// ************************************************************************************************

#if !defined(_TOKEN_H__INCLUDED)
#define _TOKEN_H__INCLUDED

// *** I N C L U D E S ****************************************************************************

extern "C" {
	#include "Base.h"	
};


// ************************************************************************************************
// ***                                         CToken                                           ***
// ************************************************************************************************

class CToken
{
public:

	static CToken*		pTokens[26];			// Tokens can only start with a Capital Alpha

public:

	static void			Clear(void);
	static BOOL			Add(CToken* pNew);
	static CToken*		Find(char* szToken);

public:

	// Public Functions

						CToken(char* szToken, char* szValue);
	virtual			   ~CToken();

public:

	// Public Members

	char*				szToken;
	char*				szValue;
	CToken*				pNext;
};

#endif // _TOKEN_H__INCLUDED

// Token.h
