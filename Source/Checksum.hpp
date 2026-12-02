// ************************************************************************************************
//
//	Copyright (C) 2026 - Syntactics
//
//	File:		Checksum.hpp
//
//	Author:		A. Jones
//
//	Date:		1 December, 2026
//
//	Brief:		Checksums and CRCs over a run of bytes - the data menu's Checksum calculator
//
//	Notes:		Run in pieces: Checksum_Start(), Checksum_Add() as often as needed, Checksum_End().
//				CRCs are the Rocksoft model (width, poly, init, refin, refout, xorout) with the
//				catalogue's names; every one carries its check value (the CRC of "123456789"),
//				which Checksum_SelfTest() confirms.
//
// ************************************************************************************************

#pragma once

// *** I N C L U D E S ****************************************************************************

extern "C" {
	#include "Base.h"
};


// *** D E F I N E S ******************************************************************************

#define CK_SUM							0					// Kinds
#define CK_SUM_TWOS						1
#define CK_SUM_ONES						2
#define CK_XOR							3
#define CK_FLETCHER16					4
#define CK_FLETCHER32					5
#define CK_ADLER32						6
#define CK_INTERNET						7					// RFC 1071
#define CK_CRC							8

#define CK_GROUP_SIMPLE					0					// For the menu's sections
#define CK_GROUP_CRC8					1
#define CK_GROUP_CRC16					2
#define CK_GROUP_CRC32					3
#define CK_GROUP_CRC64					4


// *** T Y P E D E F S ****************************************************************************

typedef struct ChecksumAlg_t
{
	const char*				szName;
	uint8_t					u8Kind;								// CK_xxx
	uint8_t					u8Group;							// CK_GROUP_xxx
	uint8_t					u8Width;							// Bits in the result
	uint64_t				u64Poly;							// CRC: the polynomial (normal form)
	uint64_t				u64Init;
	BOOL					bRefIn;
	BOOL					bRefOut;
	uint64_t				u64XorOut;
	uint64_t				u64Check;							// Its result over "123456789"
} ChecksumAlg_t;

typedef struct ChecksumRun_t
{
	int32_t					s32Alg;
	uint64_t				u64A;								// The running value(s)
	uint64_t				u64B;
	uint64_t				u64Count;
	BOOL					bOdd;								// Internet / Fletcher-32: a byte waiting for its pair
	uint8_t					u8Odd;
} ChecksumRun_t;


// *** P R O T O T Y P E S ************************************************************************

extern const ChecksumAlg_t	tsChecksums[];
extern const int32_t		s32Checksums;

extern void					Checksum_Start(ChecksumRun_t* pRun, int32_t s32Alg);
extern void					Checksum_Add(ChecksumRun_t* pRun, const uint8_t* pu8, size_t stLen);
extern uint64_t				Checksum_End(ChecksumRun_t* pRun);
extern uint64_t				Checksum_Of(int32_t s32Alg, const uint8_t* pu8, size_t stLen);
extern char*				Checksum_Format(char* szDest, size_t stDest, int32_t s32Alg, uint64_t u64Value);	// "0x4B37"
extern int32_t				Checksum_SelfTest(char* szFirstBad, size_t stBad);								// How many fail their check value

// Checksum.hpp
