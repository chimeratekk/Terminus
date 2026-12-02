// ************************************************************************************************
//
//	Copyright @ 2026 - ChimeraTekk (Syntactics)
//
//	File:		Socket.cpp
//
//	Author:		A. Jones
//
//	Date:		29 Nov/2026
//
//	Brief:		Ethernet Driver - UDP, Multicast, TCP Client, TCP Server
//
//	Notes:		See Socket.hpp. The RX Thread owns making and dropping sockets (connect, accept,
//				reconnect); it waits in select() for at most SOCKET_WAIT_MS so Close() is never kept
//				waiting. The TX Thread sends whatever Write() queued, under csSock.
//
// ************************************************************************************************

// *** I N C L U D E S ****************************************************************************

#include "Project.hpp"
#include "Socket.hpp"
#include "Port.hpp"

#pragma comment(lib, "ws2_32.lib")


// ************************************************************************************************
// ***                                       CSocket                                            ***
// ************************************************************************************************

// ************************************************************************************************
//
//	Function:	Constructor
//
//	Notes:		Nothing is opened until Open()
//
// ************************************************************************************************
//
CSocket::CSocket(CPort* pPort)
{
	WSADATA	wsa;
	int		n;

	this->pPort = pPort;

	ZeroMemory(&this->tsConfig, sizeof(this->tsConfig));
	this->tsConfig.u8Type = SOCKET_UDP;
	StringCopy(this->tsConfig.szLocalAddress, "0.0.0.0");
	this->tsConfig.u8TTL = 1;

	this->u64RxBytes = 0;
	this->u64TxBytes = 0;
	this->u32Errors = 0;
	this->u32Clients = 0;
	ZeroMemory(&this->tsLastFrom, sizeof(this->tsLastFrom));

	this->sMain = INVALID_SOCKET;
	for (n = 0; n < SOCKET_CLIENTS_MAX; ++n)
		this->asClients[n] = INVALID_SOCKET;
	ZeroMemory(this->atsClients, sizeof(this->atsClients));
	ZeroMemory(&this->tsRemote, sizeof(this->tsRemote));
	this->bRemote = FALSE;
	this->bOpen = FALSE;
	this->bWinsock = (WSAStartup(MAKEWORD(2, 2), &wsa) == 0);						// Counted - fine alongside Rival's SOK
	InitializeCriticalSection(&this->csSock);

	this->hStop = CreateEvent(NULL, TRUE, FALSE, NULL);
	this->hTxReady = CreateEvent(NULL, FALSE, FALSE, NULL);
	this->hRxDone = CreateEvent(NULL, TRUE, TRUE, NULL);
	this->hTxDone = CreateEvent(NULL, TRUE, TRUE, NULL);
	this->pThreadRx = NULL;
	this->pThreadTx = NULL;

	InitializeCriticalSection(&this->csTx);
	this->pu8Tx = (uint8_t*)malloc(SOCKET_TX_BUFFER_SIZE);
	this->u32TxHead = this->u32TxTail = this->u32TxCount = 0;
}
// CSocket()


CSocket::~CSocket()
{
	Close();

	CloseHandle(hStop);
	CloseHandle(hTxReady);
	CloseHandle(hRxDone);
	CloseHandle(hTxDone);
	DeleteCriticalSection(&csTx);
	DeleteCriticalSection(&csSock);
	free(pu8Tx);

	if (bWinsock)
		WSACleanup();
}
// ~CSocket()


// ************************************************************************************************
//
//	Function:	TypeName / Describe
//
// ************************************************************************************************
//
const char* CSocket::TypeName(uint8_t u8Type)
{
	switch (u8Type)
	{
		case SOCKET_TCP_CLIENT:	return "TCP Client";
		case SOCKET_TCP_SERVER:	return "TCP Server";
		case SOCKET_MULTICAST:	return "Multicast";
		default:				return "UDP";
	}
}
// TypeName()


