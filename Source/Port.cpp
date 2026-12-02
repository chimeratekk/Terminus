// ************************************************************************************************
//
//	Copyright @ 2026 - ChimeraTekk (Syntactics)
//
//	File:		Port.cpp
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

// *** I N C L U D E S ****************************************************************************

#include "Port.hpp"

// ************************************************************************************************
// ***                                        CPort                                             ***
// ************************************************************************************************

CPort* CPort::pPorts = NULL;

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
//	Notes:
//
// ************************************************************************************************
//
CPort::CPort(uint32_t u32Flags)
{
	this->u32Flags = u32Flags;
	this->szLogicalName[0] = 0;			// Name of Port "STDIO:", "COM1:", "SOK1:"
	this->szPhysicalName[0] = 0;		// Name of Resource "COM1:", "/dev/ttyAMA0"
	this->pRXHead = NULL;
	this->pRXTail = NULL;
	InitializeCriticalSection(&this->csRX);
	this->pSerial = NULL;
	this->pSocket = NULL;
	this->pTelnet = NULL;
	this->pNext = NULL;
	this->bPaused = FALSE;
	this->u64Dropped = 0;
	this->bCaptureTx = FALSE;
	this->pLog = NULL;
	this->szLog[0] = 0;

	switch (u32Flags &  PORT_FLAG_TYPE_MASK)
	{
		case PORT_FLAG_TYPE_SERIAL:
			this->pSerial = new CSerial(this);
			break;

		case PORT_FLAG_TYPE_SOK:
			this->pSocket = new CSocket(this);
			break;

		default:
			break;
	}

	
}
// CPort()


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
CPort::~CPort()
{
	delete this->pSerial;															// Their destructors close them
	delete this->pSocket;
	delete this->pTelnet;
	StopLog();
	ClearCapture();
	DeleteCriticalSection(&this->csRX);
}
// ~CPort()


// Port.cpp


// ************************************************************************************************
//
//	Function:	CreateSerialPort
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
CPort* CPort::CreateSerialPort(const char* szCOMPort, uint32_t u32Baud, char cParity, uint8_t u8DataBits, uint8_t u8StopBits)
{
	CPort* pPort = NULL;
	uint8_t	u8Pid = 0;
	// Create a Serial Port
	//
	pPort = new CPort(PORT_FLAG_TYPE_SERIAL);
	if ((pPort == NULL) || (pPort->pSerial == NULL))
		return NULL;

	// Logical Name is the Port Name (COM1:, COM2:, etc)
	//
	CPort* pP = CPort::pPorts;
	while (pP)
	{
		if ((pP->u32Flags & PORT_FLAG_TYPE_MASK) == PORT_FLAG_TYPE_SERIAL)
			++u8Pid;
		pP = pP->pNext;
	}
	SPrintf(pPort->szLogicalName, "COM%d:", u8Pid + 1);

	// Physical Name is the Resource (COM1:, /dev/ttyAMA0, etc)
	//
	strcpy(pPort->szPhysicalName, szCOMPort);

	// Setup Serial Port
	//
	pPort->pSerial->tsConfig.u32Baud = u32Baud;
	pPort->pSerial->tsConfig.u8Parity = cParity;
	pPort->pSerial->tsConfig.u8DataBits = u8DataBits;
	pPort->pSerial->tsConfig.u8StopBits = u8StopBits;

	// On the list of Ports (it numbers the next one)
	//
	if (CPort::pPorts == NULL)
		CPort::pPorts = pPort;
	else
	{
		for (pP = CPort::pPorts; pP->pNext; pP = pP->pNext)
			;
		pP->pNext = pPort;
	}

	return pPort;
}
// CreateSerialPort()

