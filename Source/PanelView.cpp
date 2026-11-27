// ************************************************************************************************
//
//	Copyright (C) 2026 - Syntactics
//
//	File:		PanelView.cpp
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

// *** I N C L U D E S ****************************************************************************

#include "Project.hpp"
#include "PanelView.hpp"
#include "Monitor.hpp"


// ************************************************************************************************
// ***                                       CPanelView                                         ***
// ************************************************************************************************

CPanelView* CPanelView::pInstance = NULL;


// ************************************************************************************************
//
//	Function:	Constructor
//
//	Usage:
//
//	Params:
//
//	Returns:
//
//	Notes:		OnSizeChanged() (Project.cpp) gives it the whole window
//
// ************************************************************************************************
//
CPanelView::CPanelView(CCtrl* pMyParent) : CPanel(pMyParent, (char*)"PanelView", PANEL_CLASS_VIEW)
{
	CPanelView::pInstance = this;

	this->cBack = COLOR_RGB(10, 20, 30);							// Terminus' original deep navy
	this->cHint = COLOR_RGB(60, 84, 108);

	this->pBrushBack = CBrush::New(this->cBack);
}
// CPanelView()


// ************************************************************************************************
//
//	Function:	Destructor
//
//	Usage:
//
//	Params:
//
//	Returns:
//
//	Notes:
//
// ************************************************************************************************
//
CPanelView::~CPanelView()
{
	if (CPanelView::pInstance == this)
		CPanelView::pInstance = NULL;
}
// ~CPanelView()


// ************************************************************************************************
//
//	Function:	Render
//
//	Usage:
//
//	Params:		pDS		- The Monitor's Surface
//
//	Returns:	TRUE
//
//	Notes:		Just the background and the name, centred
//
// ************************************************************************************************
//
BOOL CPanelView::Render(CSurface* pDS)
{
	Prep();

	UI_FillRect(pDS, rSurface, pBrushBack);
	UI_DrawText(pDS, (char*)SZ_BUILD_NAME, HALF(WIDTH(rSurface)), HALF(HEIGHT(rSurface)), DT_CENTER|DT_VCENTER, cHint, CFont::pFontNormal);

	PostRender(pDS);

	return TRUE;
}
// Render()

// PanelView.cpp
