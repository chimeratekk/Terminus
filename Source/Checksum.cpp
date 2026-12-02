// ************************************************************************************************
//
//	Copyright (C) 2026 - Syntactics
//
//	File:		Checksum.cpp
//
//	Author:		A. Jones
//
//	Date:		1 December, 2026
//
//	Brief:		Checksums and CRCs (see Checksum.hpp)
//
//	Notes:		Rival's CRC tables (_Kernel\CRC.c) do the CRCs they fit:
//
//					crc8tab		- poly 0x07, MSB first			(CRC-8, CRC-8/ITU, CRC-8/ROHC is reflected - not this)
//					crc16tab	- poly 0x1021, MSB first		(XMODEM, CCITT-FALSE, AUG-CCITT, GENIBUS ...)
//					crc32tab	- poly 0x04C11DB7, reflected	(CRC-32, JAMCRC)
//
//				The rest (reflected CRC-16s like MODBUS / KERMIT / X-25, CRC-32C, BZIP2, the CRC-8s
//				on other polys, CRC-64) go through a bit-at-a-time Rocksoft engine here - Rival has
//				no tables for them.
//
// ************************************************************************************************


// *** I N C L U D E S ****************************************************************************

#include "Project.hpp"
#include "Checksum.hpp"

extern "C" {
	#include "CRC.h"
};


