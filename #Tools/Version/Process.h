// ************************************************************************************************
//
//	Copyright (C) 2020 - Syntactics
//
//	File:		Process.h
//
//	Author:		A. Jones
//
//	Date:		3 July/2018
//
//	Brief:		
//
//	Notes:		
//
// ************************************************************************************************

#if !defined(PROCESS_H__INCLUDED_)
#define PROCESS_H__INCLUDED_

// *** I N C L U D E S ****************************************************************************

//#include "stdafx.h"

extern "C" {
	#include "Base.h"
	#include "Thread.h"
}


// *** T Y P E D E F S ****************************************************************************

typedef	void (*ProcessCallbackFN)(char* szWorkFile, DWORD dwExitCode);


// ************************************************************************************************
// ***                                         CProcess                                         ***
// ************************************************************************************************

class CProcess
{
public:
							CProcess(ProcessCallbackFN pCallBack, char* szCommandLine, char* szOutputFile);
							~CProcess(void);
		
	ProcessCallbackFN		pCallBack;	
	ThreadDEF*				pThreadStdOut;
	HANDLE					hStdOutRead;
	HANDLE					hStdOutWrite;
	HANDLE					hReadData;
	char					szOutFile[MAX_PATH];
	FILE*					pFileOut;
};

#endif // PROCESS_H__INCLUDED_