char* CSocket::Describe(char* szDest, size_t stMax)
{
	const char*	szLocal = tsConfig.szLocalAddress[0] ? tsConfig.szLocalAddress : "0.0.0.0";

	switch (tsConfig.u8Type)
	{
		case SOCKET_TCP_SERVER:
			sprintf_s(szDest, stMax, "TCP SERVER %s:%u  CLIENTS %u", szLocal, (unsigned)tsConfig.u16LocalPort, (unsigned)u32Clients);
			break;
		case SOCKET_TCP_CLIENT:
			sprintf_s(szDest, stMax, "TCP CLIENT > %s:%u  %s", tsConfig.szRemoteAddress, (unsigned)tsConfig.u16RemotePort, IsConnected() ? "CONNECTED" : "CONNECTING");
			break;
		case SOCKET_MULTICAST:
			sprintf_s(szDest, stMax, "MULTICAST %s:%u  ON %s  TTL %u", tsConfig.szRemoteAddress, (unsigned)(tsConfig.u16LocalPort ? tsConfig.u16LocalPort : tsConfig.u16RemotePort), szLocal, (unsigned)tsConfig.u8TTL);
			break;
		default:
			if (tsConfig.szRemoteAddress[0] && tsConfig.u16RemotePort)
				sprintf_s(szDest, stMax, "UDP %s:%u > %s:%u", szLocal, (unsigned)tsConfig.u16LocalPort, tsConfig.szRemoteAddress, (unsigned)tsConfig.u16RemotePort);
			else
				sprintf_s(szDest, stMax, "UDP %s:%u", szLocal, (unsigned)tsConfig.u16LocalPort);
			break;
	}

	return szDest;
}
// Describe()


// ************************************************************************************************
//
//	Function:	Resolve
//
//	Usage:		Name or dotted IP + port -> SOCKADDR_IN (IPv4)
//
// ************************************************************************************************
//
BOOL CSocket::Resolve(const char* szAddress, uint16_t u16Port, SOCKADDR_IN* ptsDest)
{
	ADDRINFOA	tsHints;
	ADDRINFOA*	ptsResult = NULL;

	ZeroMemory(ptsDest, sizeof(*ptsDest));
	ptsDest->sin_family = AF_INET;
	ptsDest->sin_port = htons(u16Port);

	if ((szAddress == NULL) || (szAddress[0] == 0) || (strcmp(szAddress, "0.0.0.0") == 0))
	{
		ptsDest->sin_addr.s_addr = htonl(INADDR_ANY);
		return TRUE;
	}
	if (inet_pton(AF_INET, szAddress, &ptsDest->sin_addr) == 1)
		return TRUE;

	ZeroMemory(&tsHints, sizeof(tsHints));
	tsHints.ai_family = AF_INET;
	if ((getaddrinfo(szAddress, NULL, &tsHints, &ptsResult) != 0) || (ptsResult == NULL))
		return FALSE;
	ptsDest->sin_addr = ((SOCKADDR_IN*)ptsResult->ai_addr)->sin_addr;
	freeaddrinfo(ptsResult);

	return TRUE;
}
// Resolve()


