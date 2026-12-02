// ************************************************************************************************
//
//	Copyright (C) 2026 - ChimeraTekk (Syntactics)
//
//	File:		Connection.hpp
//
//	Author:		A. Jones
//
//	Date:		28 Nov/2026
//
//	Brief:		A named Connection - how to reach something: a Serial port, an Ethernet socket or a
//				Bluetooth device. The list is what the Connections dialog edits.
//
//	Notes:		Saved as plain XML in a .terminus file:
//
//					<Terminus>
//						<Connection>
//							<Name>GPS</Name>
//							<Type>Serial</Type>
//							<Port>COM6</Port> <Baud>115200</Baud> <Parity>N</Parity> ...
//						</Connection>
//					</Terminus>
//
// ************************************************************************************************

#pragma once

// *** I N C L U D E S ****************************************************************************

extern "C" {
	#include "Base.h"
};


// *** D E F I N E S ******************************************************************************

#define SZ_TERMINUS_EXT					"terminus"
#define SZ_CONNECTIONS_FILE				"Default.terminus"		// In <Root>\_Config

#define CONNECTION_SERIAL				0						// Also the Connections dialog's tab
#define CONNECTION_ETHERNET				1
#define CONNECTION_BLUETOOTH			2
#define CONNECTION_TYPES				3

#define CONNECTION_SOK_UDP				0						// Ethernet: Type
#define CONNECTION_SOK_TCP_CLIENT		1
#define CONNECTION_SOK_TCP_SERVER		2
#define CONNECTION_SOK_MULTICAST		3						// Remote address = the group

#define CONNECTION_FLOW_NONE			0						// Serial: Flow control (as SERIAL_FLOW_xxx)
#define CONNECTION_FLOW_RTS_CTS			1
#define CONNECTION_FLOW_XON_XOFF		2

#define CONNECTION_HIGHLIGHT_NONE		0						// Terminal view highlighting - plain text
#define CONNECTION_HIGHLIGHT_NMEA		1						// NMEA 0183 / AIS: $ and ! sentences, checksum checked
#define CONNECTION_HIGHLIGHTS			2

#define CONNECTION_SESSIONS_MAX			16						// Open Sessions remembered at quit

#define CONNECTION_NAME_MAX				64
#define CONNECTION_ADDRESS_MAX			128


// ************************************************************************************************
// ***                                       CConnection                                        ***
// ************************************************************************************************

struct SavedSession_t;

class CConnection
{
public:		// Public Static Functions

	static CConnection*	Add(const char* szName, uint8_t u8Type);			// At the end of the list
	static void			Remove(CConnection* pConnection);
	static void			RemoveAll(void);
	static CConnection*	Find(const char* szName);
	static int32_t		Count(void);
	static CConnection*	At(int32_t s32Index);
	static int32_t		IndexOf(CConnection* pConnection);
	static void			UniqueName(char* szDest, const char* szWanted, CConnection* pExcept);

	static BOOL			Load(const char* szSpec);							// Replaces the list
	static BOOL			Save(const char* szSpec);
	static const char*	DefaultSpec(void);									// <Root>\_Config\Default.terminus

	static const char*	TypeName(uint8_t u8Type);
	static const char*	HighlightName(uint8_t u8Highlight);
	static CConnection*	FindByPort(const char* szPort);						// The first Serial one on that COM port

public:		// Public Static Variables

	static CConnection*	pConnections;

	static SavedSession_t	tsSessions[CONNECTION_SESSIONS_MAX];		// Read by Load(), written by Save()
	static int32_t		s32Sessions;
	static BOOL			bTiled;												// The Canvas was tiled
	static void			(*pfnCollectSessions)(void);						// Save() calls it to fill tsSessions from what's open
	static void			ClearSessions(void);

public:		// Public Virtual Functions

						CConnection();
	virtual			   ~CConnection();

public:		// Public Variables

	char				szName[CONNECTION_NAME_MAX];
	uint8_t				u8Type;												// CONNECTION_SERIAL / ETHERNET / BLUETOOTH

	// Serial
	//
	char				szPort[CONNECTION_NAME_MAX];						// "COM6"
	uint32_t			u32Baud;
	char				cParity;											// 'N', 'O', 'E', 'M', 'S'
	uint8_t				u8DataBits;											// 5..8
	uint8_t				u8StopBits;											// 1, 15 (1.5), 2
	uint8_t				u8Flow;												// CONNECTION_FLOW_xxx

	// Ethernet
	//
	char				szAdapter[CONNECTION_ADDRESS_MAX];					// Local address to bind ("0.0.0.0" = any)
	uint16_t			u16LocalPort;
	char				szRemoteAddress[CONNECTION_ADDRESS_MAX];			// Name or IP
	uint16_t			u16RemotePort;
	uint8_t				u8SokType;											// CONNECTION_SOK_xxx
	BOOL				bTelnet;

	// Bluetooth
	//
	char				szDevice[CONNECTION_ADDRESS_MAX];					// Name or address

	// Options (all types)
	//
	uint8_t				u8Highlight;										// CONNECTION_HIGHLIGHT_xxx - how the Terminal view colours lines

	CConnection*		pNext;
};
// class CConnection


// A Session open at quit - its port settings (as a CConnection), where its window was, and its view
//
typedef struct SavedSession_t
{
	CConnection*			pSettings;							// szName = the Connection it came from ("" - none); the rest, the port's own settings
	int32_t					x, y, w, h;							// Its window (Canvas co-ordinates)
	uint8_t					u8View;								// SESSION_VIEW_xxx
	char					szTitle[64];						// Renamed ("" - not)
} SavedSession_t;

// Connection.hpp
