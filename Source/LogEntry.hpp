// ************************************************************************************************
//
//	Copyright:  ChimeraTekk (Syntactics) @ 2026
//
//	File:		LogEntry.h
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


// ************************************************************************************************
// ***                                      CLogEntry                                           ***
// ************************************************************************************************

class CLogEntry
{
public:

	static CLogEntry*		pAll;

public:

							CLogEntry(uint64_t u64Timestamp_us, uint8_t u8Flags, char* szMsg);
	virtual				   ~CLogEntry();

public:

	uint64_t				u64Timestamp_us;			// UTC Time of Event in microseconds
	uint8_t					u8Flags;					// Severity
	char*					szMsg;						// Name of Module "GPS"
	CLogEntry*				pNext;
};
// class CLogEntry

// LogEntry.hpp

