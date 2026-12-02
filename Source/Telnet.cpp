// ************************************************************************************************
//
//	Copyright @ 2026 - ChimeraTekk (Syntactics)
//
//	File:		Telnet.cpp
//
//	Author:		A. Jones
//
//	Date:		29 Nov/2026
//
//	Brief:		The client end of Telnet - see Telnet.hpp
//
//	Notes:		Runs on the Port's RX Thread. Answers go out through CPort::Write(), which only
//				queues them for the TX Thread.
//
// ************************************************************************************************

// *** I N C L U D E S ****************************************************************************

#include "Telnet.hpp"
#include "Port.hpp"


// ************************************************************************************************
// ***                                        CTelnet                                           ***
// ************************************************************************************************

// ************************************************************************************************
//
//	Function:	Constructor / Destructor
//
// ************************************************************************************************
//
CTelnet::CTelnet(CPort* pMyPort)
{
	this->pPort = pMyPort;
	Reset();
}
// CTelnet()


CTelnet::~CTelnet()
{
}
// ~CTelnet()


// ************************************************************************************************
//
//	Function:	Reset
//
//	Usage:		Forget what's been negotiated (the port reopened)
//
// ************************************************************************************************
//
void CTelnet::Reset(void)
{
	u8State = TELNET_STATE_DATA;
	u8Cmd = 0;
	u32SBLen = 0;
	ZeroMemory(u8SB, sizeof(u8SB));
	ZeroMemory(u8Him, sizeof(u8Him));
	ZeroMemory(u8Us, sizeof(u8Us));
}
// Reset()


// ************************************************************************************************
//
//	Function:	Announce
//
//	Usage:		The port just opened - let the far end know we're here
//
//	Notes:		UDP / Multicast: IAC NOP. Rival's Shell signs on for the first datagram from a new
//				address, and a NOP is a Telnet "nothing", so that's all it does.
//				TCP: nothing - connecting is enough (the Shell signs on when it accepts).
//
// ************************************************************************************************
//
void CTelnet::Announce(void)
{
	uint8_t u8Out[2] = { TELNET_IAC, TELNET_NOP };

	Reset();

	if ((pPort == NULL) || (pPort->pSocket == NULL))
		return;

	switch (pPort->pSocket->tsConfig.u8Type)
	{
		case SOCKET_UDP:
		case SOCKET_MULTICAST:
			pPort->Write(u8Out, sizeof(u8Out));
			break;

		default:
			break;
	}
}
// Announce()


// ************************************************************************************************
//
//	Function:	Received
//
//	Usage:		Look through what just arrived for IAC sequences, and answer them
//
//	Params:		pu8Data		- The bytes, as they came (left as they are)
//				u32Len		- How many
//
//	Notes:		Sequences can be split across reads, so the state carries over
//
// ************************************************************************************************
//
void CTelnet::Received(const uint8_t* pu8Data, uint32_t u32Len)
{
	uint8_t	u8Byte;

	if (pu8Data == NULL)
		return;

	while (u32Len--)
	{
		u8Byte = *pu8Data++;

		switch (u8State)
		{
			// Data - waiting for IAC
			//
			case TELNET_STATE_DATA:
				if (u8Byte == TELNET_IAC)
					u8State = TELNET_STATE_IAC;
				break;

			// Command
			//
			case TELNET_STATE_IAC:
				Command(u8Byte);
				break;

			// Option of WILL / WONT / DO / DONT
			//
			case TELNET_STATE_OPTION:
				Option(u8Cmd, u8Byte);
				u8State = TELNET_STATE_DATA;
				break;

			// Sub-negotiation: IAC SB <option> <data..> IAC SE
			//
			case TELNET_STATE_SB:
				if (u8Byte == TELNET_IAC)
					u8State = TELNET_STATE_SB_IAC;
				else if (u32SBLen < TELNET_SB_MAX)
					u8SB[u32SBLen++] = u8Byte;
				break;

			case TELNET_STATE_SB_IAC:
				if (u8Byte == TELNET_SE)
				{
					SubNegotiation();
					u8State = TELNET_STATE_DATA;
				}
				else
				{
					if ((u8Byte == TELNET_IAC) && (u32SBLen < TELNET_SB_MAX))		// <IAC><IAC> is a data 0xFF
						u8SB[u32SBLen++] = u8Byte;
					u8State = TELNET_STATE_SB;
				}
				break;

			default:
				u8State = TELNET_STATE_DATA;
				break;
		}
	}
}
// Received()


// ************************************************************************************************
//
//	Function:	Command
//
//	Usage:		The byte after an IAC
//
// ************************************************************************************************
//
void CTelnet::Command(uint8_t u8Byte)
{
	switch (u8Byte)
	{
		case TELNET_WILL:
		case TELNET_WONT:
		case TELNET_DO:
		case TELNET_DONT:
			u8Cmd = u8Byte;
			u8State = TELNET_STATE_OPTION;
			break;

		case TELNET_SB:
			u32SBLen = 0;
			u8State = TELNET_STATE_SB;
			break;

		default:								// NOP, GA, AYT, IAC IAC (a data 0xFF) .. nothing to say
			u8State = TELNET_STATE_DATA;
			break;
	}
}
// Command()


