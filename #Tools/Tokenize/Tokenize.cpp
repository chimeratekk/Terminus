// ************************************************************************************************
//
//	Copyright (C) 2021 - Syntactics
//
//	File:		Tokenize.cpp
//
//	Author:		A. Jones
//
//	Date:		28 Aug/2015
//
//	Brief:		
//
//	Notes:		
//
// ************************************************************************************************

// *** I N C L U D E S ****************************************************************************

#include "stdafx.h"

#include <conio.h>
#include <windows.h>
#include <shlwapi.h>

extern "C" {
	#include "Base.h"
	#include "CRC.h"
	#include "DataItem.h"
	#include "StringList.h"
	#include "Strings.h"
	#include "SPrintf.h"
	#include "UtilTCHAR.h"
	#include "Utils.h"
	#include "Trace.h"
};

#include "Token.hpp"
#include "ItemGroup.hpp"


// *** D E F I N E S ******************************************************************************

#define	SZ_VERSION			"v1.07"
#define	SZ_CONFIG_FILE		".tokenize"
#define SZ_COPYRIGHT		"Copyright (C) 2022 - Syntactics Software."
#define SZ_EXE_FILE			"Tokenize.exe"

#define EXT_FIRST			TRUE
#define EXT_LAST			FALSE

#define TOKEN_CHARS			L"0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz_"
#define NUMBER_CHARS		L"0123456789ABCDEFabcdefxX.-+"


// *** G L O B A L S ******************************************************************************

uint32_t					g_u32AppFlags = APP_FLAG_VERBOSE;


// *** L O C A L S ********************************************************************************

static StringList_t*		pSourceFolders;
static StringList_t*		pSourceExts;
static StringList_t*		pIgnoreFolders;
static StringList_t*		pIgnoreFiles;

static char					szCurrentWorkingFolder[MAX_PATH] = "";
static char					szSourceFolders[MAX_PATH] = "";
static char					szSourceExts[MAX_PATH] = "";
static char					szIgnoreFolders[MAX_PATH] = "";
static char					szIgnoreFiles[MAX_PATH] = "";
static char					szTokensFile[MAX_PATH] = "";
static char					szDataItemsFile[MAX_PATH] = "";

static uint32_t				u32AllFolders = 0;
static uint32_t				u32AllFiles = 0;
static uint32_t				u32AllTokens = 0;
static uint32_t				u32CRCHeaders = 0;

static uint32_t				u32AllDataItems = 0;
static uint32_t				u32AllDataGroups = 0;

static uint32_t				u32Offset = 0;
static uint32_t				u32Offsets[128] = { 0 };

static char					u8AnimChars[4] = { '|', '/', '-', '\\' };
static uint8_t				u8Anim = 0;

static FILE*				pFileIn = NULL;
static FILE*				pFileOut = NULL;
static BOOL					bHelp = FALSE;
static int16_t				s16ExitCode = 0;


// *** P R O T O T Y P E S ************************************************************************

static BOOL					SimplifyToken(CToken* pToken);
static BOOL					SimplifyTokens(void);
static BOOL					ReadConfigFile(char* szVersionConfig);
static BOOL					processFolder(char* szFolder);
static BOOL					processFile(char* szFile);
static BOOL					WriteTokenList(void);
static BOOL					WriteDataItemList(void);


// ************************************************************************************************
//
//	Function:	FileGetInfo
//
//	Usage:		Obtain Attributes, Size, TimeStamps on a File
//
//	Params:		
//
//	Returns:	TRUE	- On EOF
//
//	Notes:
//
// ************************************************************************************************
//
BOOL FileGetInfo(char* szFileName, uint32_t* pu32Attributes, uint64_t* pu64Time_us, uint64_t* pu64Size)
{
	WIN32_FIND_DATAA	fd;
	HANDLE				hFile;
	FILETIME			ftFileTime;

	if ((szFileName == NULL) || (szFileName[0] == 0))
		return FALSE;

	ZeroMemory(&fd, sizeof(WIN32_FIND_DATAA));
	hFile = FindFirstFileA(szFileName, &fd);
	if (hFile == INVALID_HANDLE_VALUE)
		return FALSE;

	FindClose(hFile);

	if (pu32Attributes)
		*pu32Attributes = fd.dwFileAttributes;

	if (pu64Time_us)
	{
		ftFileTime.dwHighDateTime = fd.ftLastWriteTime.dwHighDateTime;
		ftFileTime.dwLowDateTime = fd.ftLastWriteTime.dwLowDateTime;
		*pu64Time_us = FileTimeToUnixTime((LPFILETIME)&ftFileTime);
	}

	if (pu64Size)
		*pu64Size = ((uint64_t)fd.nFileSizeHigh << 32) | (uint64_t)fd.nFileSizeLow;

	return TRUE;
}
// FILE_GetInfo()


// ************************************************************************************************
//
//	Function:	FILE_CRC32
//
//	Usage:		Calculates the CRC32 of the File
//
//	Params:		szSpec - File Specification
//
//	Returns:	CRC32
//
//	Notes:
//
// ************************************************************************************************
//
uint32_t FILE_CRC32(const char* szSpec)
{
	uint32_t	u32CRC = 0;
	FILE*		pFile;
	uint8_t		u8Buffer[4096];
	DWORD		dwRead;

	if (szSpec == NULL)
		return 0;

	pFile = fopen(szSpec, "rb");
	if (pFile == NULL)
		return 0;

	while (feof(pFile) == FALSE)
	{
		dwRead = (DWORD)fread(u8Buffer, 1, 4096, pFile);
		if (dwRead > 0)
		{
			u32CRC = CRC32Buffer(u32CRC, u8Buffer, dwRead);
		}
	}

	fclose(pFile);

	return u32CRC;
}
// FILE_CRC32()


