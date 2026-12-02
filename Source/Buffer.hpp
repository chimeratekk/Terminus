// ************************************************************************************************
//
//	Copyright:  ChimeraTekk (Syntactics) @ 2026
//
//	File:		Buffer.h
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

#pragma once

// *** I N C L U D E S ****************************************************************************

extern "C" {
	#include "Base.h"
};


// *** M A C R O S ********************************************************************************


// ************************************************************************************************
// ***                                       CBuffer                                            ***
// ************************************************************************************************

#define BUFFER_DIR_RX					0					// Received
#define BUFFER_DIR_TX					1					// Sent (captured with the Port's bCaptureTx)

class CBuffer
{
public:		// Public Virtual Functions

						CBuffer(uint8_t* pu8Data, uint64_t u64DataLen);
	virtual			   ~CBuffer();

public:

	uint8_t*			pu8Buffer;							// The buffer
	uint64_t			u64Bytes;							// How many bytes are in the buffer	
	uint64_t			u64Timestamp_us;					// UNIX Time in us when the buffer was created
	uint64_t			u64Sequence;						// 0, 1, 2 ... in the order they arrived on the Port
	uint64_t			u64Offset;							// Where its first byte sits in everything the Port has received
	SOCKADDR_IN			tsRemote;							// Remote IP Address
	uint8_t				u8Dir;								// BUFFER_DIR_RX / BUFFER_DIR_TX (TX is captured when the Port's bCaptureTx is on)
	CBuffer*			pPrev;
	CBuffer*			pNext;
};
// class CBuffer

// Buffer.hpp