// ************************************************************************************************
//
//	Function:	Open
//
//	Usage:		Open the socket for the Config and start the RX and TX Threads
//
//	Params:		ptsNewConfig	- What to open
//
//	Returns:	TRUE when it's set up (a TCP Client keeps trying to connect from the RX Thread)
//
// ************************************************************************************************
//
BOOL CSocket::Open(const SocketConfig_t* ptsNewConfig)
{
	SOCKADDR_IN	tsLocal;
	char		szName[64];
	char		szWhat[256];

	Close();

	if ((ptsNewConfig == NULL) || !bWinsock || (pu8Tx == NULL))
		return FALSE;
	if (ptsNewConfig != &tsConfig)
		tsConfig = *ptsNewConfig;
	if (tsConfig.u8TTL == 0)
		tsConfig.u8TTL = 1;

	// Where sends go
	//
	bRemote = FALSE;
	if (tsConfig.szRemoteAddress[0] && (tsConfig.u16RemotePort || (tsConfig.u8Type == SOCKET_MULTICAST)))
	{
		if (Resolve(tsConfig.szRemoteAddress, tsConfig.u16RemotePort, &tsRemote))
			bRemote = TRUE;
		else
			LogPrintf(LOG_WARN, "Socket: can't find '%s'", tsConfig.szRemoteAddress);
	}
	if (((tsConfig.u8Type == SOCKET_TCP_CLIENT) || (tsConfig.u8Type == SOCKET_MULTICAST)) && !bRemote)
	{
		LogPrintf(LOG_WARN, "Socket: %s needs a Remote address", TypeName(tsConfig.u8Type));
		return FALSE;
	}
	if ((tsConfig.u8Type == SOCKET_TCP_SERVER) && (tsConfig.u16LocalPort == 0))
	{
		LogPrintf(LOG_WARN, "Socket: a TCP Server needs a Local port");
		return FALSE;
	}
	if (!Resolve(tsConfig.szLocalAddress, 0, &tsLocal))
	{
		LogPrintf(LOG_WARN, "Socket: '%s' isn't an address here", tsConfig.szLocalAddress);
		return FALSE;
	}

	// UDP / Multicast / Server: the socket now (a Client's comes from the RX Thread)
	//
	if (tsConfig.u8Type != SOCKET_TCP_CLIENT)
	{
		sMain = MakeSocket();
		if (sMain == INVALID_SOCKET)
			return FALSE;
	}

	u64RxBytes = 0;
	u64TxBytes = 0;
	u32Errors = 0;
	u32Clients = 0;
	u32TxHead = u32TxTail = u32TxCount = 0;
	bOpen = TRUE;

	// Threads
	//
	ResetEvent(hStop);
	ResetEvent(hRxDone);
	ResetEvent(hTxDone);
	sprintf_s(szName, sizeof(szName), "SOK %u RX", (unsigned)(tsConfig.u16LocalPort ? tsConfig.u16LocalPort : tsConfig.u16RemotePort));
	pThreadRx = Thread_Create(szName, THREAD_PRI_ABOVE_NORMAL, (ThreadFN)CSocket::threadRx, (void*)this, NULL);
	sprintf_s(szName, sizeof(szName), "SOK %u TX", (unsigned)(tsConfig.u16LocalPort ? tsConfig.u16LocalPort : tsConfig.u16RemotePort));
	pThreadTx = Thread_Create(szName, THREAD_PRI_ABOVE_NORMAL, (ThreadFN)CSocket::threadTx, (void*)this, NULL);
	if ((pThreadRx == NULL) || (pThreadTx == NULL))
	{
		LogPrintf(LOG_FAIL, "Socket: no Threads left");
		if (pThreadRx == NULL)
			SetEvent(hRxDone);
		if (pThreadTx == NULL)
			SetEvent(hTxDone);
		Close();
		return FALSE;
	}
	Thread_Resume(pThreadRx);
	Thread_Resume(pThreadTx);

	LogPrintf(LOG_INFO, "Socket: open, %s", Describe(szWhat, sizeof(szWhat)));

	return TRUE;
}
// Open()


BOOL CSocket::Open(void)
{
	return Open(&tsConfig);
}
// Open()