// ************************************************************************************************
//
//	Function:	FILE_FileExists
//
//	Usage:		Determine if a File Exists
//
//	Params:		szSpec	- File Specification
//
//	Returns:	TRUE	- On Exists
//
//	Notes:
//
// ************************************************************************************************
//
BOOL FILE_FileExists(const char* szSpec)
{
	HANDLE				hFile = INVALID_HANDLE_VALUE;
	WIN32_FIND_DATAA	fd;

	if ((szSpec == NULL) || (szSpec[0] == 0))
		return FALSE;

	hFile = FindFirstFileA(szSpec, &fd);
	if (hFile == INVALID_HANDLE_VALUE)
		return FALSE;

	FindClose(hFile);

	if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)	// Must be a File
		return FALSE;

	return TRUE;
}
// FILE_FileExists()


// ************************************************************************************************
//
//	Function:	FILE_PathExists
//
//	Usage:		Determine if a Path Exists
//
//	Params:		szSpec	- Path Specification
//
//	Returns:	TRUE	- On Exists
//
//	Notes:
//
// ************************************************************************************************
//
BOOL FILE_PathExists(const char* szSpec)
{
	HANDLE				hFile = INVALID_HANDLE_VALUE;
	WIN32_FIND_DATAA	fd;
	uint16_t			u16Len;
	char				szPath[MAX_PATH];

	u16Len = StringLengthU16(szSpec);	// Does the NULL Pointer check
	if (u16Len == 0)
		return FALSE;

	StringCopy(szPath, szSpec);
	if (szPath[u16Len-1] == PATH_SEP)
		StringCat(szPath, "*");

	hFile = FindFirstFileA(szPath, &fd);
	if (hFile == INVALID_HANDLE_VALUE)
		return FALSE;

	FindClose(hFile);

	if ((fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) == 0)
		return FALSE;

	return TRUE;
}
// FILE_PathExists()


// ************************************************************************************************
//
//	Function:	FILE_PathResolve
//
//	Usage:		Resolve ..\#Src into C:\Eagle\Odin\Trunk\#Src
//
//	Params:		
//
//	Returns:	
//
//	Notes:
//
// ************************************************************************************************
//
BOOL FILE_PathResolve(char* szSrcDest)
{
	char szInFolder[MAX_PATH];
	char szOutFolder[MAX_PATH];

	if (szSrcDest == NULL)
		return FALSE;

	StringCopy(szInFolder, szSrcDest);
	StringRemoveDoubleSlashes(szInFolder);

	StringCopy(szOutFolder, szSrcDest);
	StringToWindows(szOutFolder);
	GetFullPathNameA(szInFolder, MAX_PATH, szOutFolder, NULL);
	StringToLinux(szOutFolder);
	StringCopy(szSrcDest, szOutFolder);

	return FILE_FileExists(szSrcDest) | FILE_PathExists(szSrcDest);
}
// FILE_PathResolve()


// ************************************************************************************************
//
//	Function:	SimplifyToken
//
//	Usage:		Convert (TOKEN|TOKEN)
//
//	Params:		
//
//	Returns:	
//
//	Notes:
//
// ************************************************************************************************
//
BOOL SimplifyToken(CToken* pToken)
{
	char* pS;
	char	szToken[MAX_PATH];
	char	szTokens[MAX_PATH];
	CToken* pT;

	pS = pToken->szValue;
	if (*pS != '(')
		return FALSE;
	++pS;

	szTokens[0] = 0;

	while (*pS)
	{
		pS = StringNextDelimited(szToken, pS, '|');
		StringCompressChar(szToken, ')');
		pT = CToken::Find(szToken);
		if (pT == NULL)
			return FALSE;
		if (szTokens[0])
			StringCat(szTokens, "|");
		StringCat(szTokens, pT->szValue);
	}

	StringSimplifyExpression(szTokens);

	pToken->szValue = StringFree(pToken->szValue);
	pToken->szValue = StringMalloc(szTokens);

	return TRUE;
}
// SimplifyToken()


// ************************************************************************************************
//
//	Function:	SimplifyTokens
//
//	Usage:		Convert (TOKEN|TOKEN)
//
//	Params:		
//
//	Returns:	
//
//	Notes:
//
// ************************************************************************************************
//
BOOL SimplifyTokens(void)
{
	CToken* pToken = NULL;
	uint8_t	u8Index = 0;

	while (u8Index < 26)
	{
		pToken = CToken::pTokens[u8Index];
		while (pToken)
		{
			if (pToken->szValue[0] == '(')
				SimplifyToken(pToken);
			pToken = pToken->pNext;
		}
		++u8Index;
	}

	return TRUE;
}
// SimplifyTokens()


// ************************************************************************************************
//
//	Function:	SimplifyValue
//
//	Usage:	COLOR_RGB(0,255,0) => 0x0000FF00
//			COLOR_ARGB(128,0,255,0) => 0x1000FF00
//			(APP_STAMP_DATE|APP_STAMP_TIME|APP_STAMP_LOCAL|APP_STAMP_OFFSET) => 0x00000063
//
//	Params:		
//
//	Returns:	
//
//	Notes:
//
// ************************************************************************************************
//
BOOL SimplifyValue(char* szDest)
{
	uint8_t		A = 0;
	uint8_t		R = 0;
	uint8_t		G = 0;
	uint8_t		B = 0;
	uint32_t	u32Value;
	char*		pS;	
	char		szToken[MAX_PATH];
	uint64_t	u64Value;
	uint64_t	u64Token;
	CToken*		pToken;

	if (szDest == NULL)
		return FALSE;

	if (StringNCompare(szDest, "COLOR_RGB", 9) || StringNCompare(szDest, "COLOR_ARGB", 10))
	{
		u32Value = StringParseARGB(szDest, &A, &R, &G, &B);
		SPrintf(szDest, "0x%08X", u32Value);
	}
	else if (szDest[0] == ASCII_OPEN_PARENS)
	{
		// (APP_STAMP_DATE | APP_STAMP_TIME | APP_STAMP_LOCAL | APP_STAMP_OFFSET) = > 0x00000063

		u64Value = 0;
		StringCompressChar(szDest, ASCII_OPEN_PARENS);					// (
		StringCompressChar(szDest, ASCII_CLOSE_PARENS);					// )
		pS = szDest;
		while (*pS)
		{
			pS = StringNextDelimited(szToken, pS, ASCII_VERTICAL_BAR);	// |
			pToken = CToken::Find(szToken);
			if (pToken)
			{
				u64Token = StringParseU64(pToken->szValue);
				u64Value |= u64Token;
			}
			else
			{
				// FIXME - Throw Error
			}
		}
		SPrintf(szDest, "0x%llu", u64Value);
	}

	return TRUE;
}
// SimplifyValue()


