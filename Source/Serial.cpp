// ************************************************************************************************
//
//	Copyright @ 2026 - ChimeraTekk (Syntactics)
//
//	File:		Serial.cpp
//
//	Author:		A. Jones
//
//	Date:		27 Nov/2026
//
//	Brief:		Serial UART Driver - one COM port, overlapped I/O, an RX and a TX Thread
//
//	Notes:		See Serial.hpp
//
//				The port is opened FILE_FLAG_OVERLAPPED so the RX Thread can sit in ReadFile()
//				while the TX Thread is in WriteFile(), and both can be woken by hStop.
//
//				COMMTIMEOUTS make ReadFile() return as soon as at least one byte has arrived,
//				or after SERIAL_READ_TIMEOUT_MS with nothing.
//
// ************************************************************************************************

// *** I N C L U D E S ****************************************************************************

#include "Project.hpp"
#include "Serial.hpp"
#include "Port.hpp"


// ************************************************************************************************
// ***                                       CSerial                                            ***
// ************************************************************************************************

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
//	Notes:		Nothing is opened until OpenFile()
//
// ************************************************************************************************
//
CSerial::CSerial(CPort* pPort)
{
	this->pPort = pPort;

	ZeroMemory(&this->tsConfig, sizeof(this->tsConfig));
	this->tsConfig.u32Baud = 115200;
	this->tsConfig.u8DataBits = 8;
	this->tsConfig.u8Parity = SERIAL_PARITY_NONE;
	this->tsConfig.u8StopBits = SERIAL_STOPBITS_1;
	this->tsConfig.u8Flow = SERIAL_FLOW_NONE;

	this->u64RxBytes = 0;
	this->u64TxBytes = 0;
	this->u32RxOverruns = 0;
	this->u32Errors = 0;

	this->hCOM = INVALID_HANDLE_VALUE;
	this->hStop = CreateEvent(NULL, TRUE, FALSE, NULL);
	this->hTxReady = CreateEvent(NULL, FALSE, FALSE, NULL);
	this->hRxDone = CreateEvent(NULL, TRUE, TRUE, NULL);
	this->hTxDone = CreateEvent(NULL, TRUE, TRUE, NULL);
	this->pThreadRx = NULL;
	this->pThreadTx = NULL;

	InitializeCriticalSection(&this->csRx);
	InitializeCriticalSection(&this->csTx);

	this->pu8Rx = (uint8_t*)malloc(SERIAL_RX_BUFFER_SIZE);
	this->pu8Tx = (uint8_t*)malloc(SERIAL_TX_BUFFER_SIZE);
	this->u32RxHead = this->u32RxTail = this->u32RxCount = 0;
	this->u32TxHead = this->u32TxTail = this->u32TxCount = 0;
}
// CSerial()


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
CSerial::~CSerial()
{
	Close();

	CloseHandle(hStop);
	CloseHandle(hTxReady);
	CloseHandle(hRxDone);
	CloseHandle(hTxDone);

	DeleteCriticalSection(&csRx);
	DeleteCriticalSection(&csTx);

	free(pu8Rx);
	free(pu8Tx);
}
// ~CSerial()


