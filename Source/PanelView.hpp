// ************************************************************************************************
//
//	Copyright:  ChimeraTekk (Syntactics) @ 2023
//
//	File:		PanelView.h
//
//	Author:		A. Jones
//
//	Date:		24 Feb, 2023
//
//	Brief:		
//
//	Notes:		
//
// ************************************************************************************************

#if !defined(PANELVIEW_H__INCLUDED_)
#define PANELVIEW_H__INCLUDED_

// *** I N C L U D E S ****************************************************************************

extern "C" {
	#include "Base.h"
	#include "Scheduler_Types.h"
	#include "M_SYS_Types.h"
};

#include "Panel.hpp"
#include "UI.hpp"
#include "Monitor.hpp"


// *** D E F I N E S ******************************************************************************

#define PANEL_VIEW_WIDTH		520
#define PANEL_VIEW_HEIGHT		420


// *** F O R E C A S T ****************************************************************************

class CMonitor;
class CPen;
class CBrush;


// ************************************************************************************************
// ***                                     CPanelView                                           ***
// ************************************************************************************************

class CPanelView : public CPanel
{
public:		// Public Static Members

	static CPanelView*		pInstance;

public:		// Public Virtual Functions

							CPanelView(CCtrl* pMyParent);
	virtual				   ~CPanelView();

public:		// Public Functions

	BOOL					Open(void);
	BOOL					Close(void);
	
	BOOL					HandleMouseLDown(POINT ptMonitor);
	BOOL					HandleMouseLUp(POINT ptMonitor);
	BOOL					HandleMouseRUp(POINT ptMonitor);
	BOOL					HandleMouseLDoubleClick(POINT ptMonitor);
	BOOL					HandleMouseMove(POINT ptMonitor);
	BOOL					HandleMouseWheel(POINT ptMonitor, int16_t s16Delta);
	BOOL					HandleKeyDown(KeyTranslation_t tsKey);

	BOOL					OnMouseLeave(void);
			
	BOOL					Render(CSurface* pDS);

public:		// Public Members

};

#endif // PANELVIEW_H__INCLUDED_

// PanelView.hpp