// ************************************************************************************************
//
//	Function:	ReadConfigFile
//
//	Usage:		
//
//	Params:		szVersionConfig	 = "C:\Aethon\Odin\trunk\#Src\Autogen\.tokenize"
//
//	Returns:	
//
//	Notes:
//
// ************************************************************************************************
//
BOOL ReadConfigFile(char* szConfigFile)
{
	FILE*	pFile;
	char	szLine[MAX_PATH];
	char	szFile[MAX_PATH];
	char*	pS;

	szSourceFolders[0] = 0;
	szSourceExts[0] = 0;
	szIgnoreFolders[0] = 0;
	szIgnoreFiles[0] = 0;
	szTokensFile[0] = 0;
	szDataItemsFile[0] = 0;

	// Open File
	//
	pFile = fopen(szConfigFile, "r");
	if (pFile == NULL)
	{
		fprintf(stderr, "\n\n*** ReadConfigFile() - Failed to open '%s'\n", szConfigFile);
		fflush(stderr);
		fflush(stdout);
		return 1;
	}

	while (!feof(pFile))
	{
		if (fgets(szLine, MAX_PATH, pFile))
		{
			StringPrep(szLine);
			pS = szLine;
			pS = StringNextDelimited(szFile, pS, '=');
			StringCompress(szFile);

			if (StringEquals(szFile, "SourceFolders"))
			{
				StringCopy(szSourceFolders, pS);
				StringTrimQuotes(szSourceFolders);
				StringTrimWhitespace(szSourceFolders);
			}
			else if (StringEquals(szFile, "SourceExts"))
			{
				StringCopy(szSourceExts, pS);
				StringTrimQuotes(szSourceExts);
				StringTrimWhitespace(szSourceExts);
			}
			else if (StringEquals(szFile, "IgnoreFolders"))
			{
				StringCopy(szIgnoreFolders, pS);
				StringTrimQuotes(szIgnoreFolders);
				StringTrimWhitespace(szIgnoreFolders);
			}
			else if (StringEquals(szFile, "IgnoreFiles"))
			{
				StringCopy(szIgnoreFiles, pS);
				StringTrimQuotes(szIgnoreFiles);
				StringTrimWhitespace(szIgnoreFiles);
			}
			else if (StringEquals(szFile, "TokensFile"))
			{
				StringCopy(szTokensFile, pS);
				StringTrimQuotes(szTokensFile);
				StringTrimWhitespace(szTokensFile);
			}
			else if (StringEquals(szFile, "DataItemsFile"))
			{
				StringCopy(szDataItemsFile, pS);
				StringTrimQuotes(szDataItemsFile);
				StringTrimWhitespace(szDataItemsFile);
			}
		}
	}

	fclose(pFile);

	return TRUE;
}
// ReadConfigFile()


// ************************************************************************************************
//
//	Function:	processFolder
//
//	Usage:		Scan Folder for Files
//
//	Params:		szFolder	- Full Spec (Resolved)
//
//	Returns:	Number Tokens
//
//	Notes:
//
// ************************************************************************************************
//
BOOL processFolder(char* szFolder)
{
	HANDLE				hFind;
	WIN32_FIND_DATAA	fd;
	BOOL				bRet;
	char				szSpec[MAX_PATH];
	char				szName[MAX_PATH];
	char				szExt[MAX_PATH];
	
	// Folder (Full Spec - Resolved)
	//
	StringCopy(szSpec, szFolder);
	StringAppendSlash(szSpec);
	StringCat(szSpec, "*.*");

	StringGetEndOfPath(szName, szFolder);
	if (StringList_Find(pIgnoreFolders, szName))
		return FALSE;

	++u32AllFolders;

//	printf(szFolder);printf("\n");fflush(stdout);

	hFind = FindFirstFileA(szSpec, &fd);
	if (hFind != INVALID_HANDLE_VALUE)
	{
		do
		{
			// Fully Qualifies Spec to File/Folder
			//
			StringCopy(szName, fd.cFileName);
			StringCopy(szSpec, szFolder);
			FILE_PathResolve(szSpec);
			StringAppendSlash(szSpec);
			StringCat(szSpec, szName);
			StringGetExt(szExt, szName, EXT_LAST);

			// Directories
			//
			if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)
			{
				if ((fd.cFileName[0] != '.') && (StringList_Find(pIgnoreFolders, szName) == NULL))
					processFolder(szSpec);
			}

			// Files (.d;.cpp;.h;.hpp)
			//
			else
			{
				if ((StringList_Find(pIgnoreFiles, szName) == NULL) && StringList_Find(pSourceExts, szExt))
					processFile(szSpec);
			}

			bRet = FindNextFileA(hFind, &fd);

		} while (bRet);

		FindClose(hFind);
	}

	return TRUE;
}
// processFolder()


