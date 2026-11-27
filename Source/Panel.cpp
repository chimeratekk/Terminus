// ************************************************************************************************
//
//	Copyright @ 2023 - ChimeraTekk (Syntactics)
//
//	File:		Panel.cpp
//
//	Author:		A. Jones
//
//	Date:		1 April/2018
//
//	Brief:		
//
//	Notes:		
//
// ************************************************************************************************

// *** I N C L U D E S ****************************************************************************

#include "Project.hpp"

#include "Panel.hpp"
#include "UI.hpp"
#include "Monitor.hpp"


// ************************************************************************************************
// ***                                       CPanel                                             ***
// ************************************************************************************************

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
CPanel::CPanel(CCtrl* pMyParent, char* szMyName) : CCtrl(pMyParent, CTRL_TYPE_PANEL, szMyName)
{
	this->pMonitor = NULL;
	this->cBack = COLOR_RGB(30,30,30);
	this->pBrushBack = CBrush::New(cBack);

	SetVisible(FALSE);

	if (pMyParent)
	{
		this->pMonitor = pMyParent->pMonitor;
	}
}
// CPanel()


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
CPanel::~CPanel()
{
}
// ~CPanel()


// ************************************************************************************************
//
//	Function:	RenderDebug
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
void CPanel::RenderDebug(CSurface* pDS)
{
	char szText[MAX_PATH];
	UI_DrawRect(pDS, rSurface.left, rSurface.top, rSurface.right - 2, rSurface.bottom - 2, CPen::pPenYellow[1]);
	UI_DrawLine(pDS, rSurface.left, rSurface.top, rSurface.right - 2, rSurface.bottom - 2, CPen::pPenYellow[1]);
	SPrintf(szText, "%d,%d", rSurface.left, rSurface.top);
	UI_DrawText(pDS, szText, rSurface.left + 5, rSurface.top + 5, DT_LEFT | DT_TOP, COLOR_YELLOW, CFont::pFontMono[12]);
	SPrintf(szText, "%d,%d", WIDTH(rSurface), HEIGHT(rSurface));
	UI_DrawText(pDS, szText, rSurface.right - 5, rSurface.bottom - 5, DT_RIGHT | DT_BOTTOM, COLOR_YELLOW, CFont::pFontMono[12]);
}
// RenderDebug()


// ************************************************************************************************
//
//	Function:	PostRender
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
BOOL CPanel::PostRender(CSurface* pDS)
{
	if (pMonitor && pDS && pDS->hDC)
	{
		HDC hDCDest = GetWindowDC(pMonitor->hWnd);
		BitBlt(hDCDest,
			pMonitor->rBounds.left + rBounds.left,
			pMonitor->rBounds.top + rBounds.top,
			W,
			H,
			pDS->hDC,
			0,
			0,
			SRCCOPY);
		ReleaseDC(pMonitor->hWnd, hDCDest);
		return TRUE;
	}

	return FALSE;
}
// PostRender()


// ************************************************************************************************
//
//	Function:	DestroyBuffers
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
BOOL CPanel::DestroyBuffers(void)
{
	CSurface::DestroyBuffers();

	#ifdef USE_SDL

	if (sdlTexture)
	{
		SDL_DestroyTexture(sdlTexture);
		sdlTexture = NULL;
	}

	#endif // USE_SDL

	return TRUE;
}
// DestroyBuffers()


// Panel.cpp








