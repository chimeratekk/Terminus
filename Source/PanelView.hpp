// ************************************************************************************************
//
//	Copyright (C) 2026 - Syntactics
//
//	File:		PanelView.hpp
//
//	Author:		A. Jones
//
//	Date:		19 November, 2026
//
//	Brief:		The main area - fills the window
//
//	Notes:		Blank for now. It will show the Session's traffic.
//
// ************************************************************************************************

#pragma once


// *** I N C L U D E S ****************************************************************************

extern "C" {
	#include "Base.h"
};

#include "Panel.hpp"
#include "UI.hpp"


// ************************************************************************************************
// ***                                       CPanelView                                         ***
// ************************************************************************************************

class CPanelView : public CPanel
{
public:		// Public Virtual Functions

							CPanelView(CCtrl* pMyParent);
	virtual				   ~CPanelView();

public:		// Public Functions

	BOOL					Render(CSurface* pDS);

public:		// Public Variables

	static CPanelView*		pInstance;

	COLORREF				cHint;
};
// class CPanelView

// PanelView.hpp