// ************************************************************************************************
//
//	Function:	MakeSocket
//
//	Usage:		The socket for UDP (bound), Multicast (bound and joined) or a TCP Server (listening)
//
//	Returns:	The socket, INVALID_SOCKET (logged) when it can't be made
//
// ************************************************************************************************
//
SOCKET CSocket::MakeSocket(void)
{
	SOCKET		s;
	SOCKADDR_IN	tsBind;
	BOOL		bOn = TRUE;
	DWORD		dwTTL = tsConfig.u8TTL;
	IP_MREQ		tsJoin;
	const char*	szWhat = "socket";

	s = socket(AF_INET, (tsConfig.u8Type == SOCKET_TCP_SERVER) ? SOCK_STREAM : SOCK_DGRAM, (tsConfig.u8Type == SOCKET_TCP_SERVER) ? IPPROTO_TCP : IPPROTO_UDP);
	if (s == INVALID_SOCKET)
		goto Failed;

	// Bind - Multicast on the group's port, on the Local adapter (any = every adapter; Windows delivers
	// the group to a socket bound to the adapter's own address)
	//
	Resolve(tsConfig.szLocalAddress, tsConfig.u16LocalPort, &tsBind);
	if (tsConfig.u8Type == SOCKET_MULTICAST)
	{
		setsockopt(s, SOL_SOCKET, SO_REUSEADDR, (const char*)&bOn, sizeof(bOn));			// Others may watch the group too
		tsBind.sin_port = htons(tsConfig.u16LocalPort ? tsConfig.u16LocalPort : tsConfig.u16RemotePort);
	}
	if (tsConfig.u8Type == SOCKET_TCP_SERVER)
		setsockopt(s, SOL_SOCKET, SO_REUSEADDR, (const char*)&bOn, sizeof(bOn));
	szWhat = "bind";
	if (bind(s, (SOCKADDR*)&tsBind, sizeof(tsBind)) == SOCKET_ERROR)
		goto Failed;

	switch (tsConfig.u8Type)
	{
		case SOCKET_UDP:
			setsockopt(s, SOL_SOCKET, SO_BROADCAST, (const char*)&bOn, sizeof(bOn));
			break;

		case SOCKET_MULTICAST:
		{
			SOCKADDR_IN	tsIF;

			Resolve(tsConfig.szLocalAddress, 0, &tsIF);
			tsJoin.imr_multiaddr = tsRemote.sin_addr;
			tsJoin.imr_interface = tsIF.sin_addr;
			szWhat = "join the group";
			if (setsockopt(s, IPPROTO_IP, IP_ADD_MEMBERSHIP, (const char*)&tsJoin, sizeof(tsJoin)) == SOCKET_ERROR)
				goto Failed;
			setsockopt(s, IPPROTO_IP, IP_MULTICAST_TTL, (const char*)&dwTTL, sizeof(dwTTL));
			setsockopt(s, IPPROTO_IP, IP_MULTICAST_IF, (const char*)&tsIF.sin_addr, sizeof(tsIF.sin_addr));
			setsockopt(s, IPPROTO_IP, IP_MULTICAST_LOOP, (const char*)&bOn, sizeof(bOn));		// See our own sends
			break;
		}

		case SOCKET_TCP_SERVER:
			szWhat = "listen";
			if (listen(s, SOCKET_CLIENTS_MAX) == SOCKET_ERROR)
				goto Failed;
			break;
	}

	return s;

Failed:
	LogPrintf(LOG_WARN, "Socket: %s couldn't %s (error %d)", TypeName(tsConfig.u8Type), szWhat, WSAGetLastError());
	if (s != INVALID_SOCKET)
		closesocket(s);
	return INVALID_SOCKET;
}
// MakeSocket()


