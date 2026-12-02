// ************************************************************************************************
//
//	Copyright @ 2026 - ChimeraTekk (Syntactics)
//
//	File:		VT100.cpp
//
//	Author:		A. Jones
//
//	Date:		29 Nov/2026
//
//	Brief:		Escape sequences for the Terminal view - see VT100.hpp
//
//	Notes:		Render Thread only (each window has its own VTState_t)
//
// ************************************************************************************************

// *** I N C L U D E S ****************************************************************************

#include "VT100.hpp"
#include "Telnet.hpp"


// *** F O R E C A S T ****************************************************************************

static void				VT_SGR(VTState_t* pVT);


// ************************************************************************************************
//
//	Function:	VT_Reset
//
//	Usage:		Back to the plain state, with this attribute
//
// ************************************************************************************************
//
void VT_Reset(VTState_t* pVT, uint32_t u32Attr)
{
	if (pVT == NULL)
		return;

	ZeroMemory(pVT, sizeof(VTState_t));
	pVT->u32Attr = u32Attr;
}
// VT_Reset()


// ************************************************************************************************
//
//	Function:	VT_Feed
//
//	Usage:		The next byte of the stream
//
//	Params:		pVT			- The window's state
//				u8Byte		- The byte
//				bTelnet		- The port has Telnet on (hide IAC sequences, and NUL)
//
//	Returns:	The byte to show (pVT->u32Attr is its attribute), or VT_SHOW_NOTHING
//
//	Notes:		A LF always comes back (whatever was under way stops), so lines here and in the
//				line index always agree
//
// ************************************************************************************************
//
int32_t VT_Feed(VTState_t* pVT, uint8_t u8Byte, BOOL bTelnet)
{
	if (pVT == NULL)
		return u8Byte;

	if (u8Byte == '\n')
	{
		pVT->u8State = VT_STATE_TEXT;
		return u8Byte;
	}

	switch (pVT->u8State)
	{
		// Text
		//
		case VT_STATE_TEXT:
			if (u8Byte == VT_ESC)
				pVT->u8State = VT_STATE_ESC;
			else if (bTelnet && (u8Byte == TELNET_IAC))
				pVT->u8State = VT_STATE_IAC;
			else if ((u8Byte == VT_BEL) || (bTelnet && (u8Byte == 0)))
				;
			else
				return u8Byte;
			break;

		// Esc - what kind of sequence
		//
		case VT_STATE_ESC:
			switch (u8Byte)
			{
				case '[':
					pVT->u8State = VT_STATE_CSI;
					pVT->u8Params = 0;
					pVT->bPrivate = FALSE;
					ZeroMemory(pVT->u16Params, sizeof(pVT->u16Params));
					break;

				case ']':	pVT->u8State = VT_STATE_OSC;		break;
				case '(':
				case ')':	pVT->u8State = VT_STATE_CHARSET;	break;
				case VT_ESC:									break;		// Esc Esc - still waiting
				default:	pVT->u8State = VT_STATE_TEXT;		break;		// Esc x - two bytes, gone
			}
			break;

		// Esc [ - parameters, then the final byte
		//
		case VT_STATE_CSI:
			if ((u8Byte >= '0') && (u8Byte <= '9'))
			{
				uint16_t* pu16 = &pVT->u16Params[pVT->u8Params];
				if (*pu16 < 10000)
					*pu16 = (uint16_t)(*pu16 * 10 + (u8Byte - '0'));
			}
			else if (u8Byte == ';')
			{
				if (pVT->u8Params < VT_PARAMS_MAX - 1)
					++pVT->u8Params;
			}
			else if ((u8Byte >= 0x3C) && (u8Byte <= 0x3F))									// ? < = >
				pVT->bPrivate = TRUE;
			else if ((u8Byte >= 0x40) && (u8Byte <= 0x7E))									// The final byte
			{
				if ((u8Byte == 'm') && !pVT->bPrivate)
					VT_SGR(pVT);
				pVT->u8State = VT_STATE_TEXT;
			}
			else if (u8Byte == VT_ESC)
				pVT->u8State = VT_STATE_ESC;												// Broken off - a new one starts
			break;																			// Intermediates, other controls: nothing

		// Esc ] .. BEL or Esc \ (a window title - not shown)
		//
		case VT_STATE_OSC:
			if (u8Byte == VT_BEL)
				pVT->u8State = VT_STATE_TEXT;
			else if (u8Byte == VT_ESC)
				pVT->u8State = VT_STATE_OSC_ESC;
			break;

		case VT_STATE_OSC_ESC:
			pVT->u8State = (u8Byte == '\\') ? VT_STATE_TEXT : VT_STATE_OSC;
			break;

		// Esc ( x, Esc ) x
		//
		case VT_STATE_CHARSET:
			pVT->u8State = VT_STATE_TEXT;
			break;

		// Telnet - IAC <cmd>, IAC <WILL..DONT> <option>, IAC SB .. IAC SE
		//
		case VT_STATE_IAC:
			switch (u8Byte)
			{
				case TELNET_WILL:
				case TELNET_WONT:
				case TELNET_DO:
				case TELNET_DONT:	pVT->u8State = VT_STATE_IAC_OPTION;	break;
				case TELNET_SB:		pVT->u8State = VT_STATE_IAC_SB;		break;
				case TELNET_IAC:	pVT->u8State = VT_STATE_TEXT;		return u8Byte;		// IAC IAC is a data 0xFF
				default:			pVT->u8State = VT_STATE_TEXT;		break;
			}
			break;

		case VT_STATE_IAC_OPTION:
			pVT->u8State = VT_STATE_TEXT;
			break;

		case VT_STATE_IAC_SB:
			if (u8Byte == TELNET_IAC)
				pVT->u8State = VT_STATE_IAC_SB_IAC;
			break;

		case VT_STATE_IAC_SB_IAC:
			pVT->u8State = (u8Byte == TELNET_SE) ? VT_STATE_TEXT : VT_STATE_IAC_SB;
			break;

		default:
			pVT->u8State = VT_STATE_TEXT;
			break;
	}

	return VT_SHOW_NOTHING;
}
// VT_Feed()


