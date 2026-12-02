// ************************************************************************************************
//
//	Copyright (C) 2026 - Syntactics
//
//	File:		Import.cpp
//
//	Author:		A. Jones
//
//	Date:		1 December, 2026
//
//	Brief:		Reading a data file into a Port's capture (see Import.hpp)
//
//	Notes:		Hex text takes most dumps: a leading offset ("00000010", "00000010:") is skipped,
//				then hex tokens are read ("48", "4845", "0x48,") until one isn't hex - which is
//				where hexdump -C's |ascii| and xxd's ascii column start.
//
// ************************************************************************************************


// *** I N C L U D E S ****************************************************************************

#include "Project.hpp"
#include "Import.hpp"
#include "Port.hpp"


// *** L O C A L S ********************************************************************************

typedef struct ImportOut_t												// Bytes waiting to become a CBuffer
{
	CPort*					pPort;
	uint64_t				u64Time_us;
	uint8_t*				pu8;
	uint32_t				u32Len;
	uint32_t				u32Max;
	uint64_t				u64Total;
} ImportOut_t;

static void					OutByte(ImportOut_t* pOut, uint8_t u8);
static void					OutFlush(ImportOut_t* pOut);								// The bytes so far as one CBuffer
static int					HexVal(char c);
static BOOL					IsText(const uint8_t* pu8, uint32_t u32Len);
static uint8_t				Sniff(const char* szSpec, const uint8_t* pu8, uint32_t u32Len);
static BOOL					HexLine(const char* pLine, size_t stLen, ImportOut_t* pOut, BOOL bWrite);	// TRUE - it had hex bytes
static void					ReadHex(const char* szText, size_t stLen, ImportOut_t* pOut);
static BOOL					ReadIHex(const char* szText, size_t stLen, ImportOut_t* pOut, char* szProblem, size_t stProblem);
static void					ReadC(const char* szText, size_t stLen, ImportOut_t* pOut);
static void					ReadCSV(const char* szText, size_t stLen, ImportOut_t* pOut);
static void					ReadBase64(const char* szText, size_t stLen, ImportOut_t* pOut);


// ************************************************************************************************
//
//	Function:	Import_FormatName
//
// ************************************************************************************************
//
const char* Import_FormatName(uint8_t u8Format)
{
	static const char* szNames[IMPORT_FORMATS] = { "AUTO", "BINARY", "HEX TEXT", "INTEL HEX", "C ARRAY", "CSV", "BASE64" };

	return (u8Format < IMPORT_FORMATS) ? szNames[u8Format] : "?";
}
// Import_FormatName()


