// ************************************************************************************************
//
//	Copyright:  ChimeraTekk (Syntactics) @ 2026
//
//	File:		Serial.hpp
//
//	Author:		A. Jones
//
//	Date:		27 Nov/2026
//
//	Brief:		Serial UART Driver - one COM port, overlapped I/O, an RX and a TX Thread
//
//	Notes:		OpenFile() opens the port and starts both Threads, Close() stops them.
//
//				RX Thread:	ReadFile() -> RX ring buffer (and OnRead() for anyone who wants
//							the bytes as they arrive, eg. a packet sniffer)
//				TX Thread:	TX ring buffer (filled by Write()) -> WriteFile()
//
//				Read() and Write() never block, they only touch the ring buffers.
//
// ************************************************************************************************

#pragma once

// *** I N C L U D E S ****************************************************************************

extern "C" {
	#include "Base.h"
	#include "Thread.h"
};


// *** D E F I N E S ******************************************************************************

#define SERIAL_RX_BUFFER_SIZE			(64 * 1024)			// RX ring buffer (bytes)
#define SERIAL_TX_BUFFER_SIZE			(16 * 1024)			// TX ring buffer (bytes)
#define SERIAL_CHUNK_SIZE				4096				// One ReadFile() / WriteFile()
#define SERIAL_READ_TIMEOUT_MS			100					// RX Thread wakes at least this often
#define SERIAL_CLOSE_TIMEOUT_MS			2000				// Close() waits this long for each Thread

#define SERIAL_PARITY_NONE				'N'					// As written in "115200 8N1" (OpenFile() maps them to the DCB)
#define SERIAL_PARITY_ODD				'O'
#define SERIAL_PARITY_EVEN				'E'
#define SERIAL_PARITY_MARK				'M'
#define SERIAL_PARITY_SPACE				'S'

#define SERIAL_STOPBITS_1				1					// The number of stop bits (OpenFile() maps them to the DCB)
#define SERIAL_STOPBITS_1_5				15
#define SERIAL_STOPBITS_2				2

#define SERIAL_FLOW_NONE				0x00
#define SERIAL_FLOW_RTS_CTS				0x01				// Hardware
#define SERIAL_FLOW_XON_XOFF			0x02				// Software


// *** F O R E C A S T ****************************************************************************

class CPort;


// *** T Y P E D E F S ****************************************************************************

typedef struct SerialConfig_t
{
	char					szPort[MAX_NAME];					// "COM3" (or "\\.\COM12")
	uint32_t				u32Baud;							// 115200
	uint8_t					u8DataBits;							// 5..8
	uint8_t					u8Parity;							// SERIAL_PARITY_xxx ('N', 'O', 'E', 'M', 'S')
	uint8_t					u8StopBits;							// SERIAL_STOPBITS_xxx (1, 15, 2)
	uint8_t					u8Flow;								// SERIAL_FLOW_xxx
} SerialConfig_t;


// ************************************************************************************************
// ***                                       CSerial                                            ***
// ************************************************************************************************

class CSerial
{
public:		// Public Virtual Functions

						CSerial(CPort* pPort);
	virtual			   ~CSerial();

	virtual void		OnRead(const uint8_t* pu8Data, uint32_t u32Len);	// RX Thread - Override to see bytes as they arrive

public:		// Public Functions

	BOOL				OpenFile(const char* szPort, uint32_t u32Baud = 115200, uint8_t u8DataBits = 8, uint8_t u8Parity = SERIAL_PARITY_NONE, uint8_t u8StopBits = SERIAL_STOPBITS_1, uint8_t u8Flow = SERIAL_FLOW_NONE);
	BOOL				Open(void);											// Re-open with the last Config
	BOOL				Close(void);
	BOOL				IsOpen(void);

	uint32_t			Read(uint8_t* pu8Dest, uint32_t u32Max);			// From the RX buffer, returns the bytes copied
	uint32_t			Write(const uint8_t* pu8Src, uint32_t u32Len);		// To the TX buffer, returns the bytes queued
	uint32_t			Write(const char* szText);
	uint32_t			RxAvailable(void);
	uint32_t			TxPending(void);
	void				Purge(void);										// Drop everything not yet Read / sent

	static uint8_t		Enumerate(char szPorts[][MAX_NAME], uint8_t u8Max);	// COM ports Windows knows about

public:		// Public Variables

	SerialConfig_t		tsConfig;

	uint64_t			u64RxBytes;											// Totals since OpenFile()
	uint64_t			u64TxBytes;
	uint32_t			u32RxOverruns;										// UART / driver overruns (bytes lost before Terminus saw them)
	uint32_t			u32Errors;											// Other line errors: framing, parity, break

	CPort*				pPort;												// Parent or Owner Object (CPort)

private:	// Private Functions

	static uint32_t		threadRx(void* vpThread);
	static uint32_t		threadTx(void* vpThread);

	void				RxLoop(void);
	void				TxLoop(void);
	void				CheckLineErrors(void);

private:	// Private Variables

	HANDLE				hCOM;
	HANDLE				hStop;												// Manual reset - set by Close()
	HANDLE				hTxReady;											// Auto reset - set by Write()
	HANDLE				hRxDone;											// Manual reset - set by the RX Thread as it leaves
	HANDLE				hTxDone;
	Thread_t*			pThreadRx;
	Thread_t*			pThreadTx;
	CRITICAL_SECTION	csRx;
	CRITICAL_SECTION	csTx;

	uint8_t*			pu8Rx;												// Ring buffers
	uint32_t			u32RxHead;											// Write here
	uint32_t			u32RxTail;											// Read here
	uint32_t			u32RxCount;
	uint8_t*			pu8Tx;
	uint32_t			u32TxHead;
	uint32_t			u32TxTail;
	uint32_t			u32TxCount;
};
// class CSerial

// Serial.hpp
