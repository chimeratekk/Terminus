// ************************************************************************************************
//
//	Copyright (C) 2021 - Syntactics
//
//	File:		Token.cpp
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

// *** I N C L U D E S ****************************************************************************

//#include <Windows.h>

extern "C" {
	#include "Base.h"
	#include "Strings.h"
	#include "Utils.h"
};

#include "Token.hpp"


// *** S T A T I C S ******************************************************************************

CToken*	CToken::pTokens[26] = { NULL };


// ************************************************************************************************
// ***                                         CToken                                           ***
// ************************************************************************************************

// ************************************************************************************************
//
//	Function:	Constructor
//
//	Usage:		
//
//	Params:
//
//	Returns:
//
//	Notes:
//
// ************************************************************************************************
//
CToken::CToken(char* szToken, char* szValue)
{
	this->szToken = StringMalloc(szToken);
	this->szValue = StringMalloc(szValue);
	this->pNext = NULL;
}
// CToken()


// ************************************************************************************************
//
//	Function:	Destructor
//
//	Usage:		
//
//	Params:
//
//	Returns:
//
//	Notes:
//
// ************************************************************************************************
//
CToken::~CToken()
{
	this->szToken = StringFree(szToken);
	this->szValue = StringFree(szValue);
}
// ~CToken()


// ************************************************************************************************
//
//	Function:	Clear
//
//	Usage:		
//
//	Params:
//
//	Returns:
//
//	Notes:
//
// ************************************************************************************************
//
void CToken::Clear(void)
{
	CToken*		pT;
	uint32_t	n;

	for (n = 0; n < 26; ++n)
	{
		while (pTokens[n])
		{
			pT = pTokens[n];
			pTokens[n] = pTokens[n]->pNext;
			delete(pT);
		}
	}
}
// Clear()


// ************************************************************************************************
//
//	Function:	Add
//
//	Usage:		
//
//	Params:
//
//	Returns:
//
//	Notes:
//
// ************************************************************************************************
//
BOOL CToken::Add(CToken* pNew)
{
	uint8_t	u8Index = (char)pNew->szToken[0];
	CToken* pT;

	if ((u8Index < 'A') || (u8Index > 'Z'))
		return FALSE;

	u8Index -= 'A';

	if (pTokens[u8Index] == NULL)
	{
		pTokens[u8Index] = pNew;
	}
	else // Link at End to preserve Bit weight
	{
		pT = pTokens[u8Index];
		while (pT->pNext)
			pT = pT->pNext;
		pT->pNext = pNew;
	}

	return TRUE;
}
// Add()


// ************************************************************************************************
//
//	Function:	Find
//
//	Usage:		
//
//	Params:
//
//	Returns:
//
//	Notes:
//
// ************************************************************************************************
//
CToken* CToken::Find(char* szToken)
{
	CToken*		pToken = NULL;
	CToken*		pT = NULL;
	uint8_t		u8Index = (char)szToken[0];

	if ((u8Index < 'A') || (u8Index > 'Z'))
		return NULL;

	u8Index -= 'A';

	pT = pTokens[u8Index];
	while (pT)
	{
		if (StringEquals(pT->szToken, szToken))
		{
			pToken = pT;
			pT = NULL;
		}
		else
		{
			pT = pT->pNext;
		}
	}

	return pToken;
}
// Find()

// Token.cpp