// ************************************************************************************************
//
//	Copyright:  ChimeraTekk (Syntactics) @ 2026
//
//	File:		VT100.hpp
//
//	Author:		A. Jones
//
//	Date:		29 Nov/2026
//
//	Brief:		Reads the escape sequences out of a byte stream for the Terminal view - colours
//				(<Esc>[..m) are kept as an attribute per character, everything else is hidden.
//
//	Notes:		Rival's ShellVT100Attr() / ShellVT100Filter() (Shell.c) are the reference: the Shell
//				colours its output with <Esc>[{n}m (VT100_ATTR_xxx in Port_c.h).
//
//				Understood:	<Esc>[ {n;n..} m	SGR		0 reset, 1 bright, 2 dim (off again), 7 reverse,
//														22 normal, 27 reverse off,
//														30-37 / 90-97 foreground, 39 default,
//														40-47 / 100-107 background, 49 default,
//														38;5;n / 48;5;n (n < 16), 38;2;r;g;b skipped
//				Hidden:		<Esc>[ .. any other final	(cursor moves, clear, erase line ..)
//							<Esc>] .. BEL / <Esc>\		(window title)
//							<Esc>( x, <Esc>) x			(character sets)
//							<Esc> x						(anything else, two bytes)
//							IAC ..						(Telnet, when the port has it on - see Telnet.hpp)
//							BEL, and NUL on Telnet		(Telnet sends CR NUL)
//
//				A LF always comes through (and ends any sequence it lands in), so a line starts in
//				the plain state with only its attribute carried over - that's what the line index
//				remembers for each line.
//
//				VTState_t is plain data: all zero = the start (no colour, nothing pending).
//
// ************************************************************************************************

#pragma once

// *** I N C L U D E S ****************************************************************************

extern "C" {
	#include "Base.h"
};


// *** D E F I N E S ******************************************************************************

// An attribute (one per character): foreground and background colour (0 = the skin's own,
// 1..16 = tsVTColours[0..15]) and flags
//
#define VT_ATTR_DEFAULT					0x00000000UL		// Skin's colours, nothing set
#define VT_ATTR_FG_MASK					0x000000FFUL
#define VT_ATTR_BG_MASK					0x0000FF00UL
#define VT_ATTR_BG_SHIFT				8
#define VT_ATTR_BRIGHT					0x00010000UL		// 1 - a dark foreground shows as its bright one
#define VT_ATTR_REVERSE					0x00020000UL		// 7

#define VT_ATTR_FG(A)					((uint8_t)((A) & VT_ATTR_FG_MASK))
#define VT_ATTR_BG(A)					((uint8_t)(((A) & VT_ATTR_BG_MASK) >> VT_ATTR_BG_SHIFT))

#define VT_SHOW_NOTHING					-1					// VT_Feed(): the byte was part of a sequence

#define VT_PARAMS_MAX					16					// SGR parameters kept (more are ignored)

#define VT_STATE_TEXT					0
#define VT_STATE_ESC					1					// Had Esc
#define VT_STATE_CSI					2					// Esc [ ..
#define VT_STATE_OSC					3					// Esc ] .. (ends with BEL or Esc \)
#define VT_STATE_OSC_ESC				4					// Esc inside an OSC
#define VT_STATE_CHARSET				5					// Esc ( or Esc ) - one more byte
#define VT_STATE_IAC					6					// Telnet: had IAC
#define VT_STATE_IAC_OPTION				7					// Telnet: had IAC WILL / WONT / DO / DONT
#define VT_STATE_IAC_SB					8					// Telnet: inside IAC SB ..
#define VT_STATE_IAC_SB_IAC				9					// Telnet: IAC inside an SB

#define VT_ESC							0x1B
#define VT_BEL							0x07


// *** T Y P E D E F S ****************************************************************************

typedef struct VTState_t
{
	uint8_t					u8State;							// VT_STATE_xxx
	uint32_t				u32Attr;							// Colours / flags for the next character shown
	uint16_t				u16Params[VT_PARAMS_MAX];			// CSI parameters so far
	uint8_t					u8Params;							// .. how many (the one being read is u8Params)
	BOOL					bPrivate;							// CSI had ? < = > - not an SGR
} VTState_t;


// *** P R O T O T Y P E S ************************************************************************

void					VT_Reset(VTState_t* pVT, uint32_t u32Attr);					// Plain state, this attribute
int32_t					VT_Feed(VTState_t* pVT, uint8_t u8Byte, BOOL bTelnet);			// The byte to show, or VT_SHOW_NOTHING

// VT100.hpp