// ************************************************************************************************
//
//	Function:	CreateSocketPort
//
//	Usage:		A Port on an Ethernet socket - UDP, Multicast, TCP Client or TCP Server
//
//	Params:		u8SokType		- SOCKET_xxx (the same values as CONNECTION_SOK_xxx)
//				szLocalAddress	- Adapter to use ("" / "0.0.0.0" = any)
//				u16LocalPort	- Local port (a Server's, or UDP / Multicast's listening port)
//				szRemoteAddress	- Remote name / IP (Multicast: the group)
//				u16RemotePort	- Remote port
//
//	Returns:	The Port (not opened yet), NULL if it can't be made
//
//	Notes:		Logical name SOKn:, physical name what it is ("UDP :5000", "TCP 10.0.0.5:23" ...)
//
// ************************************************************************************************
//
CPort* CPort::CreateSocketPort(uint8_t u8SokType, const char* szLocalAddress, uint16_t u16LocalPort, const char* szRemoteAddress, uint16_t u16RemotePort)
{
	CPort*	pPort;
	CPort*	pP;
	uint8_t	u8Pid = 0;

	pPort = new CPort(PORT_FLAG_TYPE_SOK);
	if ((pPort == NULL) || (pPort->pSocket == NULL))
		return NULL;

	for (pP = CPort::pPorts; pP; pP = pP->pNext)
		if ((pP->u32Flags & PORT_FLAG_TYPE_MASK) == PORT_FLAG_TYPE_SOK)
			++u8Pid;
	SPrintf(pPort->szLogicalName, "SOK%d:", u8Pid + 1);

	pPort->pSocket->tsConfig.u8Type = u8SokType;
	strncpy_s(pPort->pSocket->tsConfig.szLocalAddress, sizeof(pPort->pSocket->tsConfig.szLocalAddress), szLocalAddress ? szLocalAddress : "", _TRUNCATE);
	pPort->pSocket->tsConfig.u16LocalPort = u16LocalPort;
	strncpy_s(pPort->pSocket->tsConfig.szRemoteAddress, sizeof(pPort->pSocket->tsConfig.szRemoteAddress), szRemoteAddress ? szRemoteAddress : "", _TRUNCATE);
	pPort->pSocket->tsConfig.u16RemotePort = u16RemotePort;
	pPort->pSocket->tsConfig.u8TTL = 1;

	switch (u8SokType)
	{
		case SOCKET_TCP_CLIENT:	sprintf_s(pPort->szPhysicalName, sizeof(pPort->szPhysicalName), "TCP %s:%u", pPort->pSocket->tsConfig.szRemoteAddress, (unsigned)u16RemotePort);	break;
		case SOCKET_TCP_SERVER:	sprintf_s(pPort->szPhysicalName, sizeof(pPort->szPhysicalName), "TCP :%u", (unsigned)u16LocalPort);											break;
		case SOCKET_MULTICAST:	sprintf_s(pPort->szPhysicalName, sizeof(pPort->szPhysicalName), "MCAST %s", pPort->pSocket->tsConfig.szRemoteAddress);						break;
		default:				sprintf_s(pPort->szPhysicalName, sizeof(pPort->szPhysicalName), "UDP :%u", (unsigned)u16LocalPort);											break;
	}

	// On the list of Ports (it numbers the next one)
	//
	if (CPort::pPorts == NULL)
		CPort::pPorts = pPort;
	else
	{
		for (pP = CPort::pPorts; pP->pNext; pP = pP->pNext)
			;
		pP->pNext = pPort;
	}

	return pPort;
}
// CreateSocketPort()


// ************************************************************************************************
//
//	Function:	CreateSnapshotPort
//
//	Usage:		A Port with no driver - just a capture, filled with Inject() (Break Out Selection)
//
//	Params:		szDescribe	- Its physical name ("COM6 00000010-0000002F")
//
// ************************************************************************************************
//
CPort* CPort::CreateSnapshotPort(const char* szDescribe)
{
	CPort*	pPort = new CPort(PORT_FLAG_TYPE_UNDEFINED | PORT_FLAG_IN_USE);
	CPort*	pP;
	uint8_t	u8Pid = 0;

	for (pP = CPort::pPorts; pP; pP = pP->pNext)
		if (pP->IsSnapshot())
			++u8Pid;
	SPrintf(pPort->szLogicalName, "BLK%d:", u8Pid + 1);
	strncpy_s(pPort->szPhysicalName, sizeof(pPort->szPhysicalName), szDescribe ? szDescribe : "", _TRUNCATE);

	if (CPort::pPorts == NULL)
		CPort::pPorts = pPort;
	else
	{
		for (pP = CPort::pPorts; pP->pNext; pP = pP->pNext)
			;
		pP->pNext = pPort;
	}
	return pPort;
}
// CreateSnapshotPort()


