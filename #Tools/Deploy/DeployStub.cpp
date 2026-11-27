// *** I N C L U D E S ****************************************************************************
//
#include "stdafx.h"

#include <conio.h>
#include <windows.h>
#include <commctrl.h>

#include "winnls.h"
#include "Shlobj.h"
#include "shobjidl.h"
#include "objbase.h"
#include "objidl.h"
#include "shlguid.h"


extern "C" {
	#include "Base.h"
	#include "StringsW.h"
	#include "SPrintf.h"	
	#include "Deploy.h"
	#include "CRC.h"
	#include "File.h"
	#include "FileW.h"
	#include "UtilTCHAR.h"
};

#include "unzip.h"


// *** D E F I N E S ******************************************************************************
//
#define SZ_VERSION	"v1.03"


// *** L O C A L S ********************************************************************************
//
static FILE*		pFileIn = NULL;
static BOOL			bDeployableAttached = FALSE;
static BOOL			bTempFolder = FALSE;
static BOOL			bPauseOnExit = TRUE;


// *** P R O T O T Y P E S ************************************************************************
//
void Error(int16 s16Code, const char* szFormat, ...);


// ************************************************************************************************
//
//	Function:	ExtractFile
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
BOOL ExtractFile(char* szDest, uint64 u64Size, FILE* pFileIn)
{
	FILE*			pFileOut;
	uint8			u8Buffer[4096];
	uint64			u64Read;
	DWORD			dwRead;

	pFileOut = fopen(szDest, "wb");
	if (pFileOut == NULL)
		return FALSE;

	while (!feof(pFileIn) && u64Size)
	{
		u64Read = u64Size;
		if (u64Read > 4096)
			u64Read = 4096;
		dwRead = (uint32)u64Read;
		u64Size -= u64Read;
		dwRead = fread(u8Buffer, 1, dwRead, pFileIn);
		if (dwRead)
			fwrite(u8Buffer, 1, dwRead, pFileOut);
	}

	fclose(pFileOut);
	pFileOut = NULL;

	return TRUE;
}
// ExtractFile()


// ************************************************************************************************
//
//	Function:	MyCopyFile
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
DWORD MyCopyFile(TCHAR* szSrcW, TCHAR* szDstW)
{
	FILE*	pFileIn;
	FILE*	pFileOut;
	DWORD	dwRead;
	DWORD	dwCopied = 0;
	uint8	u8Buffer[4096];
	TCHAR	szExtW[MAX_PATH];
	
	if ((szSrcW == NULL) || (szSrcW[0] == 0))
		Error(1, "*** CopyFile() - Invalid Source File (null)");

	if ((szDstW == NULL) || (szDstW[0] == 0))
		Error(1, "*** CopyFile() - Invalid Destination File (null)");

	// Existing Destination
	//
	if (FILE_FileExistsW(szDstW))
	{
		if (FILE_MakeFileWriteableW(szDstW) == FALSE)
		{
			wprintf(L"*** CopyFile() - Destination File ReadOnly (%ls)\r\n", szDstW);
		}

		if (DeleteFile(szDstW) == FALSE)
		{
			StringWGetExt(szExtW, szDstW, EXT_FIRST);
			if (StringWEquals(szExtW, L"TTF") == FALSE)
				wprintf(L"*** CopyFile() - Unable to Delete File (%ls)\r\n", szDstW);
			return dwCopied;
		}
	}

	// Open Source
	//
	pFileIn = _wfopen(szSrcW, L"rb");
	if (pFileIn == NULL)
	{
		wprintf(L"*** CopyFile() - Unable to open Source File (%ls)", szSrcW);
		return dwCopied;
	}

	// Open Dest
	//
	pFileOut = _wfopen(szDstW, L"wb");
	if (pFileOut == NULL)
	{
		fclose(pFileIn);
		StringWGetExt(szExtW, szDstW, EXT_FIRST);
		if (StringWEquals(szExtW, L"TTF") == FALSE)
			wprintf(L"*** CopyFile() - Unable to open Destination File (%ls)", szDstW);
		return dwCopied;
	}

	// Copy
	//
	while (!feof(pFileIn))
	{
		dwRead = fread(u8Buffer, 1, 4096, pFileIn);
		if (dwRead)
		{
			fwrite(u8Buffer, 1, dwRead, pFileOut);
			dwCopied += dwRead;
		}
	}

	// Close
	//
	fclose(pFileIn);
	fflush(pFileOut);
	fclose(pFileOut);

	return dwCopied;
}
// MyCopyFile()