// ************************************************************************************************
//
//	Function:	processFile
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
BOOL processFile(char* szSpec)
{
	BOOL				bTokenize = FALSE;
	char				szBuffer[2048]; 
	char				szFolder[MAX_PATH] = "";
	char				szName[MAX_PATH] = "";
	char				szExt[MAX_PATH] = "";
	char				szToken[MAX_PATH] = "";
	char				szValue[MAX_PATH] = "";
	char				szText[MAX_PATH] = "";
	char				szTemp[MAX_PATH] = "";
	char				szGroupName[MAX_PATH] = "";
	char				szGroupMask[MAX_PATH] = "";
	uint16_t			u16Options = 0;
	char*				pS = NULL;
	char*				pE = NULL;
	char*				pX = NULL;
	uint32_t			u32Started = GetTickCountMsec();
	uint32_t			u32Elapsed = 0;
	BOOL				bWaiting = FALSE;
	FILE*				pFile = NULL;
	uint32_t			u32Tokens = 0;
	CItemGroup*			pItemGroup = NULL;

	StringGetEndOfPath(szName, szSpec);
	StringGetExt(szExt, szName, EXT_LAST);

	if (StringList_Find(pIgnoreFiles, szName))
		return FALSE;

	if (StringList_Find(pSourceExts, szExt) == NULL)
		return FALSE;

	// Wait for Readable
	//
	u32Elapsed = GetTickCountMsec() - u32Started;
	while ((pFile == NULL) && (u32Elapsed < 5000))
	{
		pFile = fopen(szSpec, "r");
		if (pFile == NULL)
		{
			if (bWaiting == FALSE)
			{
				StringGetEndOfPath(szName, szSpec);
				printf("  Waiting for File Access to '%s'... ", szName);
				bWaiting = TRUE;
			}
			printf("%c%c", ASCII_BS, u8AnimChars[u8Anim++]);
			if (u8Anim >= 4)
				u8Anim = 0;
			fflush(stdout);
			Sleep(25);
		}
		u32Elapsed = GetTickCountMsec() - u32Started;
	}

	if (pFile == NULL)
	{
		fprintf(stderr, "\n\n*** Unable to to open (%s)\n", szSpec);
		return FALSE;
	}

	++u32AllFiles;

	while (!feof(pFile))
	{
		szBuffer[0] = 0;
		fgets(szBuffer, 500, pFile);
		if (szBuffer[0])
		{
			u32CRCHeaders = CRC32Buffer(u32CRCHeaders, (uint8_t*)szBuffer, StringLength(szBuffer));

			StringPrep(szBuffer);

			// Look for Tags
			//
			pS = StringSkipWhitespace(szBuffer);
			if ((pS[0] == '/') && (pS[1] == '/'))		// Within Line Comment
			{
				// Look for <Tokenize GroupName GroupMask>
				//
				pE = StringContains(pS, "<Tokenize");	// <Tokenize ItemNames MaskHelper -option - option>
				if (pE && *pE)
				{
					if (CItemGroup::ParseGroup(pS, szGroupName, szGroupMask, &u16Options))
					{
						if (CItemGroup::Find(szGroupName) == NULL)
						{
							pItemGroup = new CItemGroup(pS, szGroupName, szGroupMask, u16Options);
							++u32AllDataGroups;
						}
					}

					bTokenize = TRUE;
				}

				// Look for </Tokenize>
				//
				pE = StringContains(pS, "</Tokenize>");
				if (pE && *pE)
				{
					pItemGroup = NULL;
					bTokenize = FALSE;
				}
			}

			if (bTokenize)
			{
				//StringPrep(szBuffer);

				// #defines
				//
				pS = StringContains(szBuffer, "#define");
				if (pS && *pS && (StringContains(szBuffer, "<ignore") == NULL))
				{
					pS = StringNextDelimited(NULL, pS, ' ');						// Skip '#define'
					pS = StringNextDelimited(szToken, pS, ' ');						// Token
					pS = StringNextDelimited(szValue, pS, ' ');						// Value
					StringTrimQuotes(szToken);
					StringTrimQuotes(szValue);

					// Strip U, UL, etc
					//
					pX = StringContains(szValue, "UL");
					if (pX)
						*pX = 0;
					pX = StringLastDelimited(szValue, 'U');
					if (pX)
						*pX = 0;
					
					// TokenList - Add Token - (May contain (TOKEN|TOKEN) - which is resolved later)
					//
					if (CToken::Find(szToken) == NULL)
					{
						CToken::Add(new CToken(szToken, szValue));
						++u32Tokens;
					}

					// Add DataItem to Group (Group already knows it's Name and Mask)
					//
					if (pItemGroup)
					{
						pItemGroup->AddItem(szValue, szToken);
						++u32AllDataItems;
					}

				} // #defines

			} // if (bTokenize

		} // if (szBuffer[0]

	} // while (!feof(pIFile))

	if (pFile)
		fclose(pFile);

	// Print
	//
	if (u32Tokens)
	{
		StringGetFilePath(szFolder, szSpec);
		StringGetEndOfPath(szFolder, szFolder);
		StringAppendSlash(szFolder);
		StringCat(szFolder, szName);
		SPrintf(szTemp, "              Add Tokens: '%s' %d\n", szFolder, u32Tokens);
		printf(szTemp);
		fflush(stdout);
	}

	u32AllTokens += u32Tokens;

	return TRUE;
}
// ProcessFile()