// ************************************************************************************************
//
//	Function:	Import_File
//
// ************************************************************************************************
//
uint64_t Import_File(const char* szSpec, uint8_t u8Format, CPort* pPort, uint8_t* pu8Used, char* szProblem, size_t stProblem)
{
	HANDLE						hFile;
	LARGE_INTEGER				liSize;
	WIN32_FILE_ATTRIBUTE_DATA	tsAttr;
	ImportOut_t					tsOut;
	uint8_t*					pu8File;
	DWORD						dwRead = 0;
	uint32_t					i;

	szProblem[0] = 0;
	*pu8Used = u8Format;
	ZeroMemory(&tsOut, sizeof(tsOut));
	tsOut.pPort = pPort;

	// The whole file
	//
	hFile = CreateFileA(szSpec, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
	if (hFile == INVALID_HANDLE_VALUE)
	{
		sprintf_s(szProblem, stProblem, "COULDN'T OPEN IT (%u)", (unsigned)GetLastError());
		return 0;
	}
	if (!GetFileSizeEx(hFile, &liSize) || (liSize.QuadPart > IMPORT_MAX_FILE))
	{
		CloseHandle(hFile);
		sprintf_s(szProblem, stProblem, "TOO BIG (OVER %u MB)", (unsigned)(IMPORT_MAX_FILE / (1024 * 1024)));
		return 0;
	}
	pu8File = (uint8_t*)malloc((size_t)liSize.QuadPart + 1);
	if ((pu8File == NULL) || !ReadFile(hFile, pu8File, (DWORD)liSize.QuadPart, &dwRead, NULL))
	{
		CloseHandle(hFile);
		free(pu8File);
		sprintf_s(szProblem, stProblem, "COULDN'T READ IT");
		return 0;
	}
	CloseHandle(hFile);
	pu8File[dwRead] = 0;																// The text formats can treat it as a string

	// Every CBuffer is stamped with the file's time (FILETIME -> UNIX us)
	//
	tsOut.u64Time_us = GetUNIX_us();
	if (GetFileAttributesExA(szSpec, GetFileExInfoStandard, &tsAttr))
	{
		ULARGE_INTEGER uli;
		uli.LowPart = tsAttr.ftLastWriteTime.dwLowDateTime;
		uli.HighPart = tsAttr.ftLastWriteTime.dwHighDateTime;
		if (uli.QuadPart > 116444736000000000ULL)
			tsOut.u64Time_us = (uli.QuadPart - 116444736000000000ULL) / 10;
	}

	if (u8Format == IMPORT_AUTO)
		u8Format = Sniff(szSpec, pu8File, dwRead);
	*pu8Used = u8Format;

	switch (u8Format)
	{
		case IMPORT_HEX:		ReadHex((const char*)pu8File, dwRead, &tsOut);								break;
		case IMPORT_IHEX:		ReadIHex((const char*)pu8File, dwRead, &tsOut, szProblem, stProblem);		break;
		case IMPORT_C:			ReadC((const char*)pu8File, dwRead, &tsOut);								break;
		case IMPORT_CSV:		ReadCSV((const char*)pu8File, dwRead, &tsOut);								break;
		case IMPORT_BASE64:		ReadBase64((const char*)pu8File, dwRead, &tsOut);							break;

		default:																		// Binary - text files a line a block, others IMPORT_BINARY_BLOCK
		{
			BOOL bText = IsText(pu8File, dwRead);

			*pu8Used = IMPORT_BINARY;
			for (i = 0; i < dwRead; ++i)
			{
				OutByte(&tsOut, pu8File[i]);
				if ((bText && (pu8File[i] == '\n')) || (tsOut.u32Len >= IMPORT_BINARY_BLOCK))
					OutFlush(&tsOut);
			}
			break;
		}
	}
	OutFlush(&tsOut);
	free(tsOut.pu8);
	free(pu8File);

	if ((tsOut.u64Total == 0) && (szProblem[0] == 0))
		sprintf_s(szProblem, stProblem, dwRead ? "NO %s BYTES IN IT" : "IT'S EMPTY", Import_FormatName(*pu8Used));
	return tsOut.u64Total;
}
// Import_File()


// ************************************************************************************************
//
//	Function:	Sniff
//
//	Usage:		IMPORT_AUTO - the extension first, then what's in it
//
// ************************************************************************************************
//
uint8_t Sniff(const char* szSpec, const uint8_t* pu8, uint32_t u32Len)
{
	const char*	pExt = strrchr(szSpec, '.');
	const char*	p;
	uint32_t	u32Lines = 0;
	uint32_t	u32HexLines = 0;

	if (!IsText(pu8, u32Len))
		return IMPORT_BINARY;

	for (p = (const char*)pu8; *p && isspace((unsigned char)*p); ++p)
		;
	if (pExt)
	{
		if (!_stricmp(pExt, ".bin") || !_stricmp(pExt, ".dat") || !_stricmp(pExt, ".raw"))		return IMPORT_BINARY;
		if (!_stricmp(pExt, ".c") || !_stricmp(pExt, ".h") || !_stricmp(pExt, ".cpp") || !_stricmp(pExt, ".hpp"))	return IMPORT_C;
		if (!_stricmp(pExt, ".csv"))																return IMPORT_CSV;
		if (!_stricmp(pExt, ".b64") || !_stricmp(pExt, ".base64"))								return IMPORT_BASE64;
		if (!_stricmp(pExt, ".ihex") || !_stricmp(pExt, ".ihx") || ((*p == ':') && (!_stricmp(pExt, ".hex"))))	return IMPORT_IHEX;
		if (!_stricmp(pExt, ".hex"))																return IMPORT_HEX;
	}

	// No telling extension: Intel HEX starts ':', a C array has '{' and 0x, hex text is all hex lines
	//
	if ((*p == ':') && (HexVal(p[1]) >= 0))
		return IMPORT_IHEX;
	if (strchr((const char*)pu8, '{') && (strstr((const char*)pu8, "0x") || strstr((const char*)pu8, "0X")))
		return IMPORT_C;

	for (p = (const char*)pu8; *p; )
	{
		const char*	pEnd = strchr(p, '\n');
		size_t		stLen = pEnd ? (size_t)(pEnd - p) : strlen(p);
		size_t		k;
		BOOL		bBlank = TRUE;

		for (k = 0; k < stLen; ++k)
			bBlank &= isspace((unsigned char)p[k]) ? TRUE : FALSE;
		if (!bBlank)
		{
			++u32Lines;
			if (HexLine(p, stLen, NULL, FALSE))
				++u32HexLines;
		}
		p += stLen + (pEnd ? 1 : 0);
		if (u32Lines >= 200)
			break;
	}
	if (u32Lines && (u32HexLines == u32Lines))
		return IMPORT_HEX;

	return IMPORT_BINARY;																// Plain text - as it is
}


// ************************************************************************************************
//
//	Function:	ReadHex / HexLine
//
//	Usage:		Hex text, a CBuffer a line: an offset at the start is skipped, then hex tokens until
//				one isn't (the ascii column of a dump)
//
// ************************************************************************************************
//
BOOL HexLine(const char* pLine, size_t stLen, ImportOut_t* pOut, BOOL bWrite)
{
	char		szTok[128];
	size_t		k = 0;
	size_t		n;
	int			nTok = 0;
	BOOL		bAny = FALSE;

	while (k < stLen)
	{
		// Next token (space, tab, comma, semicolon separate)
		//
		while ((k < stLen) && strchr(" \t,;\r", pLine[k]))
			++k;
		if ((k >= stLen) || (pLine[k] == '|'))										// hexdump -C's ascii column
			break;
		for (n = 0; (k < stLen) && !strchr(" \t,;\r|", pLine[k]) && (n < sizeof(szTok) - 1); ++k)
			szTok[n++] = pLine[k];
		szTok[n] = 0;

		// The offset: the first token, 6+ hex digits, or ending ':'
		//
		{
			char*	t = szTok;
			size_t	tl = strlen(t);
			BOOL	bColon = (tl && (t[tl - 1] == ':'));
			size_t	j;
			BOOL	bHex = TRUE;

			if (bColon)
				t[--tl] = 0;
			if ((t[0] == '0') && ((t[1] == 'x') || (t[1] == 'X')))
			{
				t += 2;
				tl -= 2;
			}
			for (j = 0; j < tl; ++j)
				bHex &= (HexVal(t[j]) >= 0);
			if (!bHex || (tl == 0))
				break;																	// Not hex - the rest is ascii / words
			if ((nTok++ == 0) && (bColon || ((tl >= 6) && (tl <= 8))) && (k < stLen))
				continue;																// An offset
			if (tl & 1)
			{
				if (tl == 1)															// "0xA" -> 0x0A
				{
					if (bWrite)
						OutByte(pOut, (uint8_t)HexVal(t[0]));
					bAny = TRUE;
					continue;
				}
				break;
			}
			for (j = 0; j < tl; j += 2)
			{
				if (bWrite)
					OutByte(pOut, (uint8_t)((HexVal(t[j]) << 4) | HexVal(t[j + 1])));
				bAny = TRUE;
			}
		}
	}
	return bAny || (nTok > 0);															// A lone offset is still a hex line (hexdump's last)
}

void ReadHex(const char* szText, size_t stLen, ImportOut_t* pOut)
{
	const char* p = szText;
	const char* pStop = szText + stLen;

	while (p < pStop)
	{
		const char*	pEnd = (const char*)memchr(p, '\n', (size_t)(pStop - p));
		size_t		stLine = pEnd ? (size_t)(pEnd - p) : (size_t)(pStop - p);

		// hexdump ends with a line holding just the length ("00000018") - not data
		//
		{
			char	szOne[32];
			size_t	n = 0;
			size_t	k;

			for (k = 0; (k < stLine) && (n < sizeof(szOne) - 1); ++k)
				if (!isspace((unsigned char)p[k]))
					szOne[n++] = p[k];
			szOne[n] = 0;
			if ((n >= 6) && (n <= 8) && (strspn(szOne, "0123456789abcdefABCDEF") == n) && (strtoull(szOne, NULL, 16) == pOut->u64Total + pOut->u32Len))
			{
				p += stLine + 1;
				continue;
			}
		}

		HexLine(p, stLine, pOut, TRUE);
		OutFlush(pOut);																	// A line a block
		p += stLine + 1;
	}
}


// ************************************************************************************************
//
//	Function:	ReadIHex
//
//	Usage:		Intel HEX - each data record (type 00) a CBuffer; checksums checked, addresses
//				aren't (records are taken in the order they come)
//
// ************************************************************************************************
//
BOOL ReadIHex(const char* szText, size_t stLen, ImportOut_t* pOut, char* szProblem, size_t stProblem)
{
	const char*	p = szText;
	const char*	pStop = szText + stLen;
	uint32_t	u32Line = 0;
	uint32_t	u32Bad = 0;

	while (p < pStop)
	{
		const char*	pEnd = (const char*)memchr(p, '\n', (size_t)(pStop - p));
		size_t		stLine = pEnd ? (size_t)(pEnd - p) : (size_t)(pStop - p);
		const char*	q = p;
		uint8_t		u8Rec[300];
		uint32_t	n = 0;

		++u32Line;
		while ((q < p + stLine) && isspace((unsigned char)*q))
			++q;
		if ((q < p + stLine) && (*q == ':'))
		{
			uint8_t u8Sum = 0;

			for (++q; (q + 1 < p + stLine) && (HexVal(q[0]) >= 0) && (HexVal(q[1]) >= 0) && (n < sizeof(u8Rec)); q += 2)
				u8Rec[n++] = (uint8_t)((HexVal(q[0]) << 4) | HexVal(q[1]));
			for (uint32_t j = 0; j < n; ++j)
				u8Sum += u8Rec[j];
			if ((n < 5) || (n != (uint32_t)u8Rec[0] + 5) || (u8Sum != 0))
				++u32Bad;
			else if (u8Rec[3] == 0x00)													// Data
			{
				for (uint32_t j = 0; j < u8Rec[0]; ++j)
					OutByte(pOut, u8Rec[4 + j]);
				OutFlush(pOut);
			}
			else if (u8Rec[3] == 0x01)													// End of file
				break;
		}
		p += stLine + 1;
	}
	if (u32Bad)
		sprintf_s(szProblem, stProblem, "%u BAD RECORD%s SKIPPED", (unsigned)u32Bad, (u32Bad == 1) ? "" : "S");
	return (u32Bad == 0);
}


// ************************************************************************************************
//
//	Function:	ReadC
//
//	Usage:		A C array: comments and strings' quotes aside, every number (0x48, 72, 0110) and
//				character ('H', '\n') inside the braces is a byte; a line of source a CBuffer
//
// ************************************************************************************************
//
void ReadC(const char* szText, size_t stLen, ImportOut_t* pOut)
{
	const char*	p = szText;
	const char*	pStop = szText + stLen;
	int			nDepth = 0;
	BOOL		bAnyBrace = (memchr(szText, '{', stLen) != NULL);

	while (p < pStop)
	{
		if ((p[0] == '/') && (p + 1 < pStop) && (p[1] == '/'))							// // comment
		{
			while ((p < pStop) && (*p != '\n'))
				++p;
			continue;
		}
		if ((p[0] == '/') && (p + 1 < pStop) && (p[1] == '*'))							// /* comment */
		{
			for (p += 2; (p + 1 < pStop) && !((p[0] == '*') && (p[1] == '/')); ++p)
				;
			p += 2;
			continue;
		}
		if (*p == '{')	{ ++nDepth; ++p; continue; }
		if (*p == '}')	{ nDepth = MAX(0, nDepth - 1); ++p; continue; }
		if (*p == '\n')	{ OutFlush(pOut); ++p; continue; }

		if ((nDepth > 0) || !bAnyBrace)
		{
			if (*p == '\'')																// 'c' / '\n' / '\x41'
			{
				uint8_t u8 = 0;
				++p;
				if ((p < pStop) && (*p == '\\') && (p + 1 < pStop))
				{
					char e = p[1];
					p += 2;
					switch (e)
					{
						case 'n':	u8 = '\n';	break;
						case 'r':	u8 = '\r';	break;
						case 't':	u8 = '\t';	break;
						case '0':	u8 = 0;		break;
						case 'x':	u8 = (uint8_t)strtoul(p, (char**)&p, 16);	break;
						default:	u8 = (uint8_t)e;	break;
					}
				}
				else if (p < pStop)
					u8 = (uint8_t)*p++;
				if ((p < pStop) && (*p == '\''))
					++p;
				OutByte(pOut, u8);
				continue;
			}
			if (isdigit((unsigned char)*p) && ((p == szText) || !isalnum((unsigned char)p[-1])) && ((p == szText) || (p[-1] != '_')))
			{
				char*			pAfter;
				unsigned long	ul = strtoul(p, &pAfter, 0);							// 0x.., 0.. (octal), decimal

				OutByte(pOut, (uint8_t)ul);
				p = pAfter;
				while ((p < pStop) && (isalpha((unsigned char)*p)))						// 0x48u, 72U
					++p;
				continue;
			}
		}
		++p;
	}
}


// ************************************************************************************************
//
//	Function:	ReadCSV
//
//	Usage:		A row a CBuffer; each field one byte (0x48, $48, 72, 0b01001000) or, with hex
//				letters or several pairs, a run of hex ("48 45", "4845"); a row with no numbers
//				(a header) is skipped
//
// ************************************************************************************************
//
void ReadCSV(const char* szText, size_t stLen, ImportOut_t* pOut)
{
	const char* p = szText;
	const char* pStop = szText + stLen;

	while (p < pStop)
	{
		const char*	pEnd = (const char*)memchr(p, '\n', (size_t)(pStop - p));
		size_t		stLine = pEnd ? (size_t)(pEnd - p) : (size_t)(pStop - p);
		const char*	q = p;
		const char*	qStop = p + stLine;

		while (q < qStop)
		{
			char	szField[256];
			size_t	n = 0;
			char*	f;
			size_t	fl;

			while ((q < qStop) && !strchr(",;\t", *q) && (n < sizeof(szField) - 1))
				szField[n++] = *q++;
			szField[n] = 0;
			if (q < qStop)
				++q;																	// The separator

			for (f = szField; *f && (isspace((unsigned char)*f) || (*f == '"')); ++f)
				;
			for (fl = strlen(f); fl && (isspace((unsigned char)f[fl - 1]) || (f[fl - 1] == '"') || (f[fl - 1] == '\r')); )
				f[--fl] = 0;
			if (fl == 0)
				continue;

			if (((f[0] == '0') && ((f[1] == 'x') || (f[1] == 'X'))) || (f[0] == '$'))
				OutByte(pOut, (uint8_t)strtoul(f + ((f[0] == '$') ? 1 : 2), NULL, 16));
			else if ((f[0] == '0') && ((f[1] == 'b') || (f[1] == 'B')))
				OutByte(pOut, (uint8_t)strtoul(f + 2, NULL, 2));
			else
			{
				BOOL	bDigits = TRUE;
				BOOL	bHexChars = TRUE;
				for (size_t j = 0; j < fl; ++j)
				{
					bDigits &= isdigit((unsigned char)f[j]) ? TRUE : FALSE;
					bHexChars &= ((HexVal(f[j]) >= 0) || (f[j] == ' ')) ? TRUE : FALSE;
				}
				if (!bHexChars || ((fl == 1) && isalpha((unsigned char)f[0])))				// A word - a header, a label: skipped
					continue;
				if (bDigits && (fl <= 3))													// 72
					OutByte(pOut, (uint8_t)atoi(f));
				else if (bHexChars)															// 48, 4845, "48 45 4C"
					HexLine(f, fl, pOut, TRUE);
				// else a word - a header, a label: skipped
			}
		}
		OutFlush(pOut);
		p += stLine + 1;
	}
}


// ************************************************************************************************
//
//	Function:	ReadBase64
//
// ************************************************************************************************
//
void ReadBase64(const char* szText, size_t stLen, ImportOut_t* pOut)
{
	uint32_t	u32Acc = 0;
	int			nBits = 0;

	for (size_t i = 0; i < stLen; ++i)
	{
		char	c = szText[i];
		int		v;

		if ((c >= 'A') && (c <= 'Z'))			v = c - 'A';
		else if ((c >= 'a') && (c <= 'z'))		v = c - 'a' + 26;
		else if ((c >= '0') && (c <= '9'))		v = c - '0' + 52;
		else if ((c == '+') || (c == '-'))		v = 62;
		else if ((c == '/') || (c == '_'))		v = 63;
		else if (c == '=')						break;
		else									continue;									// Line breaks, spaces

		u32Acc = (u32Acc << 6) | (uint32_t)v;
		nBits += 6;
		if (nBits >= 8)
		{
			nBits -= 8;
			OutByte(pOut, (uint8_t)(u32Acc >> nBits));
			if (pOut->u32Len >= IMPORT_BINARY_BLOCK)
				OutFlush(pOut);
		}
	}
}


// ************************************************************************************************
//
//	Function:	OutByte / OutFlush / HexVal / IsText
//
// ************************************************************************************************
//
void OutByte(ImportOut_t* pOut, uint8_t u8)
{
	if (pOut->u32Len >= pOut->u32Max)
	{
		uint32_t	u32New = pOut->u32Max ? pOut->u32Max * 2 : 4096;
		uint8_t*	p = (uint8_t*)realloc(pOut->pu8, u32New);
		if (p == NULL)
			return;
		pOut->pu8 = p;
		pOut->u32Max = u32New;
	}
	pOut->pu8[pOut->u32Len++] = u8;
}

void OutFlush(ImportOut_t* pOut)
{
	if (pOut->u32Len == 0)
		return;
	pOut->pPort->Inject(pOut->pu8, pOut->u32Len, pOut->u64Time_us, BUFFER_DIR_RX, NULL);
	pOut->u64Total += pOut->u32Len;
	pOut->u32Len = 0;
}

int HexVal(char c)
{
	if ((c >= '0') && (c <= '9'))	return c - '0';
	if ((c >= 'a') && (c <= 'f'))	return c - 'a' + 10;
	if ((c >= 'A') && (c <= 'F'))	return c - 'A' + 10;
	return -1;
}

BOOL IsText(const uint8_t* pu8, uint32_t u32Len)										// No NULs, and almost all printable / whitespace
{
	uint32_t u32Odd = 0;
	uint32_t u32Look = MIN(u32Len, 65536U);

	for (uint32_t i = 0; i < u32Look; ++i)
	{
		uint8_t c = pu8[i];
		if (c == 0)
			return FALSE;
		if ((c < 32) && (c != '\r') && (c != '\n') && (c != '\t'))
			++u32Odd;
	}
	return (u32Odd * 100 <= u32Look);
}
// OutByte() / OutFlush() / HexVal() / IsText()

// Import.cpp
