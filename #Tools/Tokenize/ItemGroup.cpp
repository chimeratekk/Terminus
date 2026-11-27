// ************************************************************************************************
//
//	Copyright (C) 2021 - Syntactics
//
//	File:		ItemGroup.cpp
//
//	Author:		A. Jones
//
//	Date:		Dec 6/2021
//
//	Brief:		
//
//	Notes:		CToken class for Lexicon
//
// ************************************************************************************************

// *** I N C L U D E S ****************************************************************************

//#include <Windows.h>

#include "ItemGroup.hpp"

extern "C" {
	#include "Strings.h"
	#include "DataItem.h"
	#include "TRACE.h"
};


// *** S T A T I C S ******************************************************************************

CItemGroup* CItemGroup::pAll = NULL;


// ************************************************************************************************
// ***                                       CItemGroup                                         ***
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
CItemGroup::CItemGroup(char* szExpression, char* szGroupName, char* szGroupMask, uint16_t u16Options)
{
	this->szExpression = NULL;
	this->szGroupName = NULL;
	this->szGroupMask = NULL;
	this->pDataItems = NULL;
	this->pNext = NULL;

	if ((szExpression == NULL) || (szGroupName == NULL) || (szGroupMask == NULL))
		return;

	this->szExpression = StringMalloc(szExpression);
	this->szGroupName = StringMalloc(szGroupName);
	this->szGroupMask = StringMalloc(szGroupMask);
	this->u16Options = u16Options;

	// Link In
	//
	if (CItemGroup::pAll)
		this->pNext = CItemGroup::pAll;
	CItemGroup::pAll = this;
}
// CItemGroup()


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
CItemGroup::~CItemGroup()
{
	this->szExpression = StringFree(this->szExpression);
	this->szGroupName = StringFree(this->szGroupName);
	this->szGroupMask = StringFree(this->szGroupMask);
}
// ~ItemGroup()


// ************************************************************************************************
//
//	Function:	ParseGroup
//
//	Usage:		
//
//	Params:
//
//	Returns:
//
//	Notes:		<Tokenize Bitmap_Behave Bitmap_Mask>
//				<Tokenize Bitmap_Behave>"
 //				<Tokenize Bitmap_Behave >"
 //				<Tokenize Bitmap_Behave -masking>"
//
// ************************************************************************************************
//
BOOL CItemGroup::ParseGroup(char* szExpression, char* szGroupName, char* szGroupMask, uint16_t* pu16Options)
{
	char*	pS;
	char	szTokenize[MAX_PATH];
	char	szTemp[MAX_PATH];

	if ((szExpression == NULL) || (szGroupName == NULL) || (szGroupMask == NULL) || (pu16Options == NULL))
		return FALSE;

	szGroupName[0] = 0;
	szGroupMask[0] = 0;
	*pu16Options = OPTION_TO_CAMEL | OPTION_DROP_MASK | OPTION_TO_DASH | OPTION_DROP_INVALID;

	// Parse Expression "// <Tokenize/tBitmap_Behave [Bitmap_Mask] [Options]>"
	//
	StringCopy(szTemp, szExpression);
	StringPrep(szTemp);

	// <Tokenize ....>
	//
	pS = szTemp;
	if (*pS == '/')
		pS = StringNextDelimited(NULL, pS, ' ');
	pS = StringNextDelimited(szTokenize, pS, '>');

	// Parts
	//
	pS = StringNextDelimited(NULL, szTokenize, ' ');				// "<Tokenize" (Throw away)
	while (*pS)
	{
		pS = StringNextDelimited(szTemp, pS, ' ');
		if ((szTemp[0] == '+') || (szTemp[0] == '-'))
		{
			if (StringEquals(szTemp, "-camel") || StringEquals(szTemp, "-case"))
				*pu16Options = *pu16Options & ~OPTION_TO_CAMEL;
			if (StringEquals(szTemp, "+camel") || StringEquals(szTemp, "+case"))
				*pu16Options = *pu16Options | OPTION_TO_CAMEL;

			if (StringEquals(szTemp, "-masking") || StringEquals(szTemp, "-mask"))
				*pu16Options = *pu16Options & ~OPTION_DROP_MASK;
			if (StringEquals(szTemp, "+masking") || StringEquals(szTemp, "+mask"))
				*pu16Options = *pu16Options | OPTION_DROP_MASK;

			if (StringEquals(szTemp, "-dash"))
				*pu16Options = *pu16Options & ~OPTION_TO_DASH;
			if (StringEquals(szTemp, "+dash"))
				*pu16Options = *pu16Options | OPTION_TO_DASH;

			if (StringEquals(szTemp, "-invalid"))
				*pu16Options = *pu16Options & ~OPTION_DROP_INVALID;
			if (StringEquals(szTemp, "+invalid"))
				*pu16Options = *pu16Options | OPTION_DROP_INVALID;
		}
		else if ((szGroupName[0] == 0) && (szTemp[0] != '+') && (szTemp[0] != '-'))
		{
			StringCopy(szGroupName, szTemp);
		}
		else if ((szGroupMask[0] == 0) && (szTemp[0] != '+') && (szTemp[0] != '-'))
		{
			StringCopy(szGroupMask, szTemp);
		}		
	}

	if (szGroupMask[0] == 0)
		StringCopy(szGroupMask, szGroupName);

	return TRUE;
}
// ParseGroup()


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
CItemGroup* CItemGroup::Find(char* szGroupName)
{
	CItemGroup* pGroup = CItemGroup::pAll;
	while (pGroup && !StringEquals(pGroup->szGroupName, szGroupName))
		pGroup = pGroup->pNext;

	return pGroup;
}
// Find()


