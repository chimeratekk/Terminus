// ************************************************************************************************
//
//	Copyright (C) 2020 - Syntactics
//
//	File:		Process.cpp
//
//	Author:		A. Jones
//
//	Date:		3 July/2018
//
//	Brief:		
//
//	Notes:		This only supports one Process
//
// ************************************************************************************************

// *** I N C L U D E S ****************************************************************************

extern "C" {
	#include "Base.h"
	#include "Strings.h"
	#include "Utils.h"
};

#include "Process.h"


// ************************************************************************************************
// ***                                         CProcess                                         ***
// ************************************************************************************************

static uint32_t threadReadStdOut(void* vpThread);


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
//	Notes:		https://docs.microsoft.com/en-ca/windows/win32/procthread/creating-a-child-process-with-redirected-input-and-output?redirectedfrom=MSDN	
//
// ************************************************************************************************
//
CProcess::CProcess(ProcessCallbackFN pCallBack, char* szCommandLine, char* szOutputFile)
{
	BOOL					bResult = 0;
	STARTUPINFOA			si;
	PROCESS_INFORMATION		pi;
	SECURITY_ATTRIBUTES		sa;
	char					szCWD[MAX_PATH];

	// Init
	//
	this->pCallBack = pCallBack;
	this->pThreadStdOut = NULL;
	this->hStdOutRead = NULL;
	this->hStdOutWrite = NULL;
	this->hReadData = NULL;
	this->szOutFile[0] = 0;

	// Process Information
	//
	ZeroMemory(&pi, sizeof(PROCESS_INFORMATION));

	// Init Security Access
	//
	ZeroMemory(&sa, sizeof(SECURITY_ATTRIBUTES));
	sa.nLength = sizeof(SECURITY_ATTRIBUTES);
	sa.bInheritHandle = TRUE;
	sa.lpSecurityDescriptor = NULL;

	// Create a pipe for the child process's STDOUT
	//
	if (CreatePipe(&hStdOutRead, &hStdOutWrite, &sa, 0) == FALSE)
		return;

	// Ensure the read handle to the pipe for STDOUT is not inherited.
	//
	if (SetHandleInformation(hStdOutRead, HANDLE_FLAG_INHERIT, 0) == FALSE)
		return;

	// Out File
	//
	StringGetFilePath(szCWD, szOutputFile);
	StringCopy(this->szOutFile, szOutputFile);
	pFileOut = fopen(this->szOutFile, "wt");

	// --- Startup ----------------------------------------------

	// Init Startup Info
	//
	ZeroMemory(&si, sizeof(STARTUPINFOA));
	si.cb = sizeof(STARTUPINFOA);
	si.lpReserved = NULL;
	si.lpDesktop = NULL;
	si.lpTitle = NULL;
	si.dwX = 0;
	si.dwY = 0;
	si.dwXSize = 0;
	si.dwYSize = 0;
	si.dwXCountChars = 0;
	si.dwYCountChars = 0;
	si.dwFillAttribute = 0;
	si.dwFlags = STARTF_USESTDHANDLES | STARTF_USESHOWWINDOW;		// | STARTF_PREVENTPINNING | STARTF_USECOUNTCHARS | STARTF_USESHOWWINDOW | STARTF_FORCEOFFFEEDBACK
	si.wShowWindow = SW_HIDE;
	si.cbReserved2 = 0;
	si.lpReserved2 = NULL;
	si.hStdInput = NULL;//stdin;
	si.hStdOutput = hStdOutWrite;
	si.hStdError = hStdOutWrite;

	// --- Create Process ------------------------------------------

	// Create Process
	//
	bResult = CreateProcessA(
		NULL,					// [in, optional]      LPCSTR                lpApplicationName,
		szCommandLine,			// [in, out, optional] LPSTR                 lpCommandLine,
		NULL,					// [in, optional]      LPSECURITY_ATTRIBUTES lpProcessAttributes,
		NULL,					// [in, optional]      LPSECURITY_ATTRIBUTES lpThreadAttributes,
		TRUE,					// [in]                BOOL                  bInheritHandles,
		0,						// [in]                DWORD                 dwCreationFlags,			CREATE_NO_WINDOW
		NULL,					// [in, optional]      LPVOID                lpEnvironment,
		szCWD,					// [in, optional]      LPCSTR                lpCurrentDirectory,
		&si,					// [in]                LPSTARTUPINFOA        lpStartupInfo,
		&pi);					// [out]               LPPROCESS_INFORMATION lpProcessInformation
	if (bResult == FALSE)
		return;

	// Spawn StdOut Thread
	//
	pThreadStdOut = ThreadCreate("StdOut", 0, (ThreadFN)threadReadStdOut, (void*)this, NULL);
	ThreadSetEnabled(pThreadStdOut, TRUE);
	ThreadResume(pThreadStdOut);

	// Wait for Reading of StdOut to starve
	//
	while (ThreadEnabled(pThreadStdOut))
		Sleep(100);			

	ThreadExit(pThreadStdOut, 0);

	// Close Handles
	//
	if (this->pFileOut)
	{
		fflush(this->pFileOut);
		fclose(this->pFileOut);
	}
	CloseHandle(pi.hProcess);
	CloseHandle(pi.hThread);
	CloseHandle(hStdOutRead);
	CloseHandle(hStdOutWrite);
	
	if (pCallBack)
		pCallBack(this->szOutFile, 0);
}
// CProcess()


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
CProcess::~CProcess(void)
{
}
// ~CProcess()