// ************************************************************************************************
//
//	Function:	OpenFile
//
//	Usage:		Open a COM port and start the RX and TX Threads
//
//	Params:		szPort		- "COM3", "COM12" or "\\.\COM12"
//				u32Baud		- 9600, 115200, ...
//				u8DataBits	- 5..8
//				u8Parity	- SERIAL_PARITY_xxx
//				u8StopBits	- SERIAL_STOPBITS_xxx
//				u8Flow		- SERIAL_FLOW_xxx
//
//	Returns:	TRUE when the port is open and both Threads are running
//
//	Notes:		Closes whatever was open first
//
// ************************************************************************************************
//
BOOL CSerial::OpenFile(const char* szPort, uint32_t u32Baud, uint8_t u8DataBits, uint8_t u8Parity, uint8_t u8StopBits, uint8_t u8Flow)
{
	char			szDevice[MAX_NAME + 8];
	char			szName[MAX_NAME + 8];
	DCB				dcb;
	COMMTIMEOUTS	cto;

	Close();

	if ((szPort == NULL) || (szPort[0] == 0) || (pu8Rx == NULL) || (pu8Tx == NULL))
		return FALSE;

	// 'n' -> 'N', and anything unknown is No parity / 1 stop bit
	//
	if ((u8Parity >= 'a') && (u8Parity <= 'z'))
		u8Parity = (uint8_t)(u8Parity - 'a' + 'A');
	switch (u8Parity)
	{
		case SERIAL_PARITY_ODD: case SERIAL_PARITY_EVEN: case SERIAL_PARITY_MARK: case SERIAL_PARITY_SPACE: break;
		default: u8Parity = SERIAL_PARITY_NONE; break;
	}
	if ((u8StopBits != SERIAL_STOPBITS_1_5) && (u8StopBits != SERIAL_STOPBITS_2))
		u8StopBits = SERIAL_STOPBITS_1;

	// Remember the Config (Open() re-uses it)
	//
	if (tsConfig.szPort != szPort)												// Open() passes our own copy
		StringNCopy(tsConfig.szPort, szPort, MAX_NAME);
	tsConfig.u32Baud = u32Baud;
	tsConfig.u8DataBits = u8DataBits;
	tsConfig.u8Parity = u8Parity;
	tsConfig.u8StopBits = u8StopBits;
	tsConfig.u8Flow = u8Flow;

	// COM10 and up only open as \\.\COM10, so always use that form
	//
	if (StringNCompare(szPort, "\\\\.\\", 4))
		StringNCopy(szDevice, szPort, sizeof(szDevice));
	else
		SPrintf(szDevice, "\\\\.\\%s", szPort);

	hCOM = CreateFileA(szDevice, GENERIC_READ | GENERIC_WRITE, 0, NULL, OPEN_EXISTING, FILE_FLAG_OVERLAPPED, NULL);
	if (hCOM == INVALID_HANDLE_VALUE)
	{
		LogPrintf(LOG_WARN, "Serial: %s failed to open (error %u)", szPort, GetLastError());
		return FALSE;
	}

	// Driver buffers
	//
	SetupComm(hCOM, SERIAL_RX_BUFFER_SIZE, SERIAL_TX_BUFFER_SIZE);

	// Line settings
	//
	ZeroMemory(&dcb, sizeof(dcb));
	dcb.DCBlength = sizeof(dcb);
	GetCommState(hCOM, &dcb);
	dcb.BaudRate = u32Baud;
	dcb.ByteSize = u8DataBits;
	switch (u8Parity)
	{
		case SERIAL_PARITY_ODD:		dcb.Parity = ODDPARITY;		break;
		case SERIAL_PARITY_EVEN:	dcb.Parity = EVENPARITY;	break;
		case SERIAL_PARITY_MARK:	dcb.Parity = MARKPARITY;	break;
		case SERIAL_PARITY_SPACE:	dcb.Parity = SPACEPARITY;	break;
		default:					dcb.Parity = NOPARITY;		break;
	}
	switch (u8StopBits)
	{
		case SERIAL_STOPBITS_1_5:	dcb.StopBits = ONE5STOPBITS;	break;
		case SERIAL_STOPBITS_2:		dcb.StopBits = TWOSTOPBITS;		break;
		default:					dcb.StopBits = ONESTOPBIT;		break;
	}
	dcb.fBinary = TRUE;
	dcb.fParity = (u8Parity != SERIAL_PARITY_NONE);
	dcb.fAbortOnError = FALSE;
	dcb.fNull = FALSE;
	dcb.fErrorChar = FALSE;
	dcb.fDsrSensitivity = FALSE;
	dcb.fOutxDsrFlow = FALSE;
	dcb.fDtrControl = DTR_CONTROL_ENABLE;
	dcb.fOutxCtsFlow = (u8Flow & SERIAL_FLOW_RTS_CTS) ? TRUE : FALSE;
	dcb.fRtsControl = (u8Flow & SERIAL_FLOW_RTS_CTS) ? RTS_CONTROL_HANDSHAKE : RTS_CONTROL_ENABLE;
	dcb.fOutX = (u8Flow & SERIAL_FLOW_XON_XOFF) ? TRUE : FALSE;
	dcb.fInX = (u8Flow & SERIAL_FLOW_XON_XOFF) ? TRUE : FALSE;
	dcb.XonChar = 0x11;
	dcb.XoffChar = 0x13;
	dcb.XonLim = 2048;
	dcb.XoffLim = 512;
	if (SetCommState(hCOM, &dcb) == FALSE)
	{
		LogPrintf(LOG_WARN, "Serial: %s rejected %u %u%c%s (error %u)", szPort, u32Baud, u8DataBits, u8Parity, (u8StopBits == SERIAL_STOPBITS_2) ? "2" : ((u8StopBits == SERIAL_STOPBITS_1_5) ? "1.5" : "1"), GetLastError());
		CloseHandle(hCOM);
		hCOM = INVALID_HANDLE_VALUE;
		return FALSE;
	}

	// ReadFile() returns as soon as there is at least one byte, or after SERIAL_READ_TIMEOUT_MS
	//
	cto.ReadIntervalTimeout = MAXDWORD;
	cto.ReadTotalTimeoutMultiplier = MAXDWORD;
	cto.ReadTotalTimeoutConstant = SERIAL_READ_TIMEOUT_MS;
	cto.WriteTotalTimeoutMultiplier = 0;
	cto.WriteTotalTimeoutConstant = 0;
	SetCommTimeouts(hCOM, &cto);

	PurgeComm(hCOM, PURGE_RXCLEAR | PURGE_TXCLEAR | PURGE_RXABORT | PURGE_TXABORT);

	// Fresh buffers and totals
	//
	Purge();
	u64RxBytes = 0;
	u64TxBytes = 0;
	u32RxOverruns = 0;
	u32Errors = 0;

	// Threads
	//
	ResetEvent(hStop);
	ResetEvent(hRxDone);
	ResetEvent(hTxDone);

	SPrintf(szName, "%s RX", szPort);
	pThreadRx = Thread_Create(szName, THREAD_PRI_ABOVE_NORMAL, (ThreadFN)CSerial::threadRx, (void*)this, NULL);
	SPrintf(szName, "%s TX", szPort);
	pThreadTx = Thread_Create(szName, THREAD_PRI_ABOVE_NORMAL, (ThreadFN)CSerial::threadTx, (void*)this, NULL);
	if ((pThreadRx == NULL) || (pThreadTx == NULL))
	{
		LogPrintf(LOG_FAIL, "Serial: %s no Threads left", szPort);
		if (pThreadRx == NULL)
			SetEvent(hRxDone);
		if (pThreadTx == NULL)
			SetEvent(hTxDone);
		Close();
		return FALSE;
	}
	Thread_Resume(pThreadRx);
	Thread_Resume(pThreadTx);

	LogPrintf(LOG_INFO, "Serial: %s open, %u %u%c%s", szPort, u32Baud, u8DataBits, u8Parity, (u8StopBits == SERIAL_STOPBITS_2) ? "2" : ((u8StopBits == SERIAL_STOPBITS_1_5) ? "1.5" : "1"));

	return TRUE;
}
// OpenFile()