// ************************************************************************************************
//
//	Function:	Connect
//
//	Usage:		TCP Client - one try at connecting to Remote (non-blocking, gives up after a moment
//				or when Close() is called)
//
//	Returns:	TRUE when connected (sMain is the connection)
//
// ************************************************************************************************
//
BOOL CSocket::Connect(void)
{
	SOCKET		s;
	SOCKADDR_IN	tsBind;
	u_long		ulNonBlocking = 1;
	fd_set		fdsWrite;
	fd_set		fdsError;
	timeval		tv = { 0, SOCKET_WAIT_MS * 1000 };
	int			n;

	s = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
	if (s == INVALID_SOCKET)
		return FALSE;

	if ((tsConfig.szLocalAddress[0] && strcmp(tsConfig.szLocalAddress, "0.0.0.0")) || tsConfig.u16LocalPort)
	{
		Resolve(tsConfig.szLocalAddress, tsConfig.u16LocalPort, &tsBind);
		bind(s, (SOCKADDR*)&tsBind, sizeof(tsBind));
	}

	ioctlsocket(s, FIONBIO, &ulNonBlocking);
	connect(s, (SOCKADDR*)&tsRemote, sizeof(tsRemote));

	for (n = 0; (n < SOCKET_RECONNECT_MS / SOCKET_WAIT_MS) && !Stopping(); ++n)
	{
		FD_ZERO(&fdsWrite);
		FD_ZERO(&fdsError);
		FD_SET(s, &fdsWrite);
		FD_SET(s, &fdsError);
		if (select(0, NULL, &fdsWrite, &fdsError, &tv) > 0)
		{
			if (FD_ISSET(s, &fdsWrite))
			{
				ulNonBlocking = 0;
				ioctlsocket(s, FIONBIO, &ulNonBlocking);
				EnterCriticalSection(&csSock);
				sMain = s;
				LeaveCriticalSection(&csSock);
				LogPrintf(LOG_INFO, "Socket: connected to %s:%u", tsConfig.szRemoteAddress, (unsigned)tsConfig.u16RemotePort);
				return TRUE;
			}
			break;																	// Refused
		}
	}

	closesocket(s);
	return FALSE;
}
// Connect()


// ************************************************************************************************
//
//	Function:	Close
//
//	Usage:		Stop both Threads and close every socket
//
// ************************************************************************************************
//
BOOL CSocket::Close(void)
{
	HANDLE	hDone[2];
	char	szWhat[256];
	int		n;

	if (!bOpen)
		return TRUE;

	SetEvent(hStop);
	hDone[0] = hRxDone;
	hDone[1] = hTxDone;
	if (WaitForMultipleObjects(2, hDone, TRUE, SOCKET_CLOSE_TIMEOUT_MS) != WAIT_OBJECT_0)
		LogPrintf(LOG_WARN, "Socket: Threads did not stop in time");
	pThreadRx = NULL;
	pThreadTx = NULL;

	EnterCriticalSection(&csSock);
	DropSocket(&sMain);
	for (n = 0; n < SOCKET_CLIENTS_MAX; ++n)
		DropSocket(&asClients[n]);
	u32Clients = 0;
	LeaveCriticalSection(&csSock);

	bOpen = FALSE;
	LogPrintf(LOG_INFO, "Socket: closed %s (RX %llu, TX %llu bytes)", Describe(szWhat, sizeof(szWhat)), u64RxBytes, u64TxBytes);

	return TRUE;
}
// Close()


void CSocket::DropSocket(SOCKET* ps)
{
	if (*ps != INVALID_SOCKET)
	{
		shutdown(*ps, SD_BOTH);
		closesocket(*ps);
		*ps = INVALID_SOCKET;
	}
}
// DropSocket()


BOOL CSocket::Stopping(void)
{
	return (WaitForSingleObject(hStop, 0) == WAIT_OBJECT_0);
}
// Stopping()


BOOL CSocket::IsOpen(void)
{
	return bOpen;
}
// IsOpen()


BOOL CSocket::IsConnected(void)
{
	if (!bOpen)
		return FALSE;
	if (tsConfig.u8Type == SOCKET_TCP_CLIENT)
		return (sMain != INVALID_SOCKET);
	if (tsConfig.u8Type == SOCKET_TCP_SERVER)
		return (u32Clients > 0);

	return (sMain != INVALID_SOCKET);
}
// IsConnected()