// ************************************************************************************************
//
//	Function:	printSyntax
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
void printSyntax(void)
{
	printf("Deploy.exe is used to extract a deployable file (.deploy)  The file\r\n");
	printf("is expected to be appended to the end of the exe by DeployWin.exe\r\n");
	printf("You can also use command-line arguments to manually extract a \r\n");
	printf("stand-alone .deploy file.\r\n");
	printf("\r\n");
	printf("  Syntax:  Deploy <somefile.deploy> <-switch>\r\n\r\n");
	printf("           -T = Extract to Temp Folder (/Aethon/~Temp).\r\n");
	printf("           -P = Override Pause at end.\r\n");
	printf("           -H = Print Syntax (this).\r\n");
	printf("\r\n");
}
// printSyntax()


// ************************************************************************************************
//
//	Function:	Error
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
void Error(int16 s16Code, const char* szFormat, ...)
{
	int32	s32Ret = -1;
	va_list	args;
	char	szError[1024];
	char	cEnd;

	if (pFileIn)
	{
		fclose(pFileIn);
		pFileIn = NULL;
	}

	if (szFormat)
	{		
		va_start(args, szFormat);
		s32Ret = _SPrintf(1024, szError, szFormat, args);
		va_end(args);
	}

	cEnd = szError[StringLength(szError)];
	if ((cEnd != 10) && (cEnd != 13))
		StringCat(szError, "\r\n", 1024);

	printf(szError);
	printf("\r\n\r\n");

	printSyntax();

	if (bPauseOnExit)
		_getche();

	exit(s16Code);
}
// Error()


// ************************************************************************************************
//
//	Function:	cleanTempFolder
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
void cleanTempFolder(char* szTempPath)
{
	char			szTemp[MAX_PATH];
	TCHAR			szTempW[MAX_PATH];
	WIN32_FIND_DATA fd;
	HRESULT			hr;
	HANDLE			hFind;

	StringCopy(szTemp, szTempPath, MAX_PATH);	
	StringAppendSlash(szTemp);
	StringCat(szTemp, "*.tmp", MAX_PATH);
	CHAR2TCHAR(szTempW, szTemp);

	hFind = FindFirstFile(szTempW, &fd);
	if (hFind != INVALID_HANDLE_VALUE)
	{
		do
		{
			StringCopy(szTemp, szTempPath, MAX_PATH);	
			StringAppendSlash(szTemp);
			CHAR2TCHAR(szTempW, szTemp);
			wcscat(szTempW, fd.cFileName);
			DeleteFile(szTempW);
			hr = FindNextFile(hFind, &fd);
		} 
		while (hr == S_FALSE);

		FindClose(hFind);
	}
}
// cleanTempFolder()


