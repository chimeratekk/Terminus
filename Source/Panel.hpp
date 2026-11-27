// ************************************************************************************************
//
//	Copyright:  ChimeraTekk (Syntactics) @ 2023
//
//	File:		PanelView.h
//
//	Author:		A. Jones
//
//	Date:		26 Feb/2018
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

#include "UI.hpp"
#include "Ctrl.hpp"


// *** M A C R O S ********************************************************************************

#define PANEL_VALID(X)		( (X) && ((X)->u8Type == CTRL_TYPE_PANEL) )
#define PANEL_INVALID(X)	( ((X) == NULL) || ((X)->u8Type != CTRL_TYPE_PANEL) )
#define PANEL_VALIDATE(X)	{ if ( ((X) == NULL) || ((X)->u8Type != CTRL_TYPE_PANEL) ) return FALSE; }


// ************************************************************************************************
// ***                                       CPanel                                             ***
// ************************************************************************************************

class CPanel : public CCtrl
{
public:

	// Public Functions

						CPanel(CCtrl* pMyParent, char* szMyName);
	virtual			   ~CPanel();
	virtual BOOL		DestroyBuffers(void);
	virtual BOOL		Close(void) = 0;
	virtual void		RenderDebug(CSurface* pDS);
	virtual BOOL		PostRender(CSurface* pDS);

public:

	// Public Variables

	CMonitor*			pMonitor;
	COLORREF			cBack;
	CBrush*				pBrushBack;
};
// class CPanel

// Panel.hpp

