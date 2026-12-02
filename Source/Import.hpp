// ************************************************************************************************
//
//	Copyright (C) 2026 - Syntactics
//
//	File:		Import.hpp
//
//	Author:		A. Jones
//
//	Date:		1 December, 2026
//
//	Brief:		Reading a data file into a Port's capture - binary, hex text / hex dumps, Intel HEX,
//				C arrays, CSV and Base64
//
// ************************************************************************************************

#pragma once

// *** I N C L U D E S ****************************************************************************

extern "C" {
	#include "Base.h"
};

class CPort;


// *** D E F I N E S ******************************************************************************

#define IMPORT_AUTO						0					// By the extension, then by what's in it
#define IMPORT_BINARY					1					// The bytes as they are
#define IMPORT_HEX						2					// "48 45 4C", "0x48,0x45", hexdump -C, xxd ...
#define IMPORT_IHEX						3					// Intel HEX (:LLAAAATT..CC) - the data records
#define IMPORT_C						4					// A C array: { 0x48, 0x45, 76, 'L' }
#define IMPORT_CSV						5					// One byte a field (0x48, 72, or a field of hex pairs), a row a block
#define IMPORT_BASE64					6
#define IMPORT_FORMATS					7

#define IMPORT_MAX_FILE					(64 * 1024 * 1024)	// Biggest file read
#define IMPORT_BINARY_BLOCK				1024				// Binary / Base64 bytes per CBuffer


// *** P R O T O T Y P E S ************************************************************************

// Reads szSpec into pPort's capture (CPort::Inject), as u8Format (IMPORT_AUTO - works it out).
// Text formats make a CBuffer per line / row / record, binary ones IMPORT_BINARY_BLOCK at a time,
// all stamped with the file's time.
//
//	Returns:	The bytes read in (0 - none: szProblem says why); *pu8Used = the format used
//
extern uint64_t			Import_File(const char* szSpec, uint8_t u8Format, CPort* pPort, uint8_t* pu8Used, char* szProblem, size_t stProblem);
extern const char*		Import_FormatName(uint8_t u8Format);

// Import.hpp
