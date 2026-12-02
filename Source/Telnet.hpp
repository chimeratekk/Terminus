// ************************************************************************************************
//
//	Copyright:  ChimeraTekk (Syntactics) @ 2026
//
//	File:		Telnet.hpp
//
//	Author:		A. Jones
//
//	Date:		29 Nov/2026
//
//	Brief:		The client end of Telnet, for a CPort with PORT_FLAG_TELNET - answers what the far
//				end negotiates (IAC WILL / WONT / DO / DONT / SB) and announces us when the port opens.
//
//	Notes:		Rival's TelnetFilter() (Port_c.c) and ShellTelnetFilter() (Shell.c) are the reference.
//				Terminus keeps every byte that arrives (HEX shows the wire as it was); this only
//				listens and answers. The Terminal view hides the Telnet bytes itself (see VT100.hpp).
//
//				Rival's Shell signs on when a new peer turns up (TCP connect, or the first UDP
//				datagram from a new address) and again on IAC DO SUPPRESS-GO-AHEAD - so on a
//				UDP port Announce() sends IAC NOP (it means nothing, so the Shell signs on once).
//
//				What we say:	WILL ECHO / SGA				-> DO		(the far end echoes, as the Shell does)
//								WILL anything else			-> DONT
//								DO SGA / TTYPE / NAWS		-> WILL		(NAWS then sends 80 x 24)
//								DO anything else			-> WONT
//								SB TTYPE SEND				-> SB TTYPE IS "ANSI"
//								WONT / DONT					-> agree, if we'd said otherwise
//
//				Each option is only answered when the answer changes, so two ends can't loop.
//
// ************************************************************************************************

#pragma once

// *** I N C L U D E S ****************************************************************************

extern "C" {
	#include "Base.h"
};


// *** D E F I N E S ******************************************************************************

// Telnet Commands (Same as Port_c.h)
//
#define	TELNET_SE						240				// 0xF0
#define	TELNET_NOP						241				// 0xF1
#define	TELNET_DM						242				// 0xF2
#define	TELNET_BREAK					243				// 0xF3
#define	TELNET_IP						244				// 0xF4
#define	TELNET_AO						245				// 0xF5
#define	TELNET_AYT						246				// 0xF6
#define	TELNET_EC						247				// 0xF7
#define	TELNET_EL						248				// 0xF8
#define	TELNET_GA						249				// 0xF9
#define	TELNET_SB						250				// 0xFA
#define	TELNET_WILL						251				// 0xFB
#define	TELNET_WONT						252				// 0xFC
#define	TELNET_DO						253				// 0xFD
#define	TELNET_DONT						254				// 0xFE
#define	TELNET_IAC						255				// 0xFF

// Telnet Options we answer to (Same as Port_c.h)
//
#define	TELNET_OPT_ECHO					0x01
#define	TELNET_OPT_SUP_GO_AHEAD			0x03
#define	TELNET_OPT_TERMINAL_TYPE		0x18
#define	TELNET_OPT_NEGOTIATE_WND_SIZE	0x1F

#define TELNET_SB_IS					0				// SB TTYPE IS <name>
#define TELNET_SB_SEND					1				// SB TTYPE SEND

#define TELNET_TERMINAL_TYPE			"ANSI"			// What we tell a server that asks
#define TELNET_WINDOW_COLS				80				// ... and our window size (NAWS)
#define TELNET_WINDOW_ROWS				24

#define TELNET_SB_MAX					64				// Longest SB we keep (the rest is dropped)

// Negotiation state
//
#define	TELNET_STATE_DATA				0				// Waiting for IAC
#define	TELNET_STATE_IAC				1				// Had IAC, the command is next
#define	TELNET_STATE_OPTION				2				// Had IAC WILL / WONT / DO / DONT, the option is next
#define	TELNET_STATE_SB					3				// Inside IAC SB .. (the option, then its data)
#define	TELNET_STATE_SB_IAC				4				// Had IAC inside an SB - SE ends it, IAC is a data 0xFF

#define TELNET_SAID_NOTHING				0				// What we last told the far end about an option
#define TELNET_SAID_YES					1				// DO / WILL
#define TELNET_SAID_NO					2				// DONT / WONT


// *** F O R E C A S T ****************************************************************************

class CPort;


// ************************************************************************************************
// ***                                        CTelnet                                           ***
// ************************************************************************************************

class CTelnet
{
public:		// Public Virtual Functions

						CTelnet(CPort* pMyPort);
	virtual			   ~CTelnet();

public:		// Public Functions

	void				Received(const uint8_t* pu8Data, uint32_t u32Len);	// RX Thread: everything that arrives, in order
	void				Announce(void);										// The port just opened
	void				Reset(void);										// Start over (a new connection)

private:	// Private Functions

	void				Command(uint8_t u8Cmd);
	void				Option(uint8_t u8Cmd, uint8_t u8Option);
	void				SubNegotiation(void);
	void				Send(uint8_t u8Cmd, uint8_t u8Option);				// IAC <Cmd> <Option>
	void				SendWindowSize(void);

private:	// Private Variables

	CPort*				pPort;

	uint8_t				u8State;							// TELNET_STATE_xxx
	uint8_t				u8Cmd;								// WILL / WONT / DO / DONT waiting for its option
	uint8_t				u8SB[TELNET_SB_MAX];				// SB: the option, then its data
	uint32_t			u32SBLen;

	uint8_t				u8Him[256];							// TELNET_SAID_xxx: our DO / DONT for each option
	uint8_t				u8Us[256];							// TELNET_SAID_xxx: our WILL / WONT for each option
};
// class CTelnet

// Telnet.hpp