// ************************************************************************************************
//
//	Function:	Open
//
//	Usage:		Re-open the port with the last Config given to OpenFile()
//
//	Params:
//
//	Returns:
//
//	Notes:
//
// ************************************************************************************************
//
BOOL CSerial::Open(void)
{
	if (tsConfig.szPort[0] == 0)
		return FALSE;

	return OpenFile(tsConfig.szPort, tsConfig.u32Baud, tsConfig.u8DataBits, tsConfig.u8Parity, tsConfig.u8StopBits, tsConfig.u8Flow);
}
// Open()


// ************************************************************************************************
//
//	Function:	Close
//
//	Usage:		Stop both Threads and close the port
//
//	Params:
//
//	Returns:	TRUE
//
//	Notes:		Safe to call when nothing is open. Whatever is still in the TX buffer is dropped.
//
// ************************************************************************************************
//
BOOL CSerial::Close(void)
{
	HANDLE	hDone[2];

	if (hCOM == INVALID_HANDLE_VALUE)
		return TRUE;

	// Wake both Threads (and abort any ReadFile() / WriteFile() in flight)
	//
	SetEvent(hStop);
	CancelIoEx(hCOM, NULL);

	hDone[0] = hRxDone;
	hDone[1] = hTxDone;
	if (WaitForMultipleObjects(2, hDone, TRUE, SERIAL_CLOSE_TIMEOUT_MS) != WAIT_OBJECT_0)
		LogPrintf(LOG_WARN, "Serial: %s Threads did not stop in time", tsConfig.szPort);

	pThreadRx = NULL;																// Thread_Exit() handed them back to the pool
	pThreadTx = NULL;

	CloseHandle(hCOM);
	hCOM = INVALID_HANDLE_VALUE;

	LogPrintf(LOG_INFO, "Serial: %s closed (RX %llu, TX %llu bytes)", tsConfig.szPort, u64RxBytes, u64TxBytes);

	return TRUE;
}
// Close()


