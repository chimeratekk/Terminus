// ************************************************************************************************
//
//	Copyright:  ChimeraTekk (Syntactics) @ 2026
//
//	File:		Socket.hpp
//
//	Author:		A. Jones
//
//	Date:		29 Nov/2026
//
//	Brief:		Ethernet Driver - one socket (or a listening socket and its clients), an RX and a TX
//				Thread. The Ethernet side of what CSerial is for a COM port.
//
//	Notes:		Types:	UDP			- bound to the Local address:port, sends to Remote (or back
//									  to whoever sent last when there's no Remote)
//						Multicast	- joins the group (Remote address) on the Local adapter, listens
//									  on the Local port (or the Remote port), sends to group:port
//						TCP Client	- connects to Remote:port, and keeps trying when it drops
//						TCP Server	- listens on Local:port, takes up to SOCKET_CLIENTS_MAX clients,
//									  sends to all of them
//
//				Every recv() / recvfrom() - a partial frame, a datagram - goes to OnRead(), which
//				puts it on the Port's RX list as a CBuffer with the sender's address, as CSerial does.
//
//				Write() only queues; the TX Thread sends.
//
// ************************************************************************************************

#pragma once

// *** I N C L U D E S ****************************************************************************

extern "C" {
	#include "Base.h"
	#include "Thread.h"
};


// *** D E F I N E S ******************************************************************************

#define SOCKET_UDP						0					// Same values as CONNECTION_SOK_xxx
#define SOCKET_TCP_CLIENT				1
#define SOCKET_TCP_SERVER				2
#define SOCKET_MULTICAST				3

#define SOCKET_CLIENTS_MAX				8					// TCP Server: clients at once
#define SOCKET_CHUNK_SIZE				(64 * 1024)			// One recv() (a whole UDP datagram fits)
#define SOCKET_TX_BUFFER_SIZE			(64 * 1024)			// TX ring buffer (bytes)
#define SOCKET_WAIT_MS					100					// RX Thread wakes at least this often
#define SOCKET_RECONNECT_MS				2000				// TCP Client: between tries
#define SOCKET_CLOSE_TIMEOUT_MS			3000				// Close() waits this long for each Thread


// *** F O R E C A S T ****************************************************************************

class CPort;


// *** T Y P E D E F S ****************************************************************************

typedef struct SocketConfig_t
{
	uint8_t					u8Type;								// SOCKET_xxx
	char					szLocalAddress[64];					// Adapter to bind ("" or "0.0.0.0" = any)
	uint16_t				u16LocalPort;						// 0 = any (UDP / Client), required for a Server
	char					szRemoteAddress[128];				// Name or IP (Multicast: the group)
	uint16_t				u16RemotePort;
	uint8_t					u8TTL;								// Multicast hops (1 = this network)
} SocketConfig_t;


// ************************************************************************************************
// ***                                       CSocket                                            ***
// ************************************************************************************************

class CSocket
{
public:		// Public Virtual Functions

						CSocket(CPort* pPort);
	virtual			   ~CSocket();

	virtual void		OnRead(const uint8_t* pu8Data, uint32_t u32Len, const SOCKADDR_IN* ptsFrom);	// RX Thread

public:		// Public Functions

	BOOL				Open(const SocketConfig_t* ptsNewConfig);			// Opens and starts both Threads
	BOOL				Open(void);											// Re-open with the last Config
	BOOL				Close(void);
	BOOL				IsOpen(void);
	BOOL				IsConnected(void);									// TCP: connected / has a client. UDP: open.

	uint32_t			Write(const uint8_t* pu8Src, uint32_t u32Len);		// To the TX buffer, returns the bytes queued
	uint32_t			Write(const char* szText);
	uint32_t			TxPending(void);

	char*				Describe(char* szDest, size_t stMax);				// "UDP 0.0.0.0:5000 > 192.168.1.20:5001"
	static const char*	TypeName(uint8_t u8Type);

public:		// Public Variables

	SocketConfig_t		tsConfig;
	CPort*				pPort;												// Parent or Owner Object (CPort)

	uint64_t			u64RxBytes;											// Totals since Open()
	uint64_t			u64TxBytes;
	uint32_t			u32Errors;											// Failed sends / receives
	uint32_t			u32Clients;											// TCP Server: connected now
	SOCKADDR_IN			tsLastFrom;											// Who sent the last bytes

private:	// Private Functions

	static uint32_t		threadRx(void* vpThread);
	static uint32_t		threadTx(void* vpThread);

	void				RxLoop(void);
	void				TxLoop(void);
	BOOL				Resolve(const char* szAddress, uint16_t u16Port, SOCKADDR_IN* ptsDest);
	SOCKET				MakeSocket(void);									// Builds sMain for the Type (not a Client's connect)
	BOOL				Connect(void);										// TCP Client: one try
	void				DropSocket(SOCKET* ps);
	BOOL				Stopping(void);

private:	// Private Variables

	SOCKET				sMain;												// UDP / Multicast / Client socket, or the Server's listener
	SOCKET				asClients[SOCKET_CLIENTS_MAX];						// TCP Server
	SOCKADDR_IN			atsClients[SOCKET_CLIENTS_MAX];
	SOCKADDR_IN			tsRemote;											// Where sends go (UDP / Multicast / Client)
	BOOL				bRemote;											// .. tsRemote is set
	BOOL				bOpen;
	BOOL				bWinsock;
	CRITICAL_SECTION	csSock;												// Guards the SOCKETs (the RX Thread makes / drops them, TX sends on them)

	HANDLE				hStop;
	HANDLE				hTxReady;
	HANDLE				hRxDone;
	HANDLE				hTxDone;
	Thread_t*			pThreadRx;
	Thread_t*			pThreadTx;

	CRITICAL_SECTION	csTx;
	uint8_t*			pu8Tx;												// TX ring buffer
	uint32_t			u32TxHead;
	uint32_t			u32TxTail;
	uint32_t			u32TxCount;
};
// class CSocket

// Socket.hpp