// ************************************************************************************************
//
//	Function:	Inject
//
//	Usage:		Add bytes to the capture as they were captured somewhere else - their time,
//				direction and sender kept (a snapshot's CBuffers line up with the original's)
//
// ************************************************************************************************
//
void CPort::Inject(const uint8_t* pu8Data, uint32_t u32Len, uint64_t u64Timestamp_us, uint8_t u8Dir, const SOCKADDR_IN* ptsFrom)
{
	if ((pu8Data == NULL) || (u32Len == 0))
		return;
	Append(pu8Data, u32Len, ptsFrom, u8Dir, u64Timestamp_us);
}
// Inject()


// ************************************************************************************************
//
//	Function:	Received
//
//	Usage:		The RX Thread of a CSerial / CSocket hands over what just arrived
//
//	Params:		pu8Data		- The bytes (a partial frame, a datagram, whatever one read gave)
//				u32Len		- How many
//				ptsFrom		- Who sent them (Ethernet), NULL for Serial
//
//	Notes:		Becomes a CBuffer on the end of the RX list, numbered (u64Sequence) and placed
//				(u64Offset) after the one before. Built outside the lock, linked under it.
//
// ************************************************************************************************
//
void CPort::Received(const uint8_t* pu8Data, uint32_t u32Len, const SOCKADDR_IN* ptsFrom)
{
	if ((pu8Data == NULL) || (u32Len == 0))
		return;

	if (bPaused)
		u64Dropped += u32Len;
	else
		Append(pu8Data, u32Len, ptsFrom, BUFFER_DIR_RX);

	// Telnet: answer what the far end negotiates (the bytes stay as they came - the Terminal view hides them)
	//
	if (pTelnet)
		pTelnet->Received(pu8Data, u32Len);
}
// Received()


// ************************************************************************************************
//
//	Function:	Append
//
//	Usage:		A new CBuffer on the end of the capture (and the log, if one's open)
//
//	Notes:		RX Thread for received bytes, the UI for captured TX
//
// ************************************************************************************************
//
void CPort::Append(const uint8_t* pu8Data, uint32_t u32Len, const SOCKADDR_IN* ptsFrom, uint8_t u8Dir, uint64_t u64Timestamp_us)
{
	CBuffer* pBuffer = new CBuffer((uint8_t*)pu8Data, u32Len);

	if (ptsFrom)
		pBuffer->tsRemote = *ptsFrom;
	pBuffer->u8Dir = u8Dir;
	if (u64Timestamp_us)
		pBuffer->u64Timestamp_us = u64Timestamp_us;										// Inject() - when it really arrived

	LockRX();
	pBuffer->u64Sequence = pRXTail ? (pRXTail->u64Sequence + 1) : 0;
	pBuffer->u64Offset = pRXTail ? (pRXTail->u64Offset + pRXTail->u64Bytes) : 0;
	if (pRXTail == NULL)
	{
		pRXHead = pBuffer;
		pRXTail = pBuffer;
	}
	else
	{
		pBuffer->pPrev = pRXTail;
		pRXTail->pNext = pBuffer;
		pRXTail = pBuffer;
	}
	if (pLog)
	{
		fwrite(pu8Data, 1, u32Len, pLog);
		fflush(pLog);
	}
	UnlockRX();
}
// Append()


// ************************************************************************************************
//
//	Function:	ClearCapture / CapturedBytes
//
//	Usage:		Throw away everything captured (offsets start at 0 again); how much there is
//
//	Notes:		Anything holding a CBuffer* into the list (the Canvas windows) must let go first
//
// ************************************************************************************************
//
void CPort::ClearCapture(void)
{
	CBuffer* pB;

	LockRX();
	pB = pRXHead;
	pRXHead = NULL;
	pRXTail = NULL;
	u64Dropped = 0;
	UnlockRX();

	while (pB)
	{
		CBuffer* pNextB = pB->pNext;
		delete pB;
		pB = pNextB;
	}
}

uint64_t CPort::CapturedBytes(void)
{
	uint64_t u64 = 0;

	LockRX();
	if (pRXTail)
		u64 = pRXTail->u64Offset + pRXTail->u64Bytes;
	UnlockRX();
	return u64;
}
// ClearCapture() / CapturedBytes()