// ************************************************************************************************
//
//	Function:	IsOpen
//
// ************************************************************************************************
//
BOOL CSerial::IsOpen(void)
{
	return (hCOM != INVALID_HANDLE_VALUE);
}
// IsOpen()


// ************************************************************************************************
//
//	Function:	Read
//
//	Usage:		Take bytes out of the RX buffer
//
//	Params:		pu8Dest		- Where to copy them
//				u32Max		- Size of pu8Dest
//
//	Returns:	Bytes copied (0 when nothing has arrived)
//
//	Notes:		Never blocks. Any Thread.
//
// ************************************************************************************************
//
uint32_t CSerial::Read(uint8_t* pu8Dest, uint32_t u32Max)
{
	uint32_t	u32Len;
	uint32_t	u32First;

	if ((pu8Dest == NULL) || (u32Max == 0))
		return 0;

	EnterCriticalSection(&csRx);

	u32Len = MIN(u32Max, u32RxCount);
	u32First = MIN(u32Len, SERIAL_RX_BUFFER_SIZE - u32RxTail);
	memcpy(pu8Dest, &pu8Rx[u32RxTail], u32First);
	memcpy(&pu8Dest[u32First], pu8Rx, u32Len - u32First);
	u32RxTail = (u32RxTail + u32Len) % SERIAL_RX_BUFFER_SIZE;
	u32RxCount -= u32Len;

	LeaveCriticalSection(&csRx);

	return u32Len;
}
// Read()


// ************************************************************************************************
//
//	Function:	Write
//
//	Usage:		Queue bytes for the TX Thread
//
//	Params:		pu8Src		- The bytes
//				u32Len		- How many
//
//	Returns:	Bytes queued (less than u32Len when the TX buffer is full, 0 when not open)
//
//	Notes:		Never blocks. Any Thread.
//
// ************************************************************************************************
//
uint32_t CSerial::Write(const uint8_t* pu8Src, uint32_t u32Len)
{
	uint32_t	u32First;

	if ((pu8Src == NULL) || (u32Len == 0) || (IsOpen() == FALSE))
		return 0;

	EnterCriticalSection(&csTx);

	u32Len = MIN(u32Len, SERIAL_TX_BUFFER_SIZE - u32TxCount);
	u32First = MIN(u32Len, SERIAL_TX_BUFFER_SIZE - u32TxHead);
	memcpy(&pu8Tx[u32TxHead], pu8Src, u32First);
	memcpy(pu8Tx, &pu8Src[u32First], u32Len - u32First);
	u32TxHead = (u32TxHead + u32Len) % SERIAL_TX_BUFFER_SIZE;
	u32TxCount += u32Len;

	LeaveCriticalSection(&csTx);

	if (u32Len)
		SetEvent(hTxReady);

	return u32Len;
}
// Write()


uint32_t CSerial::Write(const char* szText)
{
	return szText ? Write((const uint8_t*)szText, (uint32_t)strlen(szText)) : 0;
}
// Write()


// ************************************************************************************************
//
//	Function:	RxAvailable / TxPending
//
// ************************************************************************************************
//
uint32_t CSerial::RxAvailable(void)
{
	uint32_t u32Count;

	EnterCriticalSection(&csRx);
	u32Count = u32RxCount;
	LeaveCriticalSection(&csRx);

	return u32Count;
}
// RxAvailable()