// *** T H E   A L G O R I T H M S ****************************************************************
//
//	Name, kind, group, width, poly, init, refin, refout, xorout, check ("123456789")
//
const ChecksumAlg_t tsChecksums[] = {
	{ "SUM-8",					CK_SUM,			CK_GROUP_SIMPLE,  8, 0, 0, FALSE, FALSE, 0, 0xDD },
	{ "SUM-8 two's comp (LRC)",	CK_SUM_TWOS,	CK_GROUP_SIMPLE,  8, 0, 0, FALSE, FALSE, 0, 0x23 },
	{ "SUM-8 ones' comp",		CK_SUM_ONES,	CK_GROUP_SIMPLE,  8, 0, 0, FALSE, FALSE, 0, 0x22 },
	{ "XOR-8 (NMEA)",			CK_XOR,			CK_GROUP_SIMPLE,  8, 0, 0, FALSE, FALSE, 0, 0x31 },
	{ "SUM-16",					CK_SUM,			CK_GROUP_SIMPLE, 16, 0, 0, FALSE, FALSE, 0, 0x01DD },
	{ "SUM-32",					CK_SUM,			CK_GROUP_SIMPLE, 32, 0, 0, FALSE, FALSE, 0, 0x000001DD },
	{ "Fletcher-16",			CK_FLETCHER16,	CK_GROUP_SIMPLE, 16, 0, 0, FALSE, FALSE, 0, 0x1EDE },
	{ "Fletcher-32",			CK_FLETCHER32,	CK_GROUP_SIMPLE, 32, 0, 0, FALSE, FALSE, 0, 0xDF09D509 },
	{ "Adler-32",				CK_ADLER32,		CK_GROUP_SIMPLE, 32, 0, 0, FALSE, FALSE, 0, 0x091E01DE },
	{ "Internet (RFC 1071)",	CK_INTERNET,	CK_GROUP_SIMPLE, 16, 0, 0, FALSE, FALSE, 0, 0xF62A },

	{ "CRC-8 (SMBUS)",			CK_CRC, CK_GROUP_CRC8,  8, 0x07, 0x00, FALSE, FALSE, 0x00, 0xF4 },
	{ "CRC-8/ITU",				CK_CRC, CK_GROUP_CRC8,  8, 0x07, 0x00, FALSE, FALSE, 0x55, 0xA1 },
	{ "CRC-8/MAXIM (1-Wire)",	CK_CRC, CK_GROUP_CRC8,  8, 0x31, 0x00, TRUE,  TRUE,  0x00, 0xA1 },
	{ "CRC-8/AUTOSAR",			CK_CRC, CK_GROUP_CRC8,  8, 0x2F, 0xFF, FALSE, FALSE, 0xFF, 0xDF },
	{ "CRC-8/SAE-J1850",		CK_CRC, CK_GROUP_CRC8,  8, 0x1D, 0xFF, FALSE, FALSE, 0xFF, 0x4B },
	{ "CRC-8/CDMA2000",			CK_CRC, CK_GROUP_CRC8,  8, 0x9B, 0xFF, FALSE, FALSE, 0x00, 0xDA },
	{ "CRC-8/DVB-S2",			CK_CRC, CK_GROUP_CRC8,  8, 0xD5, 0x00, FALSE, FALSE, 0x00, 0xBC },

	{ "CRC-16/MODBUS",			CK_CRC, CK_GROUP_CRC16, 16, 0x8005, 0xFFFF, TRUE,  TRUE,  0x0000, 0x4B37 },
	{ "CRC-16/ARC (IBM)",		CK_CRC, CK_GROUP_CRC16, 16, 0x8005, 0x0000, TRUE,  TRUE,  0x0000, 0xBB3D },
	{ "CRC-16/USB",				CK_CRC, CK_GROUP_CRC16, 16, 0x8005, 0xFFFF, TRUE,  TRUE,  0xFFFF, 0xB4C8 },
	{ "CRC-16/MAXIM",			CK_CRC, CK_GROUP_CRC16, 16, 0x8005, 0x0000, TRUE,  TRUE,  0xFFFF, 0x44C2 },
	{ "CRC-16/BUYPASS (UMTS)",	CK_CRC, CK_GROUP_CRC16, 16, 0x8005, 0x0000, FALSE, FALSE, 0x0000, 0xFEE8 },
	{ "CRC-16/CCITT-FALSE",		CK_CRC, CK_GROUP_CRC16, 16, 0x1021, 0xFFFF, FALSE, FALSE, 0x0000, 0x29B1 },
	{ "CRC-16/XMODEM",			CK_CRC, CK_GROUP_CRC16, 16, 0x1021, 0x0000, FALSE, FALSE, 0x0000, 0x31C3 },
	{ "CRC-16/AUG-CCITT",		CK_CRC, CK_GROUP_CRC16, 16, 0x1021, 0x1D0F, FALSE, FALSE, 0x0000, 0xE5CC },
	{ "CRC-16/GENIBUS",			CK_CRC, CK_GROUP_CRC16, 16, 0x1021, 0xFFFF, FALSE, FALSE, 0xFFFF, 0xD64E },
	{ "CRC-16/KERMIT (CCITT)",	CK_CRC, CK_GROUP_CRC16, 16, 0x1021, 0x0000, TRUE,  TRUE,  0x0000, 0x2189 },
	{ "CRC-16/X-25 (HDLC)",		CK_CRC, CK_GROUP_CRC16, 16, 0x1021, 0xFFFF, TRUE,  TRUE,  0xFFFF, 0x906E },
	{ "CRC-16/MCRF4XX",			CK_CRC, CK_GROUP_CRC16, 16, 0x1021, 0xFFFF, TRUE,  TRUE,  0x0000, 0x6F91 },
	{ "CRC-16/DNP",				CK_CRC, CK_GROUP_CRC16, 16, 0x3D65, 0x0000, TRUE,  TRUE,  0xFFFF, 0xEA82 },
	{ "CRC-16/DECT-X",			CK_CRC, CK_GROUP_CRC16, 16, 0x0589, 0x0000, FALSE, FALSE, 0x0000, 0x007F },

	{ "CRC-32 (ISO-HDLC, zip)",	CK_CRC, CK_GROUP_CRC32, 32, 0x04C11DB7, 0xFFFFFFFF, TRUE,  TRUE,  0xFFFFFFFF, 0xCBF43926 },
	{ "CRC-32/JAMCRC",			CK_CRC, CK_GROUP_CRC32, 32, 0x04C11DB7, 0xFFFFFFFF, TRUE,  TRUE,  0x00000000, 0x340BC6D9 },
	{ "CRC-32/BZIP2",			CK_CRC, CK_GROUP_CRC32, 32, 0x04C11DB7, 0xFFFFFFFF, FALSE, FALSE, 0xFFFFFFFF, 0xFC891918 },
	{ "CRC-32/MPEG-2",			CK_CRC, CK_GROUP_CRC32, 32, 0x04C11DB7, 0xFFFFFFFF, FALSE, FALSE, 0x00000000, 0x0376E6E7 },
	{ "CRC-32/POSIX (cksum)",	CK_CRC, CK_GROUP_CRC32, 32, 0x04C11DB7, 0x00000000, FALSE, FALSE, 0xFFFFFFFF, 0x765E7680 },
	{ "CRC-32C (Castagnoli)",	CK_CRC, CK_GROUP_CRC32, 32, 0x1EDC6F41, 0xFFFFFFFF, TRUE,  TRUE,  0xFFFFFFFF, 0xE3069283 },
	{ "CRC-32Q (aviation)",		CK_CRC, CK_GROUP_CRC32, 32, 0x814141AB, 0x00000000, FALSE, FALSE, 0x00000000, 0x3010BF7F },

	{ "CRC-64/ECMA-182",		CK_CRC, CK_GROUP_CRC64, 64, 0x42F0E1EBA9EA3693ULL, 0, FALSE, FALSE, 0, 0x6C40DF5F0B497347ULL },
	{ "CRC-64/XZ",				CK_CRC, CK_GROUP_CRC64, 64, 0x42F0E1EBA9EA3693ULL, ~0ULL, TRUE, TRUE, ~0ULL, 0x995DC9BBDF1939FAULL },
	{ "CRC-64/GO-ISO",			CK_CRC, CK_GROUP_CRC64, 64, 0x000000000000001BULL, ~0ULL, TRUE, TRUE, ~0ULL, 0xB90956C775A41001ULL },
};
const int32_t s32Checksums = (int32_t)(sizeof(tsChecksums) / sizeof(tsChecksums[0]));