// ************************************************************************************************
//
//	Function:	WriteTokenList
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
BOOL WriteTokenList(void)
{
	char			szText[MAX_PATH];
	char			szCFile[MAX_PATH];
	char			szHFile[MAX_PATH];
	char			szName[MAX_PATH];
	FILE*			pFile;
	SYSTEMTIME		st;
	int32_t			n;
	CToken*			pT;
		
	GetLocalTime(&st);

	u32Offset = 0;

	// Validate TokenList.c
	//
	StringCopy(szCFile, szCurrentWorkingFolder);
	StringAppendSlash(szCFile);
	StringCat(szCFile, szTokensFile);
	StringCat(szCFile, ".c");
	FILE_PathResolve(szCFile);

	// Validate TokenList.h
	//
	StringCopy(szHFile, szCurrentWorkingFolder);
	StringAppendSlash(szHFile);
	StringCat(szHFile, szTokensFile);
	StringCat(szHFile, ".h");
	FILE_PathResolve(szHFile);

	// Write TokenList.c
	//
	pFile = fopen(szCFile, "w");
	if (pFile == NULL)
	{
		fprintf(stderr, "\n\n*** Unable to Write Output File (%s)\n", szCFile);
		return FALSE;
	}
	StringGetEndOfPath(szName, szCFile);
	fputs("// ************************************************************************************************\n", pFile);
	fputs("//\n", pFile);
	fprintf(pFile, "//  %s\n", SZ_COPYRIGHT);
	fputs("//\n", pFile);
	fprintf(pFile, "//  File:        %s\n", szName);
	fputs("//\n", pFile);
	fprintf(pFile, "//  Created:     %02d/%02d/%02d %02d:%02d:%02d\n", st.wMonth, st.wDay, st.wYear, st.wHour, st.wMinute, st.wSecond);
	fputs("//\n", pFile);
	fputs("// Purpose:     Provides Token Lists.\n", pFile);
	fputs("//\n", pFile);
	fputs("// Note:        DO NOT MODIFY.  This file is Automatically generated.\n", pFile);
	fputs("//\n", pFile);
	fputs("// ************************************************************************************************\n", pFile);
	fputs("\n", pFile);
	StringGetEndOfPath(szName, szHFile);
	fputs("#include \"Base.h\"\n", pFile);
	fprintf(pFile, "#include \"%s\"\n", szName);
	fputs("\n", pFile);
	fputs("// *** cTokens ************************************************************************************\n", pFile);
	fputs("\n", pFile);
	fputs("const char cTokens[TOK_LIST_SIZE] = {\n", pFile);
	fputs("\n", pFile);
	for (n = 0; n < 26; ++n)
	{
		u32Offsets[n] = u32Offset;
		pT = CToken::pTokens[n];
		while (pT)
		{
			sprintf(szText, "    \"%s\\x0\" ", pT->szToken);
			StringPad(szText, ' ', 50);
			SPrintfCat(szText, "\"%s\\x0\"\n", pT->szValue);
			fputs(szText, pFile);
			u32Offset += StringLength(pT->szToken) + 1;
			u32Offset += StringLength(pT->szValue) + 1;
			pT = pT->pNext;
		}
	}
	fputs("    \"\\x0\\x0\"\n", pFile);
	fputws(L"};\n// cTokens[]\n\n", pFile);
	u32Offset += 2;	// Double NULL

	// Write Token Map
	//
	fputs("// *** cTokenMap **********************************************************************************\n", pFile);
	fputs("\n", pFile);
	fputs("const unsigned long cTokenMap[26] = {\n", pFile);
	for (n = 0; n < 26; ++n)
		fprintf(pFile, "    %5d,  // %c\n", u32Offsets[n], n + 'A');
	fputs("};\n", pFile);
	fputs("// cTokenMap[]\n", pFile);
	fputs("\n", pFile);
	fputws(L"// TokenList.c\n", pFile);
	fflush(pFile);
	fclose(pFile);

	// Write TokenList.h
	//
	pFile = fopen(szHFile, "w");
	if (pFile == NULL)
	{
		fprintf(stderr, "\n\n*** Unable to Write Output File (%s)\n", szHFile);
		return FALSE;
	}
	StringGetEndOfPath(szName, szHFile);
	fputs("// ************************************************************************************************\n", pFile);
	fputs("//\n", pFile);
	fprintf(pFile, "//  %s\n", SZ_COPYRIGHT);
	fputs("//\n", pFile);
	fprintf(pFile, "//  File:        %s\n", szName);
	fputs("//\n", pFile);
	fprintf(pFile, "//  Created:     %02d/%02d/%02d %02d:%02d:%02d\n", st.wMonth, st.wDay, st.wYear, st.wHour, st.wMinute, st.wSecond);
	fputs("//\n", pFile);
	fputs("// Purpose:     Provides Token Lists.\n", pFile);
	fputs("//\n", pFile);
	fputs("// Note:        DO NOT MODIFY.  This file is Automatically generated.\n", pFile);
	fputs("//\n", pFile);
	fputs("// ************************************************************************************************\n", pFile);
	fputs("\n", pFile);
	fputs("#include \"Base.h\"\n", pFile);
	fputs("\n", pFile);
	u32Offset += 2;		// Add room for Terminating NULL NULL
	fwprintf(pFile, L"#define TOK_LIST_SIZE %d // Offset %d\n", u32Offset, u32Offset);
	fwprintf(pFile, L"#define TOK_LIST_CRC  %lu // CRC of Headers\n", u32CRCHeaders);
	fputs("\n", pFile);
	fputs("extern const char cTokens[TOK_LIST_SIZE];\n", pFile);
	fputs("extern const unsigned long cTokenMap[26];\n", pFile);
	fputs("\n", pFile);
	fputs("// TokenList.h", pFile);
	fflush(pFile);
	fclose(pFile);

	printf("'%s'", szHFile);

	return TRUE;
}
// WriteTokenList()


// ************************************************************************************************
//
//	Function:	ReadTokenListCRC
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
uint32_t ReadTokenListCRC(void)
{
	uint32_t	u32CRC = 0;
	char		szHFile[MAX_PATH];
	char		szLine[MAX_PATH];
	char*		pS;
	FILE*		pFile;

	// Validate TokenList.h
	//
	StringCopy(szHFile, szCurrentWorkingFolder);
	StringAppendSlash(szHFile);
	StringCat(szHFile, szTokensFile);
	StringCat(szHFile, ".h");
	FILE_PathResolve(szHFile);

	// Open File
	//
	pFile = fopen(szHFile, "r");
	if (pFile == NULL)
	{
		fprintf(stderr, "\n\n*** ReadTokenListCRC() - Failed to open '%s'\n", szHFile);
		fflush(stderr);
		fflush(stdout);
		return 1;
	}

	while (!feof(pFile) && (u32CRC == 0))
	{
		if (fgets(szLine, MAX_PATH, pFile))
		{
			StringPrep(szLine);
			pS = StringContains(szLine, "TOK_LIST_CRC");
			if (pS)
			{
				pS += StringLength("TOK_LIST_CRC");
				u32CRC = StringParseU32(pS);
			}
		}
	}

	fclose(pFile);	

	return u32CRC;
}
// ReadTokenListCRC()


