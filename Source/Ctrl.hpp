// ************************************************************************************************
//
//	Copyright:  ChimeraTekk (Syntactics) @ 2023
//
//	File:		Ctrl.h
//
//	Author:		A. Jones
//
//	Date:		25 Dec/2018
//
//	Brief:		
//
//	Notes:		
//
// ************************************************************************************************

#pragma once

// *** I N C L U D E S ****************************************************************************

#include "Project.hpp"

extern "C" {
	#include "Base.h"
}

#include "UI.hpp"


// *** D E F I N E S ******************************************************************************

#define CTRL_SIGNATURE					0xC71C71C7

// <Tokenize Ctrl_Type>
//
#define	CTRL_TYPE_ROOT					0x00
#define	CTRL_TYPE_PANEL					0x01
#define	CTRL_TYPE_DIALOG				0x02
#define	CTRL_TYPE_GEAR					0x03
#define	CTRL_TYPE_MENU					0x04
#define	CTRL_TYPES						0x05				// <Ignore>
//
// </Tokenize>

// <Tokenize Ctrl_Attr>
//
#define	CTRL_ATTR_NONE					0x00000000
#define	CTRL_ATTR_ENABLED				0x00000001
#define	CTRL_ATTR_VISIBLE				0x00000002
#define	CTRL_ATTR_VISIBLE_ENABLED		0x00000003
//
// </Tokenize>


// *** M A C R O S ********************************************************************************

#define CTRL_VALID(X)		( (X) && (*((uint32_t*)(X)) == CTRL_SIGNATURE) )
#define CTRL_INVALID(X)		( ((X) == NULL) || (*((uint32_t*)(X)) != CTRL_SIGNATURE) )
#define CTRL_VALIDATE(X)	{ if ( ((X) == NULL) || ((X)->u32Signature != CTRL_SIGNATURE) ) return FALSE; }
#define CTRL_ENABLED(X)		( (X) && ((X)->u32Signature == CTRL_SIGNATURE) && ((X)->u32Attrs & CTRL_ATTR_ENABLED) )
#define CTRL_VISIBLE(X)		( (X) && ((X)->u32Signature == CTRL_SIGNATURE) && ((X)->u32Attrs & CTRL_ATTR_VISIBLE) )
#define CTRL_VE(X)			( (X) && ((X)->u32Signature == CTRL_SIGNATURE) && (((X)->u32Attrs & CTRL_ATTR_VISIBLE_ENABLED) == CTRL_ATTR_VISIBLE_ENABLED) )


// ************************************************************************************************
// ***                                         CCtrl                                            ***
// ************************************************************************************************

// *** CCtrl **************************************************************************************
//
class CCtrl : public CSurface
{
public:

	// Public Functions

										CCtrl(CCtrl* pMyParent, uint8_t u8MyType, char* szMyName);
	virtual								~CCtrl();
	virtual BOOL						SetName(char* szName);

	virtual uint32_t					SetAttrs(uint32_t u32On, uint32_t u32Off);
	virtual uint32_t					GetAttrs(uint32_t u32Mask);
	virtual BOOL						TestAttrs(uint32_t u32Mask);

	virtual uint64_t					SetFormat(uint64_t u64On, uint64_t u54Off);
	virtual uint32_t					SetBehaviour(uint32_t u32On, uint32_t u32Off);
	virtual BOOL						HasBehaviour(uint32_t u32Mask);
	virtual BOOL						SetVisible(BOOL bState);
	virtual BOOL						IsVisible(void);
	virtual BOOL						SetEnabled(BOOL bState);
	virtual BOOL						IsEnabled(void);
	virtual BOOL						IsAccessible(void);
		
	virtual BOOL						SetBounds(RECT* pBounds);
	virtual BOOL						SetPos(int32_t x, int32_t y);
	virtual BOOL						BoundsToMonitor(POINT* pPt);
	virtual BOOL						PtOnSurface(POINT pt);
	virtual BOOL						PtOnSurface(int32_t x, int32_t y);
	
	virtual POINT						MonitorToCtrl(POINT ptMonitor);	
	virtual BOOL						HandleMouseEnter(void);
	virtual BOOL						HandleMouseLeave(void);
	virtual BOOL						HandleMouseLDown(POINT ptMonitor);
	virtual BOOL						HandleMouseLUp(POINT ptMonitor);
	virtual BOOL						HandleMouseLDoubleClick(POINT ptMonitor);
	virtual BOOL						HandleMouseRDown(POINT ptMonitor);
	virtual BOOL						HandleMouseRUp(POINT ptMonitor);
	virtual BOOL						HandleMouseMove(POINT ptMonitor);
	virtual BOOL						HandleMouseWheel(POINT ptMonitor, int16_t s16Delta);	
	virtual BOOL						HandleKeyDown(KeyTranslation_t tsKey);
	virtual BOOL						HandleChar(KeyTranslation_t tsKey);

	virtual BOOL						OnSizeChanged(void);
	
	virtual BOOL						Finalize(void);

	virtual BOOL						Render(CSurface* pDS);
	
public:

	uint32_t							u32Signature;
	uint8_t								u8Type;
	CMonitor*							pMonitor;
	uint32_t							u32Attrs;
	uint64_t							u64Format;
	uint32_t							u32Behaviour;
	char*								szName;

	//									W;				// +
	//									H;				// | CSurface
	//									W2;				// |
	//									H2;				// +

	//									dx;				// +
	//									dy;				// |
	//									dw;				// | CPanel
	//									dh;				// |
	//									dw2;			// |
	//									dh2;			// +

	int32_t								tx;				// Text Offset
	int32_t								ty;				//

	// Mouse
	//
	POINT								ptMouseCtrl;
	POINT								ptMouseDownCtrl;

	// Family Tree
	//
	CCtrl*								pPanel;
	CCtrl*								pParent;
	CCtrl*								pPrev;
	CCtrl*								pNext;
	CCtrl*								pChildren;

};
// CCtrl

// Ctrl.h