// ************************************************************************************************
//
//	Function:	threadReadStdOut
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
static uint32_t threadReadStdOut(void* vpThread)
{
	#define BUFFER_SIZE	4096

	ThreadDEF*	pThread = (ThreadDEF*)vpThread;
	CProcess*	pProcess = NULL;
	BOOL		bSuccess = TRUE;
	DWORD		dwBytesRead = 1;
	DWORD		dwBytesAvail = 0;
	DWORD		dwBytesLeft = 0;
	CHAR		u8Buffer[BUFFER_SIZE];
	uint32_t	u32Now_ms;
	uint32_t	u32LastRead_ms = 0;
	uint32_t	u32Elapsed_ms;

	if (pThread == NULL)
		return 0;

	pProcess = (CProcess*)pThread->vpParameter1;
	if (pProcess == NULL)
		return 0;

	ThreadSetEnabled(pThread, TRUE);
	ThreadSetRunning(pThread, TRUE);
	while (ThreadEnabled(pThread))
	{
		u32Now_ms = GetTickCount();

		dwBytesRead = 0;
		dwBytesAvail = 0;
		dwBytesLeft = 0;
		bSuccess = PeekNamedPipe(pProcess->hStdOutRead, (void*)u8Buffer, BUFFER_SIZE, &dwBytesRead, &dwBytesAvail, &dwBytesLeft);
		if (bSuccess && dwBytesRead)
		{
			bSuccess = ReadFile(pProcess->hStdOutRead, u8Buffer, BUFFER_SIZE, &dwBytesRead, NULL);
			if (bSuccess && dwBytesRead)
			{
				if (pProcess->pFileOut)
					fwrite(u8Buffer, 1, dwBytesRead, pProcess->pFileOut);
				u32LastRead_ms = u32Now_ms;
			}
		}

		if (u32LastRead_ms)
		{
			u32Elapsed_ms = u32Now_ms - u32LastRead_ms;
			if (u32Elapsed_ms > 1000)
				ThreadSetEnabled(pThread, FALSE);
		}
		else
		{
			Sleep(100);
		}

	}
	ThreadSetRunning(pThread, FALSE);
		
	return 0;	// Don't ThreadExit() so outside can get Stattus of Thread
}
// threadReadStdOut()

// Process.cpp