// ************************************************************************************************
//
//	Function:	Write / TxPending
//
//	Usage:		Queue bytes for the TX Thread
//
//	Returns:	Bytes queued (fewer when the TX buffer is full, 0 when not open)
//
//	Notes:		Never blocks. Any Thread.
//
// ************************************************************************************************
//
uint32_t CSocket::Write(const uint8_t* pu8Src, uint32_t u32Len)
{
	uint32_t	u32First;

	if ((pu8Src == NULL) || (u32Len == 0) || !bOpen)
		return 0;

	EnterCriticalSection(&csTx);
	u32Len = MIN(u32Len, SOCKET_TX_BUFFER_SIZE - u32TxCount);
	u32First = MIN(u32Len, SOCKET_TX_BUFFER_SIZE - u32TxHead);
	memcpy(&pu8Tx[u32TxHead], pu8Src, u32First);
	memcpy(pu8Tx, &pu8Src[u32First], u32Len - u32First);
	u32TxHead = (u32TxHead + u32Len) % SOCKET_TX_BUFFER_SIZE;
	u32TxCount += u32Len;
	LeaveCriticalSection(&csTx);

	if (u32Len)
		SetEvent(hTxReady);

	return u32Len;
}
// Write()


uint32_t CSocket::Write(const char* szText)
{
	return szText ? Write((const uint8_t*)szText, (uint32_t)strlen(szText)) : 0;
}
// Write()


uint32_t CSocket::TxPending(void)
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
//	Function:	OnRead
//
//	Usage:		Called on the RX Thread with each recv() / datagram, and who it came from
//
//	Notes:		Puts it on the Port's RX list as a CBuffer (tsRemote = the sender), as CSerial does
//
// ************************************************************************************************
//
void CSocket::OnRead(const uint8_t* pu8Data, uint32_t u32Len, const SOCKADDR_IN* ptsFrom)
{
	if (pPort)
		pPort->Received(pu8Data, u32Len, ptsFrom);
}
// OnRead()


// ************************************************************************************************
//
//	Function:	threadRx / threadTx
//
// ************************************************************************************************
//
uint32_t CSocket::threadRx(void* vpThread)
{
	Thread_t*	pThread = (Thread_t*)vpThread;
	CSocket*	pSocket = (CSocket*)pThread->vpParameter1;

	pSocket->RxLoop();
	SetEvent(pSocket->hRxDone);

	return Thread_Exit(pThread, THREAD_EXIT_OK);
}
// threadRx()


uint32_t CSocket::threadTx(void* vpThread)
{
	Thread_t*	pThread = (Thread_t*)vpThread;
	CSocket*	pSocket = (CSocket*)pThread->vpParameter1;

	pSocket->TxLoop();
	SetEvent(pSocket->hTxDone);

	return Thread_Exit(pThread, THREAD_EXIT_OK);
}
// threadTx()