// ************************************************************************************************
//
//	Function:	StartLog / StopLog
//
//	Usage:		Log to File - every byte captured from now on is appended to szSpec as it arrives
//
// ************************************************************************************************
//
BOOL CPort::StartLog(const char* szSpec)
{
	FILE* pFile = NULL;

	StopLog();
	if ((szSpec == NULL) || (fopen_s(&pFile, szSpec, "ab") != 0) || (pFile == NULL))
		return FALSE;

	LockRX();
	pLog = pFile;
	strncpy_s(szLog, sizeof(szLog), szSpec, _TRUNCATE);
	UnlockRX();
	LogPrintf(LOG_INFO, "Port %s: logging to '%s'", szLogicalName, szSpec);
	return TRUE;
}

void CPort::StopLog(void)
{
	FILE* pFile;

	LockRX();
	pFile = pLog;
	pLog = NULL;
	UnlockRX();
	if (pFile)
	{
		fclose(pFile);
		LogPrintf(LOG_INFO, "Port %s: log '%s' closed", szLogicalName, szLog);
	}
}
// StartLog() / StopLog()


// ************************************************************************************************
//
//	Function:	Open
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
BOOL CPort::Open(void)
{
	switch (u32Flags & PORT_FLAG_TYPE_MASK)
	{
		case PORT_FLAG_TYPE_SERIAL:
			if (this->pSerial)
			{
				if (this->pSerial->OpenFile(
					this->szPhysicalName, 
					this->pSerial->tsConfig.u32Baud, 
					this->pSerial->tsConfig.u8DataBits, 
					this->pSerial->tsConfig.u8Parity, 
					this->pSerial->tsConfig.u8StopBits))
				{
					this->u32Flags |= PORT_FLAG_OPEN;
					return TRUE;
				}
			}
			break;

		case PORT_FLAG_TYPE_SOK:
			if (this->pSocket && this->pSocket->Open())
			{
				this->u32Flags |= PORT_FLAG_OPEN;
				if (this->pTelnet)
					this->pTelnet->Announce();											// UDP: so Rival's Shell signs on
				return TRUE;
			}
			break;

		default:
			break;
	}

	return FALSE;
}
// Open()


// ************************************************************************************************
//
//	Function:	Close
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
BOOL CPort::Close(void)
{
	switch (u32Flags & PORT_FLAG_TYPE_MASK)
	{
		case PORT_FLAG_TYPE_SERIAL:
			if (this->pSerial)
			{
				if (this->pSerial->Close())
				{
					this->u32Flags &= ~PORT_FLAG_OPEN;
					return TRUE;
				}
			}
			break;

		case PORT_FLAG_TYPE_SOK:
			if (this->pSocket && this->pSocket->Close())
			{
				this->u32Flags &= ~PORT_FLAG_OPEN;
				return TRUE;
			}
			break;

		default:
			break;
	}

	return FALSE;
}
// Close()


// ************************************************************************************************
//
//	Function:	Write
//
//	Usage:		Queue bytes for transmission on whichever driver the Port has
//
//	Returns:	The bytes queued (0 if the Port isn't open)
//
// ************************************************************************************************
//
uint32_t CPort::Write(const uint8_t* pu8Data, uint32_t u32Len)
{
	if (!(u32Flags & PORT_FLAG_OPEN) || (pu8Data == NULL) || (u32Len == 0))
		return 0;

	uint32_t u32Queued = 0;

	if (pSerial)
		u32Queued = pSerial->Write(pu8Data, u32Len);
	else if (pSocket)
		u32Queued = pSocket->Write(pu8Data, u32Len);

	if (u32Queued && bCaptureTx && !bPaused)
		Append(pu8Data, u32Queued, NULL, BUFFER_DIR_TX);					// The windows show it, marked TX

	return u32Queued;
}
// Write()


// ************************************************************************************************
//
//	Function:	EnableTelnet
//
//	Usage:		Telnet on / off - the Connection's Telnet tick (as PORT_EnableTelnet() in Rival)
//
//	Params:		bEnable		- TRUE: PORT_FLAG_TELNET, and a CTelnet answers the far end's
//							  negotiation; FALSE: neither
//
//	Notes:		Before Open(), so the CTelnet can announce us
//
// ************************************************************************************************
//
void CPort::EnableTelnet(BOOL bEnable)
{
	if (bEnable)
	{
		u32Flags |= PORT_FLAG_TELNET;
		if (pTelnet == NULL)
			pTelnet = new CTelnet(this);
	}
	else
	{
		u32Flags &= ~PORT_FLAG_TELNET;
		delete pTelnet;
		pTelnet = NULL;
	}
}
// EnableTelnet()


// Port.cpp