// ************************************************************************************************
//
//	Function:	AddItem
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
DataItem_t* CItemGroup::AddItem(char* szValue, char* szToken)
{
	DataItem_t*		pDataItem = NULL;
	DataItem_t*		pD = NULL;
	uint16_t		u16Len;
	char			szText[MAX_PATH];
	char*			pS;

	// Allocate
	//
	pDataItem = (DataItem_t*)MallocMem(sizeof(DataItem_t), TRUE);
	if (pDataItem == NULL)
		return NULL;

	// Remove the Common Mask Name from front of Token (This may leave a leading _ in Text)
	//
	if (this->u16Options & OPTION_DROP_MASK)
	{
		u16Len = StringLengthU16(this->szGroupMask);
		pS = &szToken[u16Len];
		if (*pS == ASCII_UNDER_BAR)
			++pS;
		StringCopy(szText, pS);
	}
	else
	{
		StringCopy(szText, szToken);
	}

	if (StringEquals(szText, ""))
		TRACE(".");

	// Convert Whitespace in Text to '_'
	//
	pS = szText;
	while (*pS)
	{
		if (*pS == ASCII_SPACE)
			*pS = ASCII_UNDER_BAR;
		++pS;
	}

	// Replace Standard Text Values
	//
	if (this->u16Options & OPTION_DROP_INVALID)
	{
		if (StringEquals(szText, "Invalid")
			|| StringEquals(szText, "_Invalid")
			|| StringEquals(szText, "_NA")
			|| StringEquals(szText, "NA")
			|| StringContains(szText, "_TBD")
			|| StringEquals(szText, "TBD")
			|| StringContains(szText, "_NONE")
			|| StringContains(szText, "NONE")
			|| StringContains(szText, "_RESERVED")
			|| StringContains(szText, "RESERVED")
			|| StringContains(szText, "_UNKNOWN")
			|| StringContains(szText, "UNKNOWN"))
			StringCopy(szText, "---");
	}

	// Apply CamelCase
	//
	if (this->u16Options & OPTION_TO_CAMEL)
		StringCamelCase(szText);

	// Apply Change '_' to '-'
	//
	if (this->u16Options & OPTION_TO_DASH)
		StringSwapChar(szText, '-', '_');

	pDataItem->szValue = StringMalloc(szValue);
	pDataItem->szToken = StringMalloc(szToken);
	pDataItem->szText = StringMalloc(szText);
	pDataItem->u64Value = StringParseU64(szToken);
	pDataItem->dValue = StringParseDouble(szValue);

	// Link	(At End)
	//
	if (pDataItems)
	{
		pD = pDataItems;
		while (pD->pNext)
			pD = pD->pNext;
		pD->pNext = pDataItem;
	}
	else
	{
		pDataItems = pDataItem;
	}
	
	return pDataItem;
}
// AddItem()

// ItemGroup.cpp