// ************************************************************************************************
//
//	Function:	RxLoop
//
//	Usage:		The RX Thread - wait in select() on every socket, read what's there, accept new TCP
//				clients, reconnect a dropped TCP Client, until Close()
//
// ************************************************************************************************
//
void CSocket::RxLoop(void)
{
	uint8_t*	pu8Chunk = (uint8_t*)malloc(SOCKET_CHUNK_SIZE);						// Thread stacks are small
	fd_set		fdsRead;
	timeval		tv;
	SOCKADDR_IN	tsFrom;
	int			s32FromLen;
	int			s32Got;
	int			n;
	SOCKET		s;

	if (pu8Chunk == NULL)
		return;

	while (!Stopping())
	{
		// TCP Client: (re)connect
		//
		if ((tsConfig.u8Type == SOCKET_TCP_CLIENT) && (sMain == INVALID_SOCKET))
		{
			if (!Connect())
			{
				for (n = 0; (n < SOCKET_RECONNECT_MS / SOCKET_WAIT_MS) && !Stopping(); ++n)
					Sleep(SOCKET_WAIT_MS);
				continue;
			}
		}
		if (sMain == INVALID_SOCKET)
		{
			Sleep(SOCKET_WAIT_MS);
			continue;
		}

		// Wait for something to read
		//
		FD_ZERO(&fdsRead);
		FD_SET(sMain, &fdsRead);
		for (n = 0; n < SOCKET_CLIENTS_MAX; ++n)
			if (asClients[n] != INVALID_SOCKET)
				FD_SET(asClients[n], &fdsRead);
		tv.tv_sec = 0;
		tv.tv_usec = SOCKET_WAIT_MS * 1000;
		if (select(0, &fdsRead, NULL, NULL, &tv) <= 0)
			continue;

		// The main socket: a datagram, a TCP Client's bytes, or a Server's new client
		//
		if (FD_ISSET(sMain, &fdsRead))
		{
			if (tsConfig.u8Type == SOCKET_TCP_SERVER)
			{
				s32FromLen = sizeof(tsFrom);
				s = accept(sMain, (SOCKADDR*)&tsFrom, &s32FromLen);
				if (s != INVALID_SOCKET)
				{
					char szIP[32];

					inet_ntop(AF_INET, &tsFrom.sin_addr, szIP, sizeof(szIP));
					EnterCriticalSection(&csSock);
					for (n = 0; (n < SOCKET_CLIENTS_MAX) && (asClients[n] != INVALID_SOCKET); ++n)
						;
					if (n < SOCKET_CLIENTS_MAX)
					{
						asClients[n] = s;
						atsClients[n] = tsFrom;
						++u32Clients;
						LogPrintf(LOG_INFO, "Socket: client %s:%u connected", szIP, (unsigned)ntohs(tsFrom.sin_port));
					}
					else
					{
						closesocket(s);
						LogPrintf(LOG_WARN, "Socket: client %s:%u turned away (%d already)", szIP, (unsigned)ntohs(tsFrom.sin_port), SOCKET_CLIENTS_MAX);
					}
					LeaveCriticalSection(&csSock);
				}
			}
			else if (tsConfig.u8Type == SOCKET_TCP_CLIENT)
			{
				s32Got = recv(sMain, (char*)pu8Chunk, SOCKET_CHUNK_SIZE, 0);
				if (s32Got > 0)
				{
					u64RxBytes += (uint64_t)s32Got;
					tsLastFrom = tsRemote;
					OnRead(pu8Chunk, (uint32_t)s32Got, &tsRemote);
				}
				else
				{
					LogPrintf(LOG_INFO, "Socket: %s:%u dropped the connection", tsConfig.szRemoteAddress, (unsigned)tsConfig.u16RemotePort);
					EnterCriticalSection(&csSock);
					DropSocket(&sMain);													// Reconnects next time round
					LeaveCriticalSection(&csSock);
				}
			}
			else																		// UDP / Multicast
			{
				s32FromLen = sizeof(tsFrom);
				s32Got = recvfrom(sMain, (char*)pu8Chunk, SOCKET_CHUNK_SIZE, 0, (SOCKADDR*)&tsFrom, &s32FromLen);
				if (s32Got > 0)
				{
					u64RxBytes += (uint64_t)s32Got;
					tsLastFrom = tsFrom;
					OnRead(pu8Chunk, (uint32_t)s32Got, &tsFrom);
				}
				else if ((s32Got == SOCKET_ERROR) && (WSAGetLastError() != WSAECONNRESET))	// ICMP "not there" from an earlier send - not ours to fail on
					++u32Errors;
			}
		}

		// TCP Server: each client's bytes
		//
		for (n = 0; n < SOCKET_CLIENTS_MAX; ++n)
		{
			if ((asClients[n] == INVALID_SOCKET) || !FD_ISSET(asClients[n], &fdsRead))
				continue;
			s32Got = recv(asClients[n], (char*)pu8Chunk, SOCKET_CHUNK_SIZE, 0);
			if (s32Got > 0)
			{
				u64RxBytes += (uint64_t)s32Got;
				tsLastFrom = atsClients[n];
				OnRead(pu8Chunk, (uint32_t)s32Got, &atsClients[n]);
			}
			else
			{
				char szIP[32];

				inet_ntop(AF_INET, &atsClients[n].sin_addr, szIP, sizeof(szIP));
				LogPrintf(LOG_INFO, "Socket: client %s:%u left", szIP, (unsigned)ntohs(atsClients[n].sin_port));
				EnterCriticalSection(&csSock);
				DropSocket(&asClients[n]);
				if (u32Clients)
					--u32Clients;
				LeaveCriticalSection(&csSock);
			}
		}
	}

	free(pu8Chunk);
}
// RxLoop()