uint32_t CSerial::TxPending(void)
{
	uint32_t u32Count;

	EnterCriticalSection(&csTx);
	u32Count = u32TxCount;
	LeaveCriticalSection(&csTx);

	return u32Count;
}
// TxPending()


// ************************************************************************************************
//
//	Function:	Purge
//
//	Usage:		Drop everything not yet Read() and not yet sent
//
// ************************************************************************************************
//
void CSerial::Purge(void)
{
	EnterCriticalSection(&csRx);
	u32RxHead = u32RxTail = u32RxCount = 0;
	LeaveCriticalSection(&csRx);

	EnterCriticalSection(&csTx);
	u32TxHead = u32TxTail = u32TxCount = 0;
	LeaveCriticalSection(&csTx);
}
// Purge()


// ************************************************************************************************
//
//	Function:	OnRead
//
//	Usage:		Called on the RX Thread with each chunk as it arrives (already in the RX buffer)
//
//	Params:		pu8Data		- The bytes
//				u32Len		- How many
//
//	Returns:
//
//	Notes:		Override it to watch the traffic live. Keep it quick, the RX Thread is waiting.
//
// ************************************************************************************************
//
void CSerial::OnRead(const uint8_t* pu8Data, uint32_t u32Len)
{
	if (pPort)
		pPort->Received(pu8Data, u32Len, NULL);										// A CBuffer on the Port's RX list (shared with CSocket)
}
// OnRead()


// ************************************************************************************************
//
//	Function:	Enumerate
//
//	Usage:		List the COM ports Windows knows about (HKLM\HARDWARE\DEVICEMAP\SERIALCOMM)
//
//	Params:		szPorts		- Filled with "COM1", "COM3", ...
//				u8Max		- Size of szPorts
//
//	Returns:	How many were found
//
//	Notes:		A port that is listed may still be in use by someone else
//
// ************************************************************************************************
//
uint8_t CSerial::Enumerate(char szPorts[][MAX_NAME], uint8_t u8Max)
{
	HKEY	hKey;
	DWORD	dwIndex = 0;
	char	szValueName[256];
	DWORD	dwNameLen;
	DWORD	dwDataLen;
	DWORD	dwType;
	uint8_t	u8Count = 0;

	if (RegOpenKeyExA(HKEY_LOCAL_MACHINE, "HARDWARE\\DEVICEMAP\\SERIALCOMM", 0, KEY_READ, &hKey) != ERROR_SUCCESS)
		return 0;

	while (u8Count < u8Max)
	{
		dwNameLen = sizeof(szValueName);
		dwDataLen = MAX_NAME - 1;
		if (RegEnumValueA(hKey, dwIndex++, szValueName, &dwNameLen, NULL, &dwType, (LPBYTE)szPorts[u8Count], &dwDataLen) != ERROR_SUCCESS)
			break;
		if (dwType == REG_SZ)
		{
			szPorts[u8Count][MIN(dwDataLen, (DWORD)(MAX_NAME - 1))] = 0;
			++u8Count;
		}
	}

	RegCloseKey(hKey);

	return u8Count;
}
// Enumerate()


// ************************************************************************************************
//
//	Function:	threadRx / threadTx
//
//	Usage:		Thread entry points - vpThread is the Thread_t, vpParameter1 is the CSerial
//
// ************************************************************************************************
//
uint32_t CSerial::threadRx(void* vpThread)
{
	Thread_t*	pThread = (Thread_t*)vpThread;
	CSerial*	pSerial = (CSerial*)pThread->vpParameter1;

	pSerial->RxLoop();

	SetEvent(pSerial->hRxDone);

	return Thread_Exit(pThread, THREAD_EXIT_OK);
}
// threadRx()


uint32_t CSerial::threadTx(void* vpThread)
{
	Thread_t*	pThread = (Thread_t*)vpThread;
	CSerial*	pSerial = (CSerial*)pThread->vpParameter1;

	pSerial->TxLoop();

	SetEvent(pSerial->hTxDone);

	return Thread_Exit(pThread, THREAD_EXIT_OK);
}
// threadTx()