// *** L O C A L S ********************************************************************************

#define CK_RIVAL_NONE					0
#define CK_RIVAL_CRC8					1					// crc8tab
#define CK_RIVAL_CRC16					2					// crc16tab
#define CK_RIVAL_CRC32					3					// crc32tab

static uint64_t			Mask(uint8_t u8Width)						{ return (u8Width >= 64) ? ~0ULL : ((1ULL << u8Width) - 1); }
static uint64_t			Reflect(uint64_t u64, uint8_t u8Bits)		{ uint64_t r = 0; for (uint8_t i = 0; i < u8Bits; ++i) { r = (r << 1) | (u64 & 1); u64 >>= 1; } return r; }

static int RivalTable(const ChecksumAlg_t* pA)								// Which of Rival's tables does this CRC (if any)
{
	if ((pA->u8Width == 8) && (pA->u64Poly == 0x07) && !pA->bRefIn && !pA->bRefOut)				return CK_RIVAL_CRC8;
	if ((pA->u8Width == 16) && (pA->u64Poly == 0x1021) && !pA->bRefIn && !pA->bRefOut)			return CK_RIVAL_CRC16;
	if ((pA->u8Width == 32) && (pA->u64Poly == 0x04C11DB7) && pA->bRefIn && pA->bRefOut)		return CK_RIVAL_CRC32;
	return CK_RIVAL_NONE;
}


// ************************************************************************************************
//
//	Function:	Checksum_Start / Checksum_Add / Checksum_End / Checksum_Of
//
// ************************************************************************************************
//
void Checksum_Start(ChecksumRun_t* pRun, int32_t s32Alg)
{
	const ChecksumAlg_t* pA = &tsChecksums[LIMIT(s32Alg, 0, s32Checksums - 1)];

	ZeroMemory(pRun, sizeof(*pRun));
	pRun->s32Alg = LIMIT(s32Alg, 0, s32Checksums - 1);
	switch (pA->u8Kind)
	{
		case CK_ADLER32:	pRun->u64A = 1;	pRun->u64B = 0;	break;
		case CK_CRC:
			if (RivalTable(pA) == CK_RIVAL_CRC32)
				pRun->u64A = Reflect(pA->u64Init, 32);										// Rival's CRC32() runs reflected
			else
				pRun->u64A = pA->bRefIn ? Reflect(pA->u64Init, pA->u8Width) : pA->u64Init;
			break;
	}
}