// ************************************************************************************************
//
//	Function:	_tmain
//
//	Usage:		Entry Point
//
//	Params:		
//
//	Returns:	
//
//	Notes:
//
// ************************************************************************************************
//
int _tmain(int argc, _TCHAR* argv[])
{
	TCHAR			szDeployableW[MAX_PATH] = L"";
	TCHAR			szZipW[MAX_PATH];
	TCHAR			szDestW[MAX_PATH];
	TCHAR			szTempW[MAX_PATH];
	TCHAR			szDestDriveW[MAX_PATH];	
	TCHAR			szVolW[MAX_PATH];
	TCHAR*			pS;
	TCHAR*			pD;
	char			szSrc[MAX_PATH];
	char			szDest[MAX_PATH];
	char			szTempPath[MAX_PATH];
	char			szTemp[MAX_PATH];
	char			szDestDrive[MAX_PATH];
	char			szExt[MAX_PATH];
	char			szEXE[MAX_PATH] = "";
	DeployHeaderDEF	header;
	DeployFooterDEF	footer;
	DWORD			dwRead;
	int32			n;
	int32			z;
	int32			s32ZipItems;
	uint32			u32CRC;
	uint32			u32Value;
	HZIP			hZip;
	ZIPENTRY		zipAll; 
	ZIPENTRY		zipItem;
	uint64			u64Extracted = 0;	
	uint64			u64FilePos;
	uint64			u64FileSize;
	uint16			u16DeployedFiles = 0;
	uint16			u16DeployedFolders = 0;
	uint32			u32Changes = 0;
	BOOL			bChange;
	BOOL			bInhibitChange;
	long			lFilePos;
	ZRESULT			zr;
	BOOL			bValue;
	char			szResult[100];
	BOOL			bSkip;
	HRESULT			hr;
//	TCHAR*			szDesktopW;
//	TCHAR			szLinkW[MAX_PATH];
//	IShellLink*		pSL;	
	uint32			u32CRCA;
	uint32			u32CRCB;
	
	printf("Deploy %s - Copyright (C) 2020 - Syntactics - ARJ\r\n\r\n", SZ_VERSION);

//	_getche();
	
	// Initialize COM
	//
	hr = CoInitialize(NULL);

	// Header and Footers must be the same size or the code is broke
	//
	if (sizeof(DeployHeaderDEF) != sizeof(DeployFooterDEF))
	{
		Error(1, "*** sizeof(DeployHeaderDEF)(%d) != sizeof(DeployFooterDEF)(%d).", sizeof(DeployHeaderDEF), sizeof(DeployFooterDEF));
	}

	// What Drive are we Executing from?
	//
	GetModuleFileName(NULL, szDestDriveW, MAX_PATH);
	szDestDriveW[2] = 0;
	u32Value = GetDriveType(szDestDriveW);
	if (u32Value == DRIVE_REMOVABLE)	// Locate first Fixed Drive
	{
		szDestDriveW[0] = 0;
		GetLogicalDriveStrings(MAX_PATH, szTempW);
		pS = szTempW;
		while (*pS && (szDestDriveW[0] == 0))
		{
			pD = szVolW;
			while (*pS)
				*pD++ = *pS++;
			*pD = 0;
			u32Value = GetDriveType(szVolW);
			if (u32Value == DRIVE_FIXED)
			{
				wcscpy(szDestDriveW, szVolW);
			}
			++pS;
		}
		szDestDriveW[wcslen(szDestDriveW) - 1] = 0;
	}
	TCHAR2CHAR(szDestDrive, szDestDriveW);	

	// Paths
	//
	TCHAR2CHAR(szSrc, argv[0]);
	StringCopy(szTempPath, szDestDrive, MAX_PATH);
	StringCat(szTempPath, "/Aethon/~Temp", MAX_PATH);
	FILE_MakeFolder(szTempPath);

	// Cleanup Temp Folder
	//
	cleanTempFolder(szTempPath);

	// Detect Deployable connected to us
	//	
	pFileIn = fopen(szSrc, "rb");
	if (pFileIn)
	{
		u64FilePos = FILE_GetSize(szSrc);		
		u64FilePos -= sizeof(DeployFooterDEF);
		lFilePos = (long)u64FilePos;
		fseek(pFileIn, lFilePos, SEEK_SET);
 		dwRead = fread(&footer, 1, sizeof(DeployFooterDEF), pFileIn);
		u32CRC = CRC32Buffer(0, (uint8*)&footer, sizeof(DeployFooterDEF) - sizeof(uint32));
		fclose(pFileIn);
		if ((dwRead == sizeof(DeployFooterDEF))
			&& (footer.u32Signature == DEPLOY_FOOTER_SIGNATURE)
			&& (footer.u32CRC == u32CRC))
		{
			bDeployableAttached = TRUE;
		}
		else
		{
			printf("'%s' does not have a Deployable attached.\r\n", szSrc);
		}
	}
	else
	{
		Error(1, "*** Unable to open '%s' to look for Deployable attachment.\r\n", szSrc);
	}

	// Command Line Arguments
	//
	n = 1;
	while (n < argc)
	{
		if (argv[n][0] == '-')
		{
			if ((argv[n][1] == 't') || (argv[n][1] == 'T'))
			{
				bTempFolder = TRUE;
			}
			else if ((argv[n][1] == 'p') || (argv[n][1] == 'P'))
			{
				bPauseOnExit = FALSE;
			}			
			else
			{
				Error(1, "*** Unrecognized switch '%s'\r\n", argv[n]);
			}
		}
		else if (szDeployableW[0] == 0)
		{
			wcscpy(szDeployableW, argv[n]);
			StringWToLinux(szDeployableW);
		}
		else
		{
			Error(1, "*** Unrecognized extra command line argument '%s'\r\n", argv[n]);
		}
		//printf("argv[%d]='%s'\r\n", n, argv[n]);
		++n;
	}

	// Verify we have something to do
	//
	if ((szDeployableW[0] == 0) && (bDeployableAttached == FALSE))
	{
		Error(1, "*** No Attachment and no Command-line argument\r\n");
	}

	printf("\r\n");
	
	// Standalone file (.deploy or a .exe under examination)
	//
	if (szDeployableW[0])
	{
		TCHAR2CHAR(szSrc, szDeployableW);
		StringToWindows(szSrc);
		printf("Deploying '%s' (command-line specified file)\r\n", szSrc);
		StringGetExt(szTemp, szSrc, EXT_LAST);
		if (StringEquals(szTemp, "exe"))	// .exe
		{
			pFileIn = fopen(szSrc, "rb");
			if (pFileIn)
			{
				u64FilePos = FILE_GetSize(szSrc);
				u64FilePos -= sizeof(DeployFooterDEF);
				lFilePos = (long)u64FilePos;
				fseek(pFileIn, lFilePos, SEEK_SET);
 				dwRead = fread(&footer, 1, sizeof(DeployFooterDEF), pFileIn);
				u32CRC = CRC32Buffer(0, (uint8*)&footer, sizeof(DeployFooterDEF) - sizeof(uint32));				
				if ((dwRead == sizeof(DeployFooterDEF))
					&& (footer.u32Signature == DEPLOY_FOOTER_SIGNATURE)
					&& (footer.u32CRC == u32CRC))
				{
					printf("Deploying '%s' (embedded file)\r\n", szSrc);
					fseek(pFileIn, footer.u32EndOfEXE, SEEK_SET);
					bDeployableAttached = TRUE;
				}
				else
				{
					fclose(pFileIn);
					Error(1, "*** '%s' does not have a Deployable attached.\r\n", szSrc);
				}
			}
		}
		else // .deployable
		{
			pFileIn = fopen(szSrc, "rb");
			if (pFileIn == NULL)
				Error(1, "*** Failed to open '%s'\r\n", szSrc);
		}
	}
	else if (bDeployableAttached)
	{
		TCHAR2CHAR(szSrc, argv[0]);
		printf("Deploying '%s' (embedded file)\r\n", szSrc);
		pFileIn = fopen(szSrc, "rb");
		if (pFileIn == NULL)
			Error(1, "*** Failed to open '%s'\r\n", szSrc);
		fseek(pFileIn, footer.u32EndOfEXE, SEEK_SET);
	}

	printf("\r\n");

	// Pull Payloads
	//
	n = 1;
	dwRead = 1;
	while (!feof(pFileIn) && dwRead)
	{
		// Read a Header
		//
		ZeroMemory(&header, sizeof(DeployHeaderDEF));
		dwRead = fread(&header, 1, sizeof(DeployHeaderDEF), pFileIn);
		u32CRC = CRC32Buffer(0, (uint8*)&header, sizeof(DeployHeaderDEF) - sizeof(uint32));

		// Footer Found (exe stub)
		//
		if (dwRead
			&& (dwRead == sizeof(DeployFooterDEF))
			&& (header.u32Signature == DEPLOY_FOOTER_SIGNATURE)
			&& (header.u32HeaderCRC == u32CRC))
		{
			dwRead = 0;	// We are done!
		}

		// Header Found
		//
		else if (dwRead
			&& (dwRead == sizeof(DeployHeaderDEF))
			&& (header.u32Signature == DEPLOY_HEADER_SIGNATURE)
			&& (header.u32HeaderCRC == u32CRC))
		{
			bChange = FALSE;
			bInhibitChange = FALSE;

			// Payload
			//
			switch (header.u16Flags & DEPLOY_FLAG_TYPE_MASK)
			{
				case DEPLOY_FLAG_FILE:

					StringCopy(szResult, "[OK]", 100);
					bSkip = FALSE;

					if (header.u16Flags & DEPLOY_FLAG_BACKUP)
					{
						StringCopy(szTemp, szDestDrive, MAX_PATH);
						StringCat(szTemp, header.szDestination, MAX_PATH);
						StringGetExt(szExt, szTemp, EXT_FIRST);
						StringTrimExt(szTemp, EXT_FIRST);
						StringCat(szTemp, ".~", MAX_PATH);
						StringCat(szTemp, szExt, MAX_PATH);					// Helios-1A.~Cfg
						FILE_Delete(szTemp);

						StringCopy(szDest, szDestDrive, MAX_PATH);
						StringCat(szDest, header.szDestination, MAX_PATH);	// Helios-1A.Cfg

						if (FILE_FileExists(szDest))
						{
							bInhibitChange = TRUE;
							FILE_Rename(szTemp, szDest);					// Helios-1A.Cfg => Helios-1A.~Cfg
						}
					}

					if (header.u16Flags & DEPLOY_FLAG_ZIP)
					{
						// Extract the Zipped file (to ~file.zip)
						//
						StringCopy(szDest, szTempPath, MAX_PATH);
						StringAppendSlash(szDest);
						StringCat(szDest, "~file.zip", MAX_PATH);
						if (ExtractFile(szDest, header.u64PackedSize, pFileIn))
						{
							u64FileSize = FILE_GetSize(szDest);

							// Unzip ~file.zip to ~file.unzip
							//
							CHAR2TCHAR(szZipW, szDest);
							hZip = OpenZip(szZipW, 0);
							zr = GetZipItem(hZip, -1, &zipAll);			// -1 gives overall information about the zipfile
							if (zr != ZR_OK)
								Error(1, "*** GetZipItem(-1) returned %d '%s'", zr, szDest);
							s32ZipItems = zipAll.index;
							for (z = 0; z < s32ZipItems; z++)
							{
								zr = GetZipItem(hZip, z, &zipItem);			// fetch individual details
								if (zr != ZR_OK)
									Error(1, "*** GetZipItem(%d) returned %d '%s'", z, zr, szDest);
								StringCopy(szDest, szTempPath, MAX_PATH);
								CHAR2TCHAR(szZipW, szDest);
								GetTempFileName(szZipW, L"unzip", 0, szZipW);
								StringWSwapChar(szDeployableW, PATH_SEP, '\\');
								TCHAR2CHAR(szDest, szZipW);
								zr = UnzipItem(hZip, z, szZipW);
								if (zr != ZR_OK)
									Error(1, "*** UnzipItem(%d) returned %d '%s'", z, zr, szDest);
							}
							zr = CloseZip(hZip);
							if (zr != ZR_OK)
								Error(1, "*** CloseZip() returned %d '%s'", zr, szDest);

							// Is the Unzipped file the Expected Length?
							//
							u64FileSize = FILE_GetSize(szDest);
							if (u64FileSize != header.u64FileSize)
								Error(1, "*** Unzipped() file '%s' (%d bytes) is not proper length (%d bytes)", header.szDestination, u64FileSize, header.u64FileSize);

							// Copy ~file.unzip to it's final destination
							//
							if (bTempFolder)
							{
								StringCopy(szDest, szTempPath, MAX_PATH);
								StringCat(szDest, header.szDestination, MAX_PATH);
							}
							else
							{
								StringCopy(szDest, szDestDrive, MAX_PATH);
								StringCat(szDest, header.szDestination, MAX_PATH);
							}

							// Make Destination Folder
							//
							StringCopy(szSrc, szDest, MAX_PATH);
							StringGetFilePath(szSrc, szSrc);
							if (FILE_PathExists(szSrc) == FALSE)
							{
								if (FILE_MakeFolder(szSrc) == FALSE)
								{
									Error(1, "*** MakeFolder(%s) - Failed", szSrc);
								}
								else
								{
									bChange = TRUE;
									++u16DeployedFolders;
								}
							}

							CHAR2TCHAR(szDestW, szDest);

							if (bSkip == FALSE)
							{
								// Copy File
								//
								if (FILE_FileExistsW(szDestW))
								{
									u32CRCA = FILE_CRC32W(szZipW);
									u32CRCB = FILE_CRC32W(szDestW);
									if (u32CRCA != u32CRCB)
										bChange = TRUE;
								}
								else if (bInhibitChange == FALSE)
								{
									bChange = TRUE;
								}
								u64FileSize = MyCopyFile(szZipW, szDestW);
								if (u64FileSize != header.u64FileSize)
								{
									wprintf(L"*** CopyFile(%s, %s) - Failed\r\n", szZipW, szDestW);
								}
								else
								{
									// Is the Copied file the Expected Length?
									//
									u64FileSize = FILE_GetSize(szDest);
									if (u64FileSize != header.u64FileSize)
									{
										printf("*** Unzipped() file '%s' (%llu bytes) is not proper length (%llu bytes)\r\n", header.szDestination, u64FileSize, header.u64FileSize);
									}
									else
									{
										++u16DeployedFiles;
										u64Extracted += header.u64FileSize;
									}
								}
							}
						}
						else
						{
							Error(1, "*** Failed to extract Zip file '%s'", header.szDestination);
						}
					}

					// Not Compressed
					//
					else
					{
						if (bTempFolder)
						{
							StringCopy(szDest, szTempPath, MAX_PATH);
							StringCat(szDest, header.szDestination, MAX_PATH);
						}
						else
						{
							StringCopy(szDest, szDestDrive, MAX_PATH);
							StringCat(szDest, header.szDestination, MAX_PATH);
						}

						u32CRCA = 0;
						if (FILE_FileExists(szDest))
							u32CRCA = FILE_CRC32(szDest);
						else
							bChange = TRUE;

						if (ExtractFile(szDest, header.u64PackedSize, pFileIn))
						{
							u64Extracted += header.u64FileSize;
							++u16DeployedFiles;
						}
						else
						{
							Error(1, "*** Failed to extract flat file '%s'", header.szDestination);
						}

						if (u32CRCA)
						{
							u32CRCB = FILE_CRC32(szDest);
							if (u32CRCA != u32CRCB)
								bChange = TRUE;
						}
					}

					// Learn what the EXE is for the Shortcut
					//
					StringGetExt(szExt, header.szDestination, EXT_LAST);
					if (StringEquals(szExt, "exe"))
					{
						StringGetEndOfPath(szEXE, header.szDestination);
					}
					
					printf("%03d ", n);

					if (bSkip == FALSE)
					{
						u32CRC = FILE_CRC32(szDest);
						if (u32CRC != header.u32FileCRC)
							StringCopy(szResult, "[CRC-FAIL]", 100);
					}

					StringPad(szResult, 12, ASCII_SPACE);
					printf(szResult);					
					StringWFormatMemory(szTempW, FILE_GetSize(szDest));
					TCHAR2CHAR(szTemp, szTempW);
					printf("%s (%s)", szDest, szTemp);
					if (bChange)
					{
						++u32Changes;
						printf(" *");
					}
					printf("\r\n");

					if ((bSkip == FALSE) && (u32CRC != header.u32FileCRC))
						Error(1, "*** File '%s' - Failed CRC", header.szDestination);

					break; // DEPLOY_FLAG_FILE

				case DEPLOY_FLAG_FOLDER:

					strcpy(szResult, "[OK]");

					if (bTempFolder)
					{
						StringCopy(szDest, szTempPath, MAX_PATH);
						StringCat(szDest, header.szDestination, MAX_PATH);
					}
					else
					{
						StringCopy(szDest, szDestDrive, MAX_PATH);
						StringCat(szDest, header.szDestination, MAX_PATH);
					}

					bValue = FILE_PathExists(szDest);
					if (bValue == FALSE)
					{
						bChange = TRUE;
						FILE_MakeFolder(szDest);
						bValue = FILE_PathExists(szDest);
						if (bValue == FALSE)
							strcpy(szResult, "[FAIL]");
						else
							++u16DeployedFolders;
					}

					printf("%03d ", n);
					StringPad(szResult, 12, ASCII_SPACE);
					printf(szResult);
					printf("%s", szDest);
					if (bChange)
					{
						++u32Changes;
						printf(" *");
					}
					printf("\r\n");

					if (bValue == FALSE)
						Error(1, "*** Folder '%s' - Failed to make Path", header.szDestination);

					break;

				case DEPLOY_FLAG_REGISTRY:
					// FIXME
					break;

				case DEPLOY_FLAG_MISSION:
					// FIXME
					break;

				default:
					Error(1, "*** Invalid Header Type (%d) @ %d\r\n", header.u16Flags & DEPLOY_FLAG_TYPE_MASK, ftell(pFileIn));
					break;

			} // switch
						
			// Expecting a Footer
			//
			dwRead = fread(&footer, 1, sizeof(DeployFooterDEF), pFileIn);
			u32CRC = CRC32Buffer(0, (uint8*)&footer, sizeof(DeployFooterDEF) - sizeof(uint32));
			if ((dwRead != sizeof(DeployFooterDEF))
				|| (footer.u32Signature != DEPLOY_FOOTER_SIGNATURE)
				|| (footer.u32CRC != u32CRC))
			{
				Error(1, "*** Invalid Footer @ %d\r\n", ftell(pFileIn));
			}

			++n;
		}
		else
		{
			Error(1, "Invalid Header @ %d\r\n", ftell(pFileIn));	// Error closes file
		}

	} // while

	// Close Deployable
	//
	fclose(pFileIn);

	StringWFormatMemory(szDestW, u64Extracted);
	TCHAR2CHAR(szDest, szDestW);
	printf("\r\n%d Files, %d Folders Deployed, %s (%d Changes)\r\n\r\nDone.\r\n", u16DeployedFiles, u16DeployedFolders, szDest, u32Changes);

	// Shortcut
#if 0
	if (szEXE[0])
	{
		hr = SHGetKnownFolderPath(FOLDERID_Desktop, 0, NULL, &szDesktopW);
		wcscpy(szLinkW, szDesktopW);
		wcscat(szLinkW, L"\\");
		CHAR2TCHAR(szTempW, footer.szDevice);
		wcscat(szLinkW, szTempW);
		wcscat(szLinkW, L".lnk");

		hr = CoCreateInstance(CLSID_ShellLink, NULL, CLSCTX_INPROC_SERVER, IID_IShellLink, (LPVOID*)&pSL);
		if (SUCCEEDED(hr))
		{
			IPersistFile* pPF;

			StringCopy(szTemp, "/M=\"", MAX_PATH);
			StringCat(szTemp, szDestDrive, MAX_PATH);
			StringCat(szTemp, "\\Aethon\\_Customers\\", MAX_PATH);
			StringCat(szTemp, footer.szCustomer, MAX_PATH);
			StringCat(szTemp, "\\", MAX_PATH);
			StringCat(szTemp, footer.szDevice, MAX_PATH);
			StringCat(szTemp, "\\", MAX_PATH);
			StringCat(szTemp, footer.szDevice, MAX_PATH);
			StringCat(szTemp, ".cfg", MAX_PATH);
			StringCat(szTemp, "\"", MAX_PATH);
			CHAR2TCHAR(szTempW, szTemp);
			pSL->SetArguments(szTempW);

			StringCopy(szTemp, "Location: ", MAX_PATH);
			StringCat(szTemp, szDestDrive, MAX_PATH);
			StringCat(szTemp, "\\Aethon\\_Customers\\", MAX_PATH);
			StringCat(szTemp, footer.szCustomer, MAX_PATH);
			StringCat(szTemp, "\\", MAX_PATH);
			StringCat(szTemp, footer.szDevice, MAX_PATH);
			CHAR2TCHAR(szTempW, szTemp);
			pSL->SetDescription(szTempW);

			//		pSL->SetHotkey 	

			StringCopy(szTemp, szDestDrive, MAX_PATH);
			StringCat(szTemp, "\\Aethon\\_Bin\\OdinWin.ico", MAX_PATH);
			CHAR2TCHAR(szTempW, szTemp);
			pSL->SetIconLocation(szTempW, 0);

			//		pSL->SetIDList(szTempW);

			StringCopy(szTemp, szDestDrive, MAX_PATH);
			StringCat(szTemp, "\\Aethon\\_Bin\\", MAX_PATH);
			StringCat(szTemp, szEXE, MAX_PATH);
			CHAR2TCHAR(szTempW, szTemp);
			pSL->SetPath(szTempW);

			//		pSL->SetRelativePath(szTempW);
			//		pSL->SetShowCmd 	

			StringCopy(szTemp, szDestDrive, MAX_PATH);
			StringCat(szTemp, "\\Aethon\\_Bin", MAX_PATH);
			CHAR2TCHAR(szTempW, szTemp);
			pSL->SetWorkingDirectory(szTempW);

			// Query IShellLink for the IPersistFile interface, used for saving the 
			// shortcut in persistent storage. 
			hr = pSL->QueryInterface(IID_IPersistFile, (LPVOID*)&pPF);
			if (SUCCEEDED(hr))
			{
				hr = pPF->Save(szLinkW, TRUE);
				pPF->Release();
			}
			pSL->Release();
		}
	}
#endif

	// Cleanup Temp Folder
	//
	cleanTempFolder(szTempPath);

	if (bPauseOnExit)
		_getche();

	return 0;
}
// _tmain()

// Deploy.cpp