// ************************************************************************************************
//
//	Function:	VT_SGR
//
//	Usage:		Esc [ {n;n..} m - set the attribute (see VT100.hpp for what's understood)
//
// ************************************************************************************************
//
void VT_SGR(VTState_t* pVT)
{
	uint32_t	u32Attr = pVT->u32Attr;
	uint32_t	u32Count = (uint32_t)pVT->u8Params + 1;							// Esc[m is Esc[0m
	uint32_t	i;
	uint16_t	p;

	for (i = 0; i < u32Count; ++i)
	{
		p = pVT->u16Params[i];

		if (p == 0)									u32Attr = VT_ATTR_DEFAULT;
		else if (p == 1)							u32Attr |= VT_ATTR_BRIGHT;
		else if ((p == 2) || (p == 22))				u32Attr &= ~VT_ATTR_BRIGHT;
		else if (p == 7)							u32Attr |= VT_ATTR_REVERSE;
		else if (p == 27)							u32Attr &= ~VT_ATTR_REVERSE;
		else if ((p >= 30) && (p <= 37))			u32Attr = (u32Attr & ~VT_ATTR_FG_MASK) | (uint32_t)(p - 30 + 1);
		else if (p == 39)							u32Attr &= ~VT_ATTR_FG_MASK;
		else if ((p >= 40) && (p <= 47))			u32Attr = (u32Attr & ~VT_ATTR_BG_MASK) | ((uint32_t)(p - 40 + 1) << VT_ATTR_BG_SHIFT);
		else if (p == 49)							u32Attr &= ~VT_ATTR_BG_MASK;
		else if ((p >= 90) && (p <= 97))			u32Attr = (u32Attr & ~VT_ATTR_FG_MASK) | (uint32_t)(p - 90 + 8 + 1);
		else if ((p >= 100) && (p <= 107))			u32Attr = (u32Attr & ~VT_ATTR_BG_MASK) | ((uint32_t)(p - 100 + 8 + 1) << VT_ATTR_BG_SHIFT);
		else if ((p == 38) || (p == 48))
		{
			// 38;5;n / 48;5;n - of the 256, the first 16 are ours. 38;2;r;g;b - skipped.
			//
			if ((i + 2 < u32Count) && (pVT->u16Params[i + 1] == 5))
			{
				uint16_t n = pVT->u16Params[i + 2];
				if (n < 16)
				{
					if (p == 38)
						u32Attr = (u32Attr & ~VT_ATTR_FG_MASK) | (uint32_t)(n + 1);
					else
						u32Attr = (u32Attr & ~VT_ATTR_BG_MASK) | ((uint32_t)(n + 1) << VT_ATTR_BG_SHIFT);
				}
				i += 2;
			}
			else if ((i + 1 < u32Count) && (pVT->u16Params[i + 1] == 2))
				i += 4;
		}
		// 4 underline, 5 blink, 8 hidden .. not shown
	}

	pVT->u32Attr = u32Attr;
}
// VT_SGR()

// VT100.cpp