// ************************************************************************************************
//
//	Function:	RxLoop
//
//	Usage:		The RX Thread - ReadFile() into the RX buffer until hStop
//
//	Params:
//
//	Returns:
//
//	Notes:		When the RX buffer is full the oldest bytes make room (the Port's CBuffers have them all)
//
// ************************************************************************************************
//
void CSerial::RxLoop(void)
{
	OVERLAPPED	ov;
	HANDLE		hWait[2];
	DWORD		dwRead;
	DWORD		dwWait;
	uint32_t	u32Keep;
	uint32_t	u32First;
	uint8_t*	pu8Chunk;

	pu8Chunk = (uint8_t*)malloc(SERIAL_CHUNK_SIZE);								// Thread stacks are small
	if (pu8Chunk == NULL)
		return;

	ZeroMemory(&ov, sizeof(ov));
	ov.hEvent = CreateEvent(NULL, TRUE, FALSE, NULL);
	hWait[0] = hStop;
	hWait[1] = ov.hEvent;

	while (WaitForSingleObject(hStop, 0) != WAIT_OBJECT_0)
	{
		// Read (returns with >= 1 byte, or none after SERIAL_READ_TIMEOUT_MS)
		//
		dwRead = 0;
		ResetEvent(ov.hEvent);
		if (ReadFile(hCOM, pu8Chunk, SERIAL_CHUNK_SIZE, &dwRead, &ov) == FALSE)
		{
			if (GetLastError() != ERROR_IO_PENDING)
			{
				CheckLineErrors();
				Sleep(10);															// eg. USB adapter pulled - don't spin
				continue;
			}

			dwWait = WaitForMultipleObjects(2, hWait, FALSE, INFINITE);
			if (dwWait != (WAIT_OBJECT_0 + 1))										// Stop
			{
				CancelIoEx(hCOM, &ov);
				GetOverlappedResult(hCOM, &ov, &dwRead, TRUE);
				break;
			}
			if (GetOverlappedResult(hCOM, &ov, &dwRead, FALSE) == FALSE)
			{
				CheckLineErrors();
				continue;
			}
		}

		if (dwRead == 0)
			continue;

		// Into the RX buffer
		//
		// Into the RX buffer for Read(). Nothing may be reading it (the Port keeps its own CBuffers
		// from OnRead()), so when it's full the oldest bytes make room - that's not a lost byte.
		//
		EnterCriticalSection(&csRx);
		u32Keep = MIN((uint32_t)dwRead, (uint32_t)SERIAL_RX_BUFFER_SIZE);
		if (u32Keep > SERIAL_RX_BUFFER_SIZE - u32RxCount)
		{
			uint32_t u32Drop = u32Keep - (SERIAL_RX_BUFFER_SIZE - u32RxCount);
			u32RxTail = (u32RxTail + u32Drop) % SERIAL_RX_BUFFER_SIZE;
			u32RxCount -= u32Drop;
		}
		u32First = MIN(u32Keep, SERIAL_RX_BUFFER_SIZE - u32RxHead);
		memcpy(&pu8Rx[u32RxHead], &pu8Chunk[dwRead - u32Keep], u32First);
		memcpy(pu8Rx, &pu8Chunk[dwRead - u32Keep + u32First], u32Keep - u32First);
		u32RxHead = (u32RxHead + u32Keep) % SERIAL_RX_BUFFER_SIZE;
		u32RxCount += u32Keep;
		LeaveCriticalSection(&csRx);

		u64RxBytes += dwRead;

		OnRead(pu8Chunk, dwRead);
		CheckLineErrors();															// Real overruns (UART / driver) are counted here
	}

	CloseHandle(ov.hEvent);
	free(pu8Chunk);
}
// RxLoop()


