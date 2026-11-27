// ************************************************************************************************
//
//	Copyright (C) 2021 - Syntactics
//
//	File:		ItemGroup.h
//
//	Author:		A. Jones
//
//	Date:		Dec 6/2032
//
//	Brief:		
//
//	Notes:		Group of DataItems
//
// ************************************************************************************************

#if !defined(_ITEM_GROUP_H__INCLUDED)
#define _ITEM_GROUP_H__INCLUDED

// *** I N C L U D E S ****************************************************************************

#include "Base.h"
#include "String.h"
#include "DataItem.h"

// *** D E F I N E S ******************************************************************************

#define OPTION_NONE			0x0000		// ---
#define OPTION_CAMEL		0x0001		// Use Camel Case (+camel)
#define OPTION_MASK			0x0002		// Use Masking to drop front of Token
#define OPTION_INVALID		0x0004		// Convert _NONE, _INVALID, etc to ---


// ************************************************************************************************
// ***                                     CItemGroup                                           ***
// ************************************************************************************************

class CItemGroup			// Group of DataItemDEF's
{
public:

	static CItemGroup*		pAll;
	static BOOL				ParseGroup(char* szExpression, char* szGroupName, char* szGroupMask, uint16_t* pu16Options);
	static CItemGroup*		Find(char* szGroupName);

public:

	// Public Functions

							CItemGroup(char* szExpression, char* szGroupName, char* szGroupMask, uint16_t u16Options);
	virtual					~CItemGroup();
	DataItemDEF*			AddItem(char* szValue, char* szToken);
	
public:

	// Public Members

	char*					szExpression;
	char*					szGroupName;
	char*					szGroupMask;
	uint16_t				u16Options;
	DataItemDEF*			pDataItems;
	CItemGroup*				pNext;
};
// class CItemGroup()

#endif // _ITEM_GROUP_H__INCLUDED

// ItemGroup.h
