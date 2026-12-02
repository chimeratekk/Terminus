// ************************************************************************************************
//
//	Copyright:  ChimeraTekk (Syntactics) @ 2026
//
//	File:		Port.h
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

#pragma once

// *** I N C L U D E S ****************************************************************************

extern "C" {
	#include "Base.h"
};

#include "Buffer.hpp"
#include "Serial.hpp"
#include "Socket.hpp"
#include "Telnet.hpp"


// *** D E F I N E S ******************************************************************************

// Port Flags (Same as Port.h)
//
#define	PORT_FLAG_NONE					0x00000000UL	// ---
#define	PORT_FLAG_IN_USE				0x00000001UL	// Port is Created
#define	PORT_FLAG_TELNET				0x00000002UL	// Uses Telnet
#define	PORT_FLAG_OPEN					0x00000004UL	// Port is Open

#define	PORT_FLAG_TYPE_UNDEFINED		0x00000000UL	// Undefined/Unknown
#define	PORT_FLAG_TYPE_STDIO			0x00000010UL	// Stdin/Stdout
#define	PORT_FLAG_TYPE_SERIAL			0x00000020UL	// Serial (COM1..COMx)
#define	PORT_FLAG_TYPE_SOK				0x00000030UL	// Ethernet
#define	PORT_FLAG_TYPE_BLUETOOTH		0x00000030UL	// Bluetooth
#define	PORT_FLAG_TYPE_MASK				0x000000F0UL	// Mask of Above

#define	PORT_FLAG_FAIL_OPEN				0x10000000UL	// Port failed to Open
#define	PORT_FLAG_FAULT_MASK			0xF0000000UL	// Faults Mask
#define	PORT_FLAG_RUNTIME_MASK			0xFFFF0000UL	// Status Mask


// ************************************************************************************************
// ***                                        CPort                                             ***
// ************************************************************************************************

class CPort
{
public:		// Public Virtual Functions

						CPort(uint32_t u32Flags);
	virtual			   ~CPort();

	static CPort*		CreateSerialPort(const char* szCOMPort, uint32_t u32Baud, char cParity, uint8_t u8DataBits, uint8_t u8StopBits);
	static CPort*		CreateSocketPort(uint8_t u8SokType, const char* szLocalAddress, uint16_t u16LocalPort, const char* szRemoteAddress, uint16_t u16RemotePort);

	static CPort*		pPorts;

public:

	BOOL				Open(void);
	BOOL				Close(void);
	uint32_t			Write(const uint8_t* pu8Data, uint32_t u32Len);		// Queue for TX (Serial or Socket), returns the bytes queued
	void				EnableTelnet(BOOL bEnable);							// PORT_FLAG_TELNET, and a CTelnet to answer the far end

	void				Received(const uint8_t* pu8Data, uint32_t u32Len, const SOCKADDR_IN* ptsFrom);	// RX Thread: a new CBuffer on the end of the RX list

	// Capture control (the Session window's right-click menus)
	//
	void				ClearCapture(void);									// Frees every CBuffer - windows on this Port must start over
	BOOL				StartLog(const char* szSpec);						// Everything captured from now on is appended to the file, raw
	void				StopLog(void);
	uint64_t			CapturedBytes(void);								// Offset the next byte will get

	// Snapshots (Break Out Selection) - a Port with no driver, holding a copy of another's bytes
	//
	static CPort*		CreateSnapshotPort(const char* szDescribe);
	void				Inject(const uint8_t* pu8Data, uint32_t u32Len, uint64_t u64Timestamp_us, uint8_t u8Dir, const SOCKADDR_IN* ptsFrom);
	BOOL				IsSnapshot(void)	{ return (pSerial == NULL) && (pSocket == NULL) && ((u32Flags & PORT_FLAG_TYPE_MASK) == PORT_FLAG_TYPE_UNDEFINED); }

	void				LockRX(void)	{ EnterCriticalSection(&csRX); }	// Hold while walking or changing pRXHead / pRXTail
	void				UnlockRX(void)	{ LeaveCriticalSection(&csRX); }

private:

	void				Append(const uint8_t* pu8Data, uint32_t u32Len, const SOCKADDR_IN* ptsFrom, uint8_t u8Dir, uint64_t u64Timestamp_us = 0);	// A CBuffer on the end of the list (and the log); 0 - stamped now

public:

public:

	uint32_t			u32Flags;
	char				szLogicalName[MAX_NAME];		// Name of Port "STDIO:", "COM1:", "SOK1:"
	char				szPhysicalName[MAX_NAME];		// Name of Resource "COM1:", "/dev/ttyAMA0"

	CBuffer*			pRXHead;						// RX Buffers
	CBuffer*			pRXTail;						// RX Tail
	CRITICAL_SECTION	csRX;							// Guards pRXHead / pRXTail (the RX Thread appends, the UI reads)

	CSerial*			pSerial;						// UART Serial Port
	CSocket*			pSocket;						// Ethernet - UDP, Multicast, TCP Client / Server
	CTelnet*			pTelnet;						// Telnet negotiation (NULL - Telnet's off)

	BOOL				bPaused;						// Received bytes are dropped (counted in u64Dropped)
	uint64_t			u64Dropped;
	BOOL				bCaptureTx;						// What Write() sends is captured too, as BUFFER_DIR_TX
	FILE*				pLog;							// Log to File (NULL - off); guarded by csRX
	char				szLog[MAX_PATH];

	CPort*				pNext;
};
// class CPort

// Port.hpp