// ************************************************************************************************
//
//	Function:	TxLoop
//
//	Usage:		The TX Thread - wait for Write(), then WriteFile() the TX buffer until hStop
//
//	Params:
//
//	Returns:
//
//	Notes:
//
// ************************************************************************************************
//
void CSerial::TxLoop(void)
{
	OVERLAPPED	ov;
	HANDLE		hWait[2];
	DWORD		dwWritten;
	DWORD		dwWait;
	uint32_t	u32Len;
	uint32_t	u32First;
	uint8_t*	pu8Chunk;
	BOOL		bStop = FALSE;

	pu8Chunk = (uint8_t*)malloc(SERIAL_CHUNK_SIZE);
	if (pu8Chunk == NULL)
		return;

	ZeroMemory(&ov, sizeof(ov));
	ov.hEvent = CreateEvent(NULL, TRUE, FALSE, NULL);

	while (bStop == FALSE)
	{
		// Wait for Write() (or Stop)
		//
		hWait[0] = hStop;
		hWait[1] = hTxReady;
		if (WaitForMultipleObjects(2, hWait, FALSE, INFINITE) != (WAIT_OBJECT_0 + 1))
			break;

		// Send until the TX buffer is empty
		//
		for (;;)
		{
			EnterCriticalSection(&csTx);
			u32Len = MIN(u32TxCount, (uint32_t)SERIAL_CHUNK_SIZE);
			u32First = MIN(u32Len, SERIAL_TX_BUFFER_SIZE - u32TxTail);
			memcpy(pu8Chunk, &pu8Tx[u32TxTail], u32First);
			memcpy(&pu8Chunk[u32First], pu8Tx, u32Len - u32First);
			u32TxTail = (u32TxTail + u32Len) % SERIAL_TX_BUFFER_SIZE;
			u32TxCount -= u32Len;
			LeaveCriticalSection(&csTx);

			if (u32Len == 0)
				break;

			dwWritten = 0;
			ResetEvent(ov.hEvent);
			if (WriteFile(hCOM, pu8Chunk, u32Len, &dwWritten, &ov) == FALSE)
			{
				if (GetLastError() != ERROR_IO_PENDING)
				{
					CheckLineErrors();
					continue;
				}

				hWait[0] = hStop;
				hWait[1] = ov.hEvent;
				dwWait = WaitForMultipleObjects(2, hWait, FALSE, INFINITE);
				if (dwWait != (WAIT_OBJECT_0 + 1))									// Stop
				{
					CancelIoEx(hCOM, &ov);
					GetOverlappedResult(hCOM, &ov, &dwWritten, TRUE);
					bStop = TRUE;
					break;
				}
				if (GetOverlappedResult(hCOM, &ov, &dwWritten, FALSE) == FALSE)
					CheckLineErrors();
			}

			u64TxBytes += dwWritten;
		}
	}

	CloseHandle(ov.hEvent);
	free(pu8Chunk);
}
// TxLoop()


// ************************************************************************************************
//
//	Function:	CheckLineErrors
//
//	Usage:		Clear (and count) framing / parity / overrun errors so I/O can carry on
//
// ************************************************************************************************
//
void CSerial::CheckLineErrors(void)
{
	DWORD	dwErrors = 0;
	COMSTAT	cs;

	if (ClearCommError(hCOM, &dwErrors, &cs) && dwErrors)
	{
		if (dwErrors & (CE_RXOVER | CE_OVERRUN))
			++u32RxOverruns;														// Bytes really lost - the UART or the driver's buffer
		if (dwErrors & ~(CE_RXOVER | CE_OVERRUN))
			++u32Errors;
		if (dwErrors & CE_RXOVER)		LogPrintf(LOG_WARN, "Serial: %s driver RX buffer overflow", tsConfig.szPort);
		if (dwErrors & CE_OVERRUN)		LogPrintf(LOG_WARN, "Serial: %s UART overrun", tsConfig.szPort);
		if (dwErrors & CE_FRAME)		LogPrintf(LOG_WARN, "Serial: %s framing error", tsConfig.szPort);
		if (dwErrors & CE_RXPARITY)		LogPrintf(LOG_WARN, "Serial: %s parity error", tsConfig.szPort);
		if (dwErrors & CE_BREAK)		LogPrintf(LOG_INFO, "Serial: %s break", tsConfig.szPort);
	}
}
// CheckLineErrors()

// Serial.cpp
