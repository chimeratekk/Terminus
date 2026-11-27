// ************************************************************************************************
//
//	Copyright @ 2023 - ChimeraTekk (Syntactics)
//
//	File:		PanelView.cpp
//
//	Author:		A. Jones
//
//	Date:		24 Feb/2023
//
//	Brief:		
//
//	Notes:		
//
// ************************************************************************************************

// *** I N C L U D E S ****************************************************************************

#include "Project.hpp"
#include "PanelView.hpp"
#include "Process.hpp"


// ************************************************************************************************
// ***                                     CPanelView                                           ***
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
//	Notes:
//
// ************************************************************************************************
//
CPanelView::CPanelView(CCtrl* pMyParent) : CPanel(pMyParent, "PanelView")
{
	CPanelView::pInstance = this;

	this->cBack = COLOR_RGB(10, 20, 30);

	this->pBrushBack = CBrush::New(this->cBack);

	SetVisible(TRUE);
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
}
// ~CPanelView()


// ************************************************************************************************
//
//	Function:	Open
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
BOOL CPanelView::Open(void)
{
//	if (g_pPanelWelcome)
//		g_pPanelWelcome->SetVisible(FALSE);

	return SetVisible(TRUE);
}
// Open()


// ************************************************************************************************
//
//	Function:	Close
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
BOOL CPanelView::Close(void)
{
//	if (g_pPanelWelcome)
//		g_pPanelWelcome->Open();
	
	return SetVisible(FALSE);
}
// Close()


// ************************************************************************************************
//
//	Function:	HandleMouseLDown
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
BOOL CPanelView::HandleMouseLDown(POINT ptMonitor)
{
	BOOL bHandled = CCtrl::HandleMouseLDown(ptMonitor);								// Generates ptMouseCtrl

	if (PtOnSurface(ptMouseCtrl))
	{
		
	}

	return bHandled;
}
// HandleMouseLDown()


// ************************************************************************************************
//
//	Function:	HandleMouseLUp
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
BOOL CPanelView::HandleMouseLUp(POINT ptMonitor)
{
	BOOL bHandled = CCtrl::HandleMouseLUp(ptMonitor);		// Generates ptMouseCtrl

	return bHandled;
}
// HandleMouseLUp()


// ************************************************************************************************
//
//	Function:	HandleMouseRUp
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
BOOL CPanelView::HandleMouseRUp(POINT ptMonitor)
{
	BOOL bHandled = CCtrl::HandleMouseRUp(ptMonitor);		// Generates ptMouseCtrl

	return bHandled;
}
// HandleMouseRUp()


// ************************************************************************************************
//
//	Function:	HandleMouseLDoubleClick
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
BOOL CPanelView::HandleMouseLDoubleClick(POINT ptMonitor)
{
	BOOL bHandled = CCtrl::HandleMouseLDoubleClick(ptMonitor);		// Generates ptMouseCtrl

	return bHandled;
}
// HandleMouseLDoubleClick()


// ************************************************************************************************
//
//	Function:	HandleMouseMove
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
BOOL CPanelView::HandleMouseMove(POINT ptMonitor)
{
	BOOL bHandled = CCtrl::HandleMouseMove(ptMonitor);

	return bHandled;
}
// HandleMouseMove()


// ************************************************************************************************
//
//	Function:	HandleMouseWheel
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
BOOL CPanelView::HandleMouseWheel(POINT ptMonitor, int16_t s16Delta)
{
	BOOL bHandled = CCtrl::HandleMouseWheel(ptMonitor, s16Delta);
	
	return bHandled;
}
// HandleMouseWheel()


// ************************************************************************************************
//
//	Function:	HandleKeyDown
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
BOOL CPanelView::HandleKeyDown(KeyTranslation_t tsKey)
{
	BOOL bHandled = CCtrl::HandleKeyDown(tsKey);

	return bHandled;
}
// HandleKeyDown()


// ************************************************************************************************
//
//	Function:	OnMouseLeave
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
BOOL CPanelView::OnMouseLeave(void)
{

	return TRUE;
}
// OnMouseLeave()


// ************************************************************************************************
//
//	Function:	Render
//
//	Usage:		
//
//	Params:		pDS		[IN]	Drawing Surface of Monitor
//
//	Returns:	
//
//	Notes:		
//
// ************************************************************************************************
//
BOOL CPanelView::Render(CSurface* pDS)
{
	Prep();

	// Clear
	//
	UI_FillRect(pDS, rSurface, pBrushBack);
//	RenderDebug(pDS);

	// FIXME

	PostRender(pDS);

	return TRUE;
}
// Render()

// PanelView.cpp