// ************************************************************************************************
//
//	Function:	TxLoop
//
//	Usage:		The TX Thread - wait for Write(), then send the TX buffer until Close()
//
//	Notes:		UDP:		to Remote, or back to whoever sent last when there's no Remote
//				Multicast:	to the group:port
//				TCP Client:	on the connection (dropped while not connected)
//				TCP Server:	to every client
//
// ************************************************************************************************
//
void CSocket::TxLoop(void)
{
	uint8_t*	pu8Chunk = (uint8_t*)malloc(SOCKET_CHUNK_SIZE);
	HANDLE		hWait[2] = { hStop, hTxReady };
	uint32_t	u32Len;
	uint32_t	u32First;
	int			s32Sent;
	int			n;
	BOOL		bAny;

	if (pu8Chunk == NULL)
		return;

	while (WaitForMultipleObjects(2, hWait, FALSE, INFINITE) == (WAIT_OBJECT_0 + 1))
	{
		for (;;)
		{
			// UDP / Multicast: one Write()'s worth as a datagram (up to a chunk)
			//
			EnterCriticalSection(&csTx);
			u32Len = MIN(u32TxCount, (uint32_t)SOCKET_CHUNK_SIZE);
			if ((tsConfig.u8Type == SOCKET_UDP) || (tsConfig.u8Type == SOCKET_MULTICAST))
				u32Len = MIN(u32Len, (uint32_t)1472);									// One Ethernet frame
			u32First = MIN(u32Len, SOCKET_TX_BUFFER_SIZE - u32TxTail);
			memcpy(pu8Chunk, &pu8Tx[u32TxTail], u32First);
			memcpy(&pu8Chunk[u32First], pu8Tx, u32Len - u32First);
			u32TxTail = (u32TxTail + u32Len) % SOCKET_TX_BUFFER_SIZE;
			u32TxCount -= u32Len;
			LeaveCriticalSection(&csTx);

			if ((u32Len == 0) || Stopping())
				break;

			EnterCriticalSection(&csSock);
			switch (tsConfig.u8Type)
			{
				case SOCKET_TCP_SERVER:
					bAny = FALSE;
					for (n = 0; n < SOCKET_CLIENTS_MAX; ++n)
					{
						if (asClients[n] == INVALID_SOCKET)
							continue;
						if (send(asClients[n], (const char*)pu8Chunk, (int)u32Len, 0) == SOCKET_ERROR)
							++u32Errors;
						bAny = TRUE;
					}
					if (bAny)
						u64TxBytes += u32Len;
					break;

				case SOCKET_TCP_CLIENT:
					if (sMain != INVALID_SOCKET)
					{
						s32Sent = send(sMain, (const char*)pu8Chunk, (int)u32Len, 0);
						if (s32Sent > 0)
							u64TxBytes += (uint64_t)s32Sent;
						else
							++u32Errors;
					}
					break;

				default:																// UDP / Multicast
					if (sMain != INVALID_SOCKET)
					{
						const SOCKADDR_IN* ptsTo = bRemote ? &tsRemote : (tsLastFrom.sin_port ? &tsLastFrom : NULL);
						if (ptsTo)
						{
							s32Sent = sendto(sMain, (const char*)pu8Chunk, (int)u32Len, 0, (const SOCKADDR*)ptsTo, sizeof(*ptsTo));
							if (s32Sent > 0)
								u64TxBytes += (uint64_t)s32Sent;
							else
								++u32Errors;
						}
					}
					break;
			}
			LeaveCriticalSection(&csSock);
		}
	}

	free(pu8Chunk);
}
// TxLoop()

// Socket.cpp