// ************************************************************************************************
//
//	Function:	Option
//
//	Usage:		Answer IAC <WILL / WONT / DO / DONT> <option> (see Telnet.hpp for what we say)
//
//	Notes:		u8Him / u8Us hold what we said last; nothing is sent when it wouldn't change
//
// ************************************************************************************************
//
void CTelnet::Option(uint8_t u8Command, uint8_t u8Option)
{
	BOOL	bYes;

	switch (u8Command)
	{
		// The far end will (or won't) do something
		//
		case TELNET_WILL:
			bYes = (u8Option == TELNET_OPT_ECHO) || (u8Option == TELNET_OPT_SUP_GO_AHEAD);
			if (u8Him[u8Option] != (bYes ? TELNET_SAID_YES : TELNET_SAID_NO))
			{
				u8Him[u8Option] = bYes ? TELNET_SAID_YES : TELNET_SAID_NO;
				Send(bYes ? TELNET_DO : TELNET_DONT, u8Option);
			}
			break;

		case TELNET_WONT:
			if (u8Him[u8Option] != TELNET_SAID_NO)
			{
				u8Him[u8Option] = TELNET_SAID_NO;
				Send(TELNET_DONT, u8Option);
			}
			break;

		// The far end wants us to do something
		//
		case TELNET_DO:
			bYes = (u8Option == TELNET_OPT_SUP_GO_AHEAD) || (u8Option == TELNET_OPT_TERMINAL_TYPE) || (u8Option == TELNET_OPT_NEGOTIATE_WND_SIZE);
			if (u8Us[u8Option] != (bYes ? TELNET_SAID_YES : TELNET_SAID_NO))
			{
				u8Us[u8Option] = bYes ? TELNET_SAID_YES : TELNET_SAID_NO;
				Send(bYes ? TELNET_WILL : TELNET_WONT, u8Option);
				if (bYes && (u8Option == TELNET_OPT_NEGOTIATE_WND_SIZE))
					SendWindowSize();
			}
			break;

		case TELNET_DONT:
			if (u8Us[u8Option] != TELNET_SAID_NO)
			{
				u8Us[u8Option] = TELNET_SAID_NO;
				Send(TELNET_WONT, u8Option);
			}
			break;

		default:
			break;
	}
}
// Option()


// ************************************************************************************************
//
//	Function:	SubNegotiation
//
//	Usage:		A whole IAC SB .. IAC SE has arrived (u8SB = the option, then its data)
//
//	Notes:		Only TTYPE SEND needs an answer: IAC SB TTYPE IS "ANSI" IAC SE
//
// ************************************************************************************************
//
void CTelnet::SubNegotiation(void)
{
	uint8_t		u8Out[8 + sizeof(TELNET_TERMINAL_TYPE)];
	uint32_t	u32Out = 0;

	if ((u32SBLen >= 2) && (u8SB[0] == TELNET_OPT_TERMINAL_TYPE) && (u8SB[1] == TELNET_SB_SEND) && pPort)
	{
		u8Out[u32Out++] = TELNET_IAC;
		u8Out[u32Out++] = TELNET_SB;
		u8Out[u32Out++] = TELNET_OPT_TERMINAL_TYPE;
		u8Out[u32Out++] = TELNET_SB_IS;
		memcpy(&u8Out[u32Out], TELNET_TERMINAL_TYPE, sizeof(TELNET_TERMINAL_TYPE) - 1);
		u32Out += sizeof(TELNET_TERMINAL_TYPE) - 1;
		u8Out[u32Out++] = TELNET_IAC;
		u8Out[u32Out++] = TELNET_SE;
		pPort->Write(u8Out, u32Out);
	}

	u32SBLen = 0;
}
// SubNegotiation()


// ************************************************************************************************
//
//	Function:	Send / SendWindowSize
//
//	Usage:		IAC <Cmd> <Option>, and IAC SB NAWS <cols> <rows> IAC SE
//
// ************************************************************************************************
//
void CTelnet::Send(uint8_t u8Command, uint8_t u8Option)
{
	uint8_t u8Out[3] = { TELNET_IAC, u8Command, u8Option };

	if (pPort)
		pPort->Write(u8Out, sizeof(u8Out));
}
// Send()


void CTelnet::SendWindowSize(void)
{
	uint8_t u8Out[9] = {
		TELNET_IAC, TELNET_SB, TELNET_OPT_NEGOTIATE_WND_SIZE,
		(uint8_t)(TELNET_WINDOW_COLS >> 8), (uint8_t)(TELNET_WINDOW_COLS & 0xFF),
		(uint8_t)(TELNET_WINDOW_ROWS >> 8), (uint8_t)(TELNET_WINDOW_ROWS & 0xFF),
		TELNET_IAC, TELNET_SE };

	if (pPort)
		pPort->Write(u8Out, sizeof(u8Out));
}
// SendWindowSize()

// Telnet.cpp