// ************************************************************************************************
//
//	Function:	WriteDataItemList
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
BOOL WriteDataItemList(void)
{
	char			szCFile[MAX_PATH];
	char			szHFile[MAX_PATH];
	char			szName[MAX_PATH];
	char			szTemp[MAX_PATH];
	char			szText[MAX_PATH];
	FILE*			pFile;
	SYSTEMTIME		st;
	CItemGroup*		pItemGroup = NULL;
	DataItem_t*	pDataItem = NULL;
	uint32_t		u32Count;

	GetLocalTime(&st);

	u32Offset = 0;

	// Validate DataItems.c
	//
	StringCopy(szCFile, szCurrentWorkingFolder);
	StringAppendSlash(szCFile);
	StringCat(szCFile, szDataItemsFile);
	StringCat(szCFile, ".c");
	FILE_PathResolve(szCFile);

	// Validate DataItems.h
	//
	StringCopy(szHFile, szCurrentWorkingFolder);
	StringAppendSlash(szHFile);
	StringCat(szHFile, szDataItemsFile);
	StringCat(szHFile, ".h");
	FILE_PathResolve(szHFile);

	// Write DataItems.c
	//
	pFile = fopen(szCFile, "w");
	if (pFile == NULL)
	{
		fprintf(stderr, "\n\n*** Unable to Write Output File (%s)\n", szCFile);
		return FALSE;
	}
	StringGetEndOfPath(szName, szCFile);
	fputs("// ************************************************************************************************\n", pFile);
	fputs("//\n", pFile);
	fprintf(pFile, "//  %s\n", SZ_COPYRIGHT);
	fputs("//\n", pFile);
	fprintf(pFile, "//  File:        %s\n", szName);
	fputs("//\n", pFile);
	fprintf(pFile, "//  Created:     %02d/%02d/%02d %02d:%02d:%02d\n", st.wMonth, st.wDay, st.wYear, st.wHour, st.wMinute, st.wSecond);
	fputs("//\n", pFile);
	fputs("// Purpose:      Provides DataItem Lists.\n", pFile);
	fputs("//\n", pFile);
	fputs("// Note:         DO NOT MODIFY.  This file is Automatically generated.\n", pFile);
	fputs("//\n", pFile);
	fputs("// ************************************************************************************************\n", pFile);
	fputs("\n", pFile);
	StringGetEndOfPath(szName, szHFile);
	fputs("#include \"Base.h\"\n", pFile);
	fprintf(pFile, "#include \"%s\"\n", szName);
	fputs("\n", pFile);
	fputs("// *** cDataItems *********************************************************************************\n", pFile);
	fputs("\n", pFile);

	u32Count = 0;
	pItemGroup = CItemGroup::pAll;
	while (pItemGroup)
	{
		++u32Count;
		SPrintf(szTemp, "// *** c%s ", pItemGroup->szGroupName);
		StringPad(szTemp, '*', 99);
		StringCat(szTemp, "\n//\n");
		StringCat(szTemp, pItemGroup->szExpression);
		StringCat(szTemp, "\n//\n");
		fputs(szTemp, pFile);
		fprintf(pFile, "const struct DataItem_t c%s[] =  {\n", pItemGroup->szGroupName);
		pDataItem = pItemGroup->pDataItems;
		while (pDataItem)
		{
			// Hex Value
			//
			StringCopy(szText, pDataItem->szValue);
			SimplifyValue(szText);
			if (szText[0] == ASCII_MINUS)
				SPrintf(szTemp, "    { (uint64_t)%s,", szText);
			else
				SPrintf(szTemp, "    { %s,", szText);
			StringPad(szTemp, ' ', 28);
			
			// Token
			//
			StringCopy(szText, pDataItem->szToken);
			SPrintfCat(szTemp, "\"%s\",", szText);
			StringPad(szTemp, ' ', 80);

			// Text
			//
			SPrintfCat(szTemp, "\"%s\" }, \n", pDataItem->szText);
			fputs(szTemp, pFile);

			pDataItem = pDataItem->pNext;
		}
		fputs("    { 0 }\n};\n\n\n", pFile);
		pItemGroup = pItemGroup->pNext;
	}
	StringGetEndOfPath(szName, szCFile);
	fprintf(pFile, "// %d Groups - %s\n", u32Count, szName);
	fflush(pFile);
	fclose(pFile);

	// Write DataItem externs
	//
	pFile = fopen(szHFile, "w");
	if (pFile == NULL)
	{
		fprintf(stderr, "\n\n*** Unable to Write Output File (%s)\n", szHFile);
		return FALSE;
	}
	StringGetEndOfPath(szName, szHFile);
	fputs("// ************************************************************************************************\n", pFile);
	fputs("//\n", pFile);
	fprintf(pFile, "//  %s\n", SZ_COPYRIGHT);
	fputs("//\n", pFile);
	fprintf(pFile, "//  File:        %s\n", szName);
	fputs("//\n", pFile);
	fprintf(pFile, "//  Created:     %02d/%02d/%02d %02d:%02d:%02d\n", st.wMonth, st.wDay, st.wYear, st.wHour, st.wMinute, st.wSecond);
	fputs("//\n", pFile);
	fputs("// Purpose:      Provides DataItem Lists.\n", pFile);
	fputs("//\n", pFile);
	fputs("// Note:         DO NOT MODIFY.  This file is Automatically generated.\n", pFile);
	fputs("//\n", pFile);
	fputs("// ************************************************************************************************\n", pFile);
	fputs("\n", pFile);
	fputs("#include \"Base.h\"\n", pFile);
	fputs("#include \"DataItem.h\"\n", pFile);
	fputs("\n", pFile);
	fputs("// *** cDataItems *********************************************************************************\n", pFile);
	fputs("\n", pFile);

	u32Count = 0;
	pItemGroup = CItemGroup::pAll;
	while (pItemGroup)
	{
		++u32Count;
		fprintf(pFile, "extern const struct DataItem_t   c%s[];\n", pItemGroup->szGroupName);
		pItemGroup = pItemGroup->pNext;
	}
	StringGetEndOfPath(szName, szHFile);
	fprintf(pFile, "\n// %d Groups - %s\n", u32Count, szName);
	fflush(pFile);
	fclose(pFile);

	printf("'%s'", szHFile);

	return TRUE;
}
// WriteDataItemList()


