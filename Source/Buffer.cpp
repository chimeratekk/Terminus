// ************************************************************************************************
//
//	Copyright @ 2026 - ChimeraTekk (Syntactics)
//
//	File:		Buffer.cpp
//
//	Author:		A. Jones
//
//	Date:		27 Nov/2026
//
//	Brief:		
//
//	Notes:		
//
// ************************************************************************************************

// *** I N C L U D E S ****************************************************************************

#include "Buffer.hpp"


// ************************************************************************************************
// ***                                       CBuffer                                            ***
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
CBuffer::CBuffer(uint8_t* pu8Data, uint64_t u64DataLen)
{
	this->u64Bytes = 0;
	this->pu8Buffer = (uint8_t*)malloc(u64DataLen);
	this->u64Timestamp_us = GetUNIX_us();
	this->u64Sequence = 0;
	this->u64Offset = 0;
	this->u8Dir = BUFFER_DIR_RX;
	ZeroMemory(&this->tsRemote, sizeof(SOCKADDR_IN));
	this->pPrev = NULL;
	this->pNext = NULL;
	if (this->pu8Buffer)
	{
		memcpy(this->pu8Buffer, pu8Data, u64DataLen);
		this->u64Bytes = u64DataLen;
	}
}
// CBuffer()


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
CBuffer::~CBuffer()
{
	if (this->pu8Buffer)
	{
		free(this->pu8Buffer);
		this->pu8Buffer = NULL;
	}
}
// ~CBuffer()


// Buffer.cpp