void Checksum_Add(ChecksumRun_t* pRun, const uint8_t* pu8, size_t stLen)
{
	const ChecksumAlg_t*	pA = &tsChecksums[pRun->s32Alg];
	uint64_t				u64Mask = Mask(pA->u8Width);
	size_t					i;
	int						b;

	pRun->u64Count += stLen;
	switch (pA->u8Kind)
	{
		case CK_SUM:
		case CK_SUM_TWOS:
		case CK_SUM_ONES:
			for (i = 0; i < stLen; ++i)
				pRun->u64A += pu8[i];
			break;

		case CK_XOR:
			for (i = 0; i < stLen; ++i)
				pRun->u64A ^= pu8[i];
			break;

		case CK_FLETCHER16:																// Bytes, mod 255
			for (i = 0; i < stLen; ++i)
			{
				pRun->u64A = (pRun->u64A + pu8[i]) % 255;
				pRun->u64B = (pRun->u64B + pRun->u64A) % 255;
			}
			break;

		case CK_FLETCHER32:																// 16-bit little endian words, mod 65535
		case CK_INTERNET:																// 16-bit big endian words, ones' complement sum
			for (i = 0; i < stLen; ++i)
			{
				if (!pRun->bOdd)
				{
					pRun->u8Odd = pu8[i];
					pRun->bOdd = TRUE;
					continue;
				}
				pRun->bOdd = FALSE;
				if (pA->u8Kind == CK_FLETCHER32)
				{
					uint32_t w = (uint32_t)pRun->u8Odd | ((uint32_t)pu8[i] << 8);
					pRun->u64A = (pRun->u64A + w) % 65535;
					pRun->u64B = (pRun->u64B + pRun->u64A) % 65535;
				}
				else
					pRun->u64A += ((uint32_t)pRun->u8Odd << 8) | pu8[i];
			}
			break;

		case CK_ADLER32:
			for (i = 0; i < stLen; ++i)
			{
				pRun->u64A = (pRun->u64A + pu8[i]) % 65521;
				pRun->u64B = (pRun->u64B + pRun->u64A) % 65521;
			}
			break;

		case CK_CRC:
			switch (RivalTable(pA))
			{
				case CK_RIVAL_CRC8:
				{
					uint8_t u8 = (uint8_t)pRun->u64A;
					for (i = 0; i < stLen; ++i)
						u8 = CRC8(u8, pu8[i]);
					pRun->u64A = u8;
					break;
				}
				case CK_RIVAL_CRC16:
				{
					uint16_t u16 = (uint16_t)pRun->u64A;
					for (i = 0; i < stLen; ++i)
						u16 = CRC16(u16, pu8[i]);
					pRun->u64A = u16;
					break;
				}
				case CK_RIVAL_CRC32:
				{
					uint32_t u32 = (uint32_t)pRun->u64A;
					for (i = 0; i < stLen; ++i)
						u32 = CRC32(u32, pu8[i]);
					pRun->u64A = u32;
					break;
				}
				default:																	// Bit at a time (Rival has no table for it)
					if (pA->bRefIn)
					{
						uint64_t u64Poly = Reflect(pA->u64Poly, pA->u8Width);
						for (i = 0; i < stLen; ++i)
						{
							pRun->u64A ^= pu8[i];
							for (b = 0; b < 8; ++b)
								pRun->u64A = (pRun->u64A & 1) ? ((pRun->u64A >> 1) ^ u64Poly) : (pRun->u64A >> 1);
						}
					}
					else
					{
						uint64_t u64Top = 1ULL << (pA->u8Width - 1);
						for (i = 0; i < stLen; ++i)
						{
							pRun->u64A ^= (uint64_t)pu8[i] << (pA->u8Width - 8);
							for (b = 0; b < 8; ++b)
								pRun->u64A = (pRun->u64A & u64Top) ? (((pRun->u64A << 1) ^ pA->u64Poly) & u64Mask) : ((pRun->u64A << 1) & u64Mask);
						}
					}
					break;
			}
			break;
	}
}