// ************************************************************************************************
//
//	Function:	main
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
int main(int argc, char* argv[])
{
	UNUSED(argc);
	UNUSED(argv);

	char			szConfig[MAX_PATH] = "";
	char			szFolder[MAX_PATH] = "";
	char			szSpec[MAX_PATH] = "";
	char*			pS;
	StringItem_t*	pItem;

	// Salutations
	//
	printf("Tokenize %s - Copyright (C) 2022 - Syntactics\n\n", SZ_VERSION);
	fflush(stdout);

	// Init File Lists
	//
	pSourceFolders = StringList_Create();
	pSourceExts = StringList_Create();
	pIgnoreFolders = StringList_Create();
	pIgnoreFiles = StringList_Create();

	// Current Working Folder (exe path)
	//
	GetModuleFileNameA(NULL, szCurrentWorkingFolder, MAX_PATH);
	StringToLinux(szCurrentWorkingFolder);
	StringGetFilePath(szCurrentWorkingFolder, szCurrentWorkingFolder);
	StringCopy(szSpec, szCurrentWorkingFolder);
	StringAppendSlash(szSpec);
	StringCat(szSpec, SZ_EXE_FILE);
	if (FILE_FileExists(szSpec) == FALSE)
		szCurrentWorkingFolder[0] = 0;

	if (szCurrentWorkingFolder[0] == 0)
	{
		fprintf(stderr, "\n\n*** Invalid Current Working Folder\n");
		fflush(stderr);
		fflush(stdout);
		return 0;
	}

	// Display CWD
	//
	FILE_PathResolve(szCurrentWorkingFolder);
	printf("  Current Working Folder: '%s' Ok.\n", szCurrentWorkingFolder);

	// .tokenize
	//
	StringCopy(szConfig, szCurrentWorkingFolder);			// ../#Src
	StringAppendSlash(szConfig);							// ../#Src/
	StringCat(szConfig, SZ_CONFIG_FILE);					// ./Autogen/.tokenize

	// Verify .tokenize (Critical)
	//
	if (!bHelp && !FILE_FileExists(szConfig))
	{
		fprintf(stderr, "\n\n*** No [%s] in folder next to Tokenize.exe (%s)\n\n", SZ_CONFIG_FILE, szConfig);
		fflush(stderr);
		fflush(stdout);
		return 1;
	}

	// Read .tokenize (Critical)
	//
	if (!bHelp)
	{
		printf("       Reading %s: ", SZ_CONFIG_FILE);
		if (ReadConfigFile(szConfig))
		{
			printf("'%s' Ok.\n", szConfig);
		}
		else
		{
			printf("FAIL.\n");
			fprintf(stderr, "\n\n*** Unable to ReadConfigFile(%s)\n", szConfig);
			fflush(stderr);
			fflush(stdout);
			return 1;
		}
	}

	// Verify Source Folders (Critical)
	//
	if (!bHelp && (szSourceFolders[0] == 0))
	{
		fprintf(stderr, "\n\n*** SourceFolders = \"/source;/source\" in Command-line argument\n");
		fflush(stderr);
		fflush(stdout);
		return 1;
	}

	// Verify Source Exts (Default)
	//
	if (!bHelp && (szSourceExts[0] == 0))
		StringCopy(szSourceExts, "h;hpp");			// Default

	// -- Processing -----------------------------

	// Process
	//
	if (!bHelp)
	{
		// Fill Source Folders (Full Path)
		//
		pS = szSourceFolders;
		while (pS && *pS)
		{
			szFolder[0] = 0;
			pS = StringNextDelimited(szFolder, pS, ';');
			if (szFolder[0])
			{
				FILE_PathResolve(szFolder);
				pItem = StringList_CreateItem(szFolder);
				StringList_Add(pSourceFolders, pItem);
				printf("       Add Source Folder: '%s'\n", szFolder);
			}
		}

		// Fill Source Exts (Names)
		//
		pS = szSourceExts;
		while (pS && *pS)
		{
			szFolder[0] = 0;
			pS = StringNextDelimited(szFolder, pS, ';');
			if (szFolder[0])
			{
				pItem = StringList_CreateItem(szFolder);
				StringList_Add(pSourceExts, pItem);
				printf("          Add Source Ext: '.%s'\n", szFolder);
			}
		}

		// Fill Ignore Folders (Names)
		//
		pS = szIgnoreFolders;
		while (pS && *pS)
		{
			szFolder[0] = 0;
			pS = StringNextDelimited(szFolder, pS, ';');
			if (szFolder[0])
			{
				pItem = StringList_CreateItem(szFolder);
				StringList_Add(pIgnoreFolders, pItem);
				printf("           Ignore Folder: '.%s'\n", szFolder);
			}
		}

		// Fill Ignore Files by Name (Names)
		//
		pS = szIgnoreFiles;
		while (pS && *pS)
		{
			szFolder[0] = 0;
			pS = StringNextDelimited(szFolder, pS, ';');
			if (szFolder[0])
			{
				pItem = StringList_CreateItem(szFolder);
				StringList_Add(pIgnoreFiles, pItem);
				printf("             Ignore File: '.%s'\n", szFolder);
			}
		}
	}

	// Process Source Folders/Files
	//
	if (!bHelp)
	{
		pItem = pSourceFolders->pHead;
		while (pItem)
		{
			processFolder(pItem->szString);
			pItem = pItem->pNext;
		}
	}

	// Read Existing Header CRC
	//
	if (!StringEquals(argv[1], "/A") && (u32CRCHeaders == ReadTokenListCRC()))
	{
		// Results
		//
		printf("\n");
		printf(" %d Tokens.\n", u32AllTokens);
		printf(" %d DataItems in %d DataGroups.\n", u32AllDataItems, u32AllDataGroups);
		printf(" %d Files, %d Folders.\n", u32AllFiles, u32AllFolders);
		printf("\n");
		printf("No changes Detected - Done.\n\n");
	}
	else
	{
		// Simplify (TOKEN|TOKEN)
		//
		SimplifyTokens();

		// Write Tokens.c and Tokens.h
		//
		printf("          Writing Tokens: ");
		if (WriteTokenList())
			printf(" Ok.\n");
		else
			printf(" FAIL.\n");

		// Write DataItems.c and DataItems.h
		//
		printf("       Writing DataItems: ");
		if (WriteDataItemList())
			printf(" Ok.\n");
		else 
			printf(" FAIL.\n");

		// Results
		//
		printf("\n");
		printf(" %d Tokens.\n", u32AllTokens);
		printf(" %d DataItems in %d DataGroups.\n", u32AllDataItems, u32AllDataGroups);
		printf(" %d Files, %d Folders.\n", u32AllFiles, u32AllFolders);
		printf("\n");
		printf("Change Detected - Done.\n\n");
	}

	// Help
	//
	if (bHelp)
	{
		printf("  Usage: Tokenize.exe\n");
		printf("\n");
		printf("  Tokenize.exe looks for a .tokenize file in the same folder as the .exe\n");
		printf("  All lists are semicolon (;) separated.\n");
		printf("\n");
		printf("  .tokenize (Syntax):\n");
		printf("    SourceFolders   = List of 'Root' Relative Source Folders.\n");
		printf("    SourceExts      = List of Extensions to Include.\n");
		printf("    IgnoreFolders   = List of Folder Names to Ignore.\n");
		printf("    IgnoreFiles     = List of File Names to Ignore.\n");
		printf("    TokenFile       = Specification of Token Output (without ext)\"\n");
		printf("    DataItemsFile   = Specification of DataItem Output (without ext)\"\n");
		printf("\n");
		printf("  .tokenize (Example):\n");
		printf("    SourceFolders   = \"..\\#Src;..\\#Src\\Kernel;..\\#Src\\UI;..\\#Src\\Windows;\"\n");
		printf("    SourceExts      = \"h;hpp;\"\n");
		printf("    IgnoreFolders   = \"Autogen;Linux;OdinPI;Tools;Headed;Display;KMLLite;Zanthic\"\n");
		printf("    IgnoreFiles     = \"version.c;version.h;tokens.c;tokens.h\"\n");
		printf("    TokenFile       = \"..\\#Src\\Autogen\\TokenList\"\n");
		printf("    DataItemsFile   = \"..\\#Src\\Autogen\\DataItems\"\n");		
		printf("\n");
		printf("\n");
		printf("Tokenize searches for <Tokenize>...</Tokenize> pairs in the Source and assembles all the\n");
		printf("#define into Tokens and DataGroups.\n");
		printf("\n");
		printf("    <Tokenize GroupName GroupMask -option\n");
		printf("\n");
		printf("       GroupName : Specify the name of the Group of Tokens.\n");
		printf("       GroupMask : Helps convert the Tokens into Strings.\n");
		printf("          -Camel : Turns off Camel Case conversion of the Tokens in the group.\n");
		printf("          Ignore : Ignore the Line (Allow Masks to be between <Tokenize></Tokenize> but not be processed).\n");
		printf("\n");
		printf("       Example:\n");
		printf("\n");
		printf("       // <Tokenize ADP_SubSystem ADP_SUB>	- Sub Systems (Top 6 Bits of 11 Bit ID)\n");
		printf("       //\n");
		printf("       #define ADP_SUB_ADP				0	    // <-Camel> M200 air - data probe subsystem(ADP)\n");
		printf("       #define ADP_SUB_IMU				1	    // <-Camel> Inertial Measurement Unit / Subsystem(IMU)\n");
		printf("       #define ADP_SUB_GPS				2	    // <-Camel> Dual Channel GPS Subsystem(GPS)\n");
		printf("       #define ADP_SUB_CPS				3	    // <-Camel> Central Processing Subsystem(CPS)\n");
		printf("       #define ADP_SUB_GPS1_PVT			4	    // <-Camel> PVT solution from GPS 1\n");
		printf("       #define ADP_SUB_GPS1_ALMANAC		5	    // Almanac / Ephemeris from GPS 1\n");
		printf("       #define ADP_SUB_GPS1_PHASE		6	    // Integrated Carrier - Phase from GPS 1\n");
		printf("       #define ADP_SUB_GPS2_PVT			7	    // <-Camel> PVT solution from GPS 2\n");
		printf("       #define ADP_SUB_GPS2_ALMANAC		8	    // Almanac / Ephemeris from GPS 2\n");
		printf("       #define ADP_SUB_GPS2_PHASE		9	    // Integrated Carrier - Phase from GPS 2\n");
		printf("       #define ADP_SUB_UTC				15	    // <-Camel> UTC (Spoofed)\n");
		printf("       #define ADP_SUB_MASK				0xFF	// Mask of Above <Ignore>\n");
		printf("       //\n");
		printf("       //</Tokenize>\n");
		printf("\n");
		printf("\n");
	}

	fflush(stderr);
	fflush(stdout);

	return 0;
}
// main()

// Tokenize.cpp