uint64_t Checksum_End(ChecksumRun_t* pRun)
{
	const ChecksumAlg_t*	pA = &tsChecksums[pRun->s32Alg];
	uint64_t				u64Mask = Mask(pA->u8Width);
	uint64_t				u64;

	switch (pA->u8Kind)
	{
		case CK_SUM:		return pRun->u64A & u64Mask;
		case CK_SUM_TWOS:	return (0 - pRun->u64A) & u64Mask;
		case CK_SUM_ONES:	return (~pRun->u64A) & u64Mask;
		case CK_XOR:		return pRun->u64A & u64Mask;
		case CK_FLETCHER16:	return (pRun->u64B << 8) | pRun->u64A;
		case CK_FLETCHER32:
			if (pRun->bOdd)																	// An odd byte at the end, padded with 0
			{
				pRun->u64A = (pRun->u64A + pRun->u8Odd) % 65535;
				pRun->u64B = (pRun->u64B + pRun->u64A) % 65535;
			}
			return (pRun->u64B << 16) | pRun->u64A;
		case CK_ADLER32:	return (pRun->u64B << 16) | pRun->u64A;
		case CK_INTERNET:
			u64 = pRun->u64A + (pRun->bOdd ? ((uint64_t)pRun->u8Odd << 8) : 0);
			while (u64 >> 16)
				u64 = (u64 & 0xFFFF) + (u64 >> 16);
			return (~u64) & 0xFFFF;
		default:																			// CRC
			u64 = pRun->u64A;
			if (RivalTable(pA) == CK_RIVAL_CRC32)
				u64 = Reflect(u64, 32);														// Back to normal order ...
			else if (pA->bRefIn)
				u64 = Reflect(u64, pA->u8Width);
			if (pA->bRefOut)																// ... then as refout says
				u64 = Reflect(u64, pA->u8Width);
			return (u64 ^ pA->u64XorOut) & u64Mask;
	}
}

uint64_t Checksum_Of(int32_t s32Alg, const uint8_t* pu8, size_t stLen)
{
	ChecksumRun_t tsRun;

	Checksum_Start(&tsRun, s32Alg);
	Checksum_Add(&tsRun, pu8, stLen);
	return Checksum_End(&tsRun);
}


// ************************************************************************************************
//
//	Function:	Checksum_Format / Checksum_SelfTest
//
// ************************************************************************************************
//
char* Checksum_Format(char* szDest, size_t stDest, int32_t s32Alg, uint64_t u64Value)
{
	int nDigits = (tsChecksums[LIMIT(s32Alg, 0, s32Checksums - 1)].u8Width + 3) / 4;

	sprintf_s(szDest, stDest, "0x%0*llX", nDigits, (unsigned long long)u64Value);
	return szDest;
}

int32_t Checksum_SelfTest(char* szFirstBad, size_t stBad)
{
	static const uint8_t	u8Check[] = { '1', '2', '3', '4', '5', '6', '7', '8', '9' };
	int32_t					s32Bad = 0;

	if (szFirstBad && stBad)
		szFirstBad[0] = 0;
	for (int32_t n = 0; n < s32Checksums; ++n)
	{
		uint64_t u64 = Checksum_Of(n, u8Check, sizeof(u8Check));
		if (u64 != tsChecksums[n].u64Check)
		{
			if (s32Bad++ == 0 && szFirstBad)
				sprintf_s(szFirstBad, stBad, "%s gave %llX, not %llX", tsChecksums[n].szName, (unsigned long long)u64, (unsigned long long)tsChecksums[n].u64Check);
		}
	}
	return s32Bad;
}

// Checksum.cpp
