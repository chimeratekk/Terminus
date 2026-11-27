// *** I N C L U D E S ****************************************************************************

#include "Project.hpp"
#include "Monitor.hpp"

extern "C" {
	#include "Log.h"
	#include "Version.h"
	#include "StringsW.h"
	#include "App_Types.h"
	#include "M_SYS_Types.h"
//	#include "SDL2.h"
}

#include "UI.hpp"
#include "Panel.hpp"


// *** S T A T I C S ******************************************************************************

DWORD					CMonitor::dwMonitorCount = 0;
MonitorContext_t		CMonitor::context[MONITOR_MAX] = { 0 };
CMonitor*				CMonitor::pPrimary = NULL;
CMonitor*				CMonitor::pSecondary = NULL;
Thread_t*				CMonitor::pThreadVisible;
HCURSOR					CMonitor::hCursor[CURS_COUNT] = { 0 };
Mutex_t					CMonitor::tsMutex = { 0 };


// ************************************************************************************************
// ***                                   class CMonitor                                         ***
// ************************************************************************************************

// ************************************************************************************************
//
//	Function:	Constructor
//
//	Usage:		Created in EnumMonitors so we know nothing about system
//
//	Params:
//
//	Returns:	
//
//	Notes:		
//
// ************************************************************************************************
//
CMonitor::CMonitor(char* _szMonitorName, uint32_t u32Flags, MonitorContext_t* pContext) : CSurface(NULL)
{
	int32_t	dw;
	int32_t	dh;

	this->u32Signature = MONITOR_SIGNATURE;
	this->u16PumpHead = 0;
	this->u16PumpTail = 0;
	this->u32MsgSeq = 0;

	this->szMonitorName = StringMalloc(_szMonitorName);
	this->bRenderEnabled = FALSE;
	this->u32RenderFrame = 0;
	this->u32Flags = u32Flags;
	this->dDPIScale = 1.0;
	this->hWnd = NULL;

	memcpy(&this->myContext, pContext, sizeof(MonitorContext_t));

	this->pThreadVisible = NULL;
	this->pThreadProcess = NULL;
	this->pZOrder = NULL;

	this->pCtrlCapture = NULL;
	this->pCtrlNewHover = NULL;
	this->pCtrlHover = NULL;

	this->pRToolTip = NULL;
	this->cToolTip = COLOR_UNDEFINED;
	this->pFToolTip = NULL;
	this->szTooltip = NULL;

	this->cHelpFore = COLOR_ORANGE;
	this->cHelpCaption = COLOR_RGB(200, 220, 200);
	this->cHelpDim = COLOR_ARGB(180, 255, 155, 0);
	this->cHelpBack = COLOR_ARGB(64, 20, 25, 20);
	this->pBrushHelpShader = CBrush::New(this->cHelpBack);

	// Initialize COM
	//
	CoInitialize(NULL);

	// Create a hWnd
	//
	if (this->u32Flags & MONITOR_FLAG_PRIMARY)
	{
		// Load from Registry
		//
//		Reg_Load(this);

		// Default Monitor Size from Registry
		//
		dw = pContext->mi.rcMonitor.right - pContext->mi.rcMonitor.left;
		dh = pContext->mi.rcMonitor.bottom - pContext->mi.rcMonitor.top;

		// RES_HDTV_1280x720
		//
		Resolution_t* pRes = ResolutionFindByWH(w, h);
		if (pRes)
		{
			dw = pRes->w;
			dh = pRes->h;
			this->pResolution = pRes;
		}
		else
		{
			LogPrintf(LOG_INFO, "Monitor: %dx%d \"Unknown\"", w, h);
		}

		// Set Border / (Handles Maximize)
		//
		this->hWnd = CreateWindow(
			TEXT(SZ_WND_CLASS_PRIMARY),
			L"Primary",
			WS_OVERLAPPEDWINDOW,
			CW_USEDEFAULT, 
			CW_USEDEFAULT,
			CW_USEDEFAULT,
			CW_USEDEFAULT,
			NULL, 
			NULL,
			g_hInst, 
			NULL);

		g_hWnd = this->hWnd;		// Primary is the Main Window

		// Load this Monitor from Registry
		//
		Reg_Load(this);
	}
	else if (this->u32Flags & MONITOR_FLAG_SECONDARY)
	{
		this->hWnd = CreateWindowEx(
			WS_EX_ACCEPTFILES,
			TEXT(SZ_WND_CLASS_SECONDARY),
			L"",
			WS_OVERLAPPEDWINDOW | WS_BORDER,
			CW_USEDEFAULT, 0,
			600, 200,
			NULL, NULL,
			g_hInst, NULL);
	}

	HICON hIcon = LoadIcon(g_hInst, MAKEINTRESOURCE(IDI_SIM));
	SendMessage(g_hWnd, WM_SETICON, ICON_SMALL, (LPARAM)hIcon);
	SendMessage(g_hWnd, WM_SETICON, ICON_BIG, (LPARAM)hIcon);

	// Setup Monitor DC
	//
	HDC _hDC = GetDC(hWnd);
	ConfigDC(_hDC);
	ReleaseDC(hWnd, hDC);

	// LPARAM Pointer to pMonitor
	//
	SetWindowLongPtrA(this->hWnd, GWLP_USERDATA, (LONG_PTR)this);

	// Fonts belong to Monitors as they have different DPI
	//
	CFont::ClassInit(this);		// DPIScale
}
// CMonitor()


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
CMonitor::~CMonitor()
{
	Shutdown();

	// Destroy Monitor
	//
	this->szMonitorName = StringFree(this->szMonitorName);
	this->szTooltip = StringFree(this->szTooltip);
}
// ~CMonitor()


// ************************************************************************************************
//
//	Function:	ClassInit
//
//	Usage:		
//
//	Params:
//
//	Returns:	
//
//	Notes:		static
//
// ************************************************************************************************
//
BOOL CMonitor::ClassInit(void)
{
	char szFileName[MAX_PATH];

	App_ResolveResource(szFileName, "Reticle-1x1-01.cur");

	// Cursors (Static)
	//
	CMonitor::hCursor[CURS_NO_CHANGE] = NULL;
	CMonitor::hCursor[CURS_ARROW] = LoadCursor(NULL, IDC_ARROW);
	CMonitor::hCursor[CURS_IBEAM] = LoadCursor(NULL, IDC_IBEAM);
	CMonitor::hCursor[CURS_WAIT] = LoadCursor(NULL, IDC_WAIT);
	CMonitor::hCursor[CURS_CROSSHAIR] = LoadCursorFromFileA(szFileName);
	CMonitor::hCursor[CURS_WAITARROW] = LoadCursor(NULL, IDC_APPSTARTING);
	CMonitor::hCursor[CURS_SIZENWSE] = LoadCursor(NULL, IDC_SIZENWSE);
	CMonitor::hCursor[CURS_SIZENESW] = LoadCursor(NULL, IDC_SIZENESW);
	CMonitor::hCursor[CURS_SIZEWE] = LoadCursor(NULL, IDC_SIZEWE);
	CMonitor::hCursor[CURS_SIZENS] = LoadCursor(NULL, IDC_SIZENS);
	CMonitor::hCursor[CURS_SIZEALL] = LoadCursor(NULL, IDC_SIZEALL);

	// Enumerate
	//
	#if defined(USE_DIRECTSHOW) && defined(USE_GSTREAMER)
	EnumerateVideoSources();
	#else
	CMonitor::EnumAllMonitors();
	#endif

	return TRUE;
}
// ClassInit()


// ************************************************************************************************
//
//	Function:	MyMonitorEnumProc
//
//	Usage:		
//
//	Params:
//
//	Returns:	
//
//	Notes:		static
//
// ************************************************************************************************
//
int CALLBACK MyMonitorEnumProc(HMONITOR hMonitor, HDC hDC, RECT* pRect, LPARAM lParam)
{
	UNUSED(hMonitor);
	UNUSED(hDC);
	UNUSED(pRect);
	UNUSED(lParam);

	++CMonitor::dwMonitorCount;

	return TRUE;
}
// MyMonitorEnumProc()


// ************************************************************************************************
//
//	Function:	MyDisplayEnumProc
//
//	Usage:		
//
//	Params:
//
//	Returns:	
//
//	Notes:		static
//
// ************************************************************************************************
//
int CALLBACK MyDisplayEnumProc(HMONITOR hMonitor, HDC hDC, RECT* pRect, LPARAM lParam)
{
	MonitorContext_t* pContext = (MonitorContext_t*)lParam;

	ASSERT(pContext);

	pContext->hMonitor = hMonitor;
	pContext->hDC = hDC;
	pContext->rect = *pRect;

	// Monitor Info
	//
	pContext->mi.cbSize = sizeof(MONITORINFO);
	GetMonitorInfo(pContext->hMonitor, &pContext->mi);
	
	// Display Device
	//
	pContext->dd.cb = sizeof(DISPLAY_DEVICEA);
	EnumDisplayDevicesA(NULL, pContext->dwDevNum, (PDISPLAY_DEVICEA)&pContext->dd, 0);

	return TRUE;
}
// MyDisplayEnumProc()


// ************************************************************************************************
//
//	Function:	EnumAllMonitors
//
//	Usage:		Windows Version
//
//	Params:
//
//	Returns:	
//
//	Notes:		static
//
// ************************************************************************************************
//
BOOL CMonitor::EnumAllMonitors(void)
{
	CMonitor*			pMonitor;
	DWORD				dwDevNum = 0;
	MonitorContext_t*	pMonitorContext;
	DWORD				dwStateFlags = 0;
	
	// Count Monitors
	//
	EnumDisplayMonitors(NULL, NULL, MyMonitorEnumProc, NULL);
	if (CMonitor::dwMonitorCount == 0)
		RETURN_SILENTFAIL(FALSE);

	// Enumerate Displays (Grabs all Monitor, Virtual and Not Attached)
	//
	CMonitor::context[dwDevNum].dwDevNum = dwDevNum;
	while (EnumDisplayMonitors(NULL, NULL, MyDisplayEnumProc, (LPARAM)&CMonitor::context[dwDevNum]) && (dwDevNum < CMonitor::dwMonitorCount))
	{
		++dwDevNum;
		CMonitor::context[dwDevNum].dwDevNum = dwDevNum;	// Setup Next Context
	}

	// Create Monitors
	//
	dwDevNum = 0;
	while (dwDevNum < CMonitor::dwMonitorCount)
	{
		pMonitorContext = &CMonitor::context[dwDevNum];
		dwStateFlags = pMonitorContext->dd.StateFlags;

		// Attached and Non-Virtual Monitor
		//
		if ((dwStateFlags & DISPLAY_DEVICE_ATTACHED_TO_DESKTOP) && ((dwStateFlags & DISPLAY_DEVICE_MIRRORING_DRIVER) == 0))
		{
			if (dwStateFlags & DISPLAY_DEVICE_PRIMARY_DEVICE)
			{
				pMonitor = CMonitor::pPrimary = new CMonitor("Primary", MONITOR_FLAG_PRIMARY | MONITOR_FLAG_VISIBLE, pMonitorContext);
			}
			else  // Secondary (not Currently used)
			{
//				pMonitor = CMonitor::pSecondary =  new CMonitor("Secondary", MONITOR_FLAG_SECONDARY | MONITOR_FLAG_VISIBLE, pMonitorContext);
			}
		}

		++dwDevNum;
	}

	return TRUE;
}
// EnumAllMonitors()


// ************************************************************************************************
//
//	Function:	Shutdown
//
//	Usage:		Static function to End Processing Thread
//
//	Params:
//
//	Returns:	
//
//	Notes:		static
//
// ************************************************************************************************
//
BOOL CMonitor::Shutdown(void)
{
	// Signal Shutdown
	//
	if (CMonitor::pPrimary)
		Thread_SetEnabled(CMonitor::pPrimary->pThreadProcess, FALSE);

	if (CMonitor::pSecondary)
		Thread_SetEnabled(CMonitor::pSecondary->pThreadProcess, FALSE);

	// Wait for Termination
	//
	if (CMonitor::pSecondary)
		while (THREAD_RUNNING(CMonitor::pSecondary->pThreadProcess))
			Sleep(10);

	if (CMonitor::pPrimary)
		while (THREAD_RUNNING(CMonitor::pPrimary->pThreadProcess))
			Sleep(10);

	CFont::ClassShutdown();

	return TRUE;
}
// Shutdown()


// ************************************************************************************************
//
//	Function:	Lock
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
BOOL CMonitor::Lock(BOOL bState)
{
	if (bState)
		Mutex_Enter(&tsMutex);
	else
		Mutex_Exit(&tsMutex);

	return (tsMutex.cs.LockCount != 0);
}
//
// Lock()


// ************************************************************************************************
// ***                                  Non-Static Functions                                    ***
// ************************************************************************************************

// ************************************************************************************************
//
//	Function:	IsPrimary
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
BOOL CMonitor::IsPrimary(void)
{
	return ((u32Flags & MONITOR_FLAG_PRIMARY) == MONITOR_FLAG_PRIMARY);
}
// IsPrimary()


// ************************************************************************************************
//
//	Function:	IsSecondary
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
BOOL CMonitor::IsSecondary(void)
{
	return ((u32Flags & MONITOR_FLAG_SECONDARY) == MONITOR_FLAG_SECONDARY);
}
// IsSecondary()


// ************************************************************************************************
//
//	Function:	SetBorder
//
//	Usage:		
//
//	Params:		w		- Desired Width
//				h		- Desired Height
//				W		- Monitor Width
//				dh		- Monitor Height
//	Returns:	
//
//	Notes:
//
// ************************************************************************************************
//
BOOL CMonitor::SetBorder(int32_t sw, int32_t sh)
{
	int32_t		dw;
	int32_t		dh;
	WINDOWINFO	wi;

	// Window Details
	//
	ZeroMemory(&wi, sizeof(WINDOWINFO));
	wi.cbSize = sizeof(WINDOWINFO);
	GetWindowInfo(hWnd, &wi);

	dw = WIDTH(myContext.mi.rcMonitor);
	dh = HEIGHT(myContext.mi.rcMonitor);

	// Downsize Window to fit on Screen

	if (sw > dw)
	{
		wi.rcWindow.right = wi.rcWindow.left + dw;
		sw = dw;
	}
	if (sh > dh)
	{
		wi.rcWindow.bottom = wi.rcWindow.top + dh;
		sh = dh;
	}

	// Translate Window so it is inside Monitor

	if (wi.rcWindow.left < 0)
	{
		wi.rcWindow.left = 0;
		wi.rcWindow.right = sw;
	}

	if (wi.rcWindow.right > dw)
	{
		wi.rcWindow.right = dw;
		wi.rcWindow.left = dw - sw;
	}

	if (wi.rcWindow.top < 0)
	{
		wi.rcWindow.top = 0;
		wi.rcWindow.bottom = sh;
	}

	if (wi.rcWindow.top > dh)
	{
		wi.rcWindow.top = dh - sh;
		wi.rcWindow.bottom = dh;
	}

	// Was Maximized - Can it stay so with the new Screen Size?
	//
	if ((wi.dwStyle & WS_MAXIMIZE) && ((ABS(dw - sw) > 10) || (ABS(dh - sh) > 10)))
		wi.dwStyle &= ~WS_MAXIMIZE;

	// Maximized (No Border)
	//	
	if (wi.dwStyle & WS_MAXIMIZE)
	{
		wi.rcWindow.left = myContext.mi.rcMonitor.left;
		wi.rcWindow.right = myContext.mi.rcMonitor.right;
		wi.rcWindow.top = myContext.mi.rcMonitor.top;
		wi.rcWindow.bottom = myContext.mi.rcMonitor.bottom;
		sw = WIDTH(wi.rcWindow);
		sh = HEIGHT(wi.rcWindow);
		wi.dwStyle &= ~(WS_CAPTION | WS_THICKFRAME | WS_BORDER | WS_SYSMENU | WS_MINIMIZEBOX);
		wi.dwStyle |= WS_POPUP | WS_CLIPSIBLINGS | WS_CLIPCHILDREN | WS_MAXIMIZE;
		SetWindowPos(hWnd, HWND_TOP, wi.rcWindow.left, wi.rcWindow.top, sw, sh, SWP_NOZORDER | SWP_FRAMECHANGED);
	}

	// Border (Not Maximized)
	//
	else
	{
		wi.dwStyle |= WS_CAPTION | WS_THICKFRAME | WS_BORDER | WS_SYSMENU | WS_MINIMIZEBOX | WS_CLIPSIBLINGS | WS_CLIPCHILDREN;
		SetWindowPos(hWnd, HWND_TOP, wi.rcWindow.left, wi.rcWindow.top, sw, sh, SWP_NOZORDER | SWP_FRAMECHANGED);
	}

	SetWindowLongPtr(hWnd, GWL_STYLE, wi.dwStyle);

	return (hWnd != NULL);
}
// SetBorder()


// ************************************************************************************************
//
//	Function:	BringToTop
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
BOOL CMonitor::BringToTop(CPanel* pPanel)
{
	BOOL bHandled = FALSE;

	Lock(TRUE);

	if (pZOrder && (pZOrder != pPanel))
	{		
		DeLinkFromZOrder(pPanel);
		LinkInFront(pPanel);
		bHandled = TRUE;
	}

	Lock(FALSE);

	return bHandled;
}
// BringToTop()


// ************************************************************************************************
//
//	Function:	SendToBottom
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
BOOL CMonitor::SendToBottom(CPanel* pPanel, BOOL bHide)
{
	UNUSED(bHide);

	BOOL bHandled = FALSE;

	Lock(TRUE);

	if (pZOrder)
	{		
		DeLinkFromZOrder(pPanel);
		LinkAtEnd(pPanel);
		bHandled = TRUE;
	}

	Lock(FALSE);

	return bHandled;
}
// SendToBottom()


// ************************************************************************************************
//
//	Function:	PushThreadMessage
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
BOOL CMonitor::PushThreadMessage(uint32_t u32Msg, WPARAM wParam, LPARAM lParam)
{
	MonitorMsg_t* pMsg = NULL;

	pMsg = &msgPump[u16PumpHead];

	++u16PumpHead;
	if (u16PumpHead >= MONITOR_PUMP_MAX)
		u16PumpHead = 0;

	pMsg->u32Msg = u32Msg;
	pMsg->wParam = wParam;
	pMsg->lParam = lParam;
	pMsg->u32Seq = u32MsgSeq++;

	return TRUE;
}
// PushThreadMessage()


// ************************************************************************************************
//
//	Function:	GetThreadMessage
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
BOOL CMonitor::GetThreadMessage(MonitorMsg_t* pMsg)
{
	MonitorMsg_t* pM;

	ASSERT(pMsg);

	if (u16PumpHead == u16PumpTail)		// Circular Buffer is Empty
		return FALSE;

	pM = &msgPump[u16PumpTail];			// Mutex is in Monitor Process Thread
	u16PumpTail = u16PumpTail + 1;
	if (u16PumpTail >= MONITOR_PUMP_MAX)
		u16PumpTail = 0;

	pMsg->u32Msg = pM->u32Msg;
	pMsg->wParam = pM->wParam;
	pMsg->lParam = pM->lParam;
	pMsg->u32Seq = pM->u32Seq;

	return TRUE;
}
// GetThreadMessage()


// ************************************************************************************************
//
//	Function:	GetTopPanel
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
CPanel* CMonitor::GetTopPanel(void)
{
	return pZOrder;
}
// GetTopPanel()


// ************************************************************************************************
//
//	Function:	FindPanelByName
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
CPanel* CMonitor::FindPanelByName(char* szPanel)
{
	CPanel* pPanel = pZOrder;
	while (pPanel && !StringEquals(pPanel->szName, szPanel))
		pPanel = (CPanel*)pPanel->pNext;
	return pPanel;
}
// FindPanelByName();


// ************************************************************************************************
//
//	Function:	GetPanelFromPt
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
CPanel* CMonitor::GetPanelFromPt(int32_t x, int32_t y)
{
	CPanel*	pPanel = pZOrder;

	while (pPanel && (UI_PtInRect(pPanel->rBounds, x, y) == FALSE))
		pPanel = (CPanel*)pPanel->pNext;

	return pPanel;
}
// GetPanelFromPt()


// ************************************************************************************************
//
//	Function:	GetMonitorRect
//
//	Usage:		Gets the Rect_t of the window area of the Monitor
//
//	Params:
//
//	Returns:	
//
//	Notes:
//
// ************************************************************************************************
//
Rect_t CMonitor::GetMonitorRect(void)
{
	Rect_t		rNewBounds;
	RECT		rWindow;

	GetWindowRect(hWnd, &rWindow);
	rNewBounds = rWindow;

	return rNewBounds;
}
// GetMonitorRect()


// ************************************************************************************************
//
//	Function:	GetMonitorClientRect
//
//	Usage:		Gets the Rect_t of the client area of the Monitor (accounting for Borders)
//
//	Params:
//
//	Returns:	
//
//	Notes:
//
// ************************************************************************************************
//
Rect_t CMonitor::GetMonitorClientRect(void)
{
	Rect_t		rNewBounds;
	RECT		rWindow;
	RECT		rClient;
	int32_t		s32Border;
	int32_t		s32Header;

	GetWindowRect(hWnd, &rWindow);
	GetClientRect(hWnd, &rClient);

	s32Border = WIDTH(rWindow) - WIDTH(rClient);
	s32Border = HALF(s32Border);

	s32Header = HEIGHT(rWindow) - HEIGHT(rClient);
	s32Header = s32Header - s32Border;

	rNewBounds.left = s32Border;
	rNewBounds.right = rNewBounds.left + WIDTH(rClient);
	rNewBounds.top = s32Header;
	rNewBounds.bottom = rNewBounds.top + HEIGHT(rClient);

	return rNewBounds;
}
// GetMonitorClientRect()


// ************************************************************************************************
//
//	Function:	AddPanel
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
CPanel* CMonitor::AddPanel(CPanel* pPanel)
{
//	Rect_t rNewBounds;

	ASSERT(pPanel);

	pPanel->pMonitor = this;

	Lock(TRUE);

	// Create
	//	
	LinkInFront(pPanel);

	Lock(FALSE);
	
	return pPanel;
}
// AddPanel()


// ************************************************************************************************
//
//	Function:	DeLinkFromZOrder
//
//	Usage:		
//
//	Params:
//
//	Returns:	
//
//	Notes:		Mutex Enter/Exit outside
//
// ************************************************************************************************
//
BOOL CMonitor::DeLinkFromZOrder(CPanel* pPanel)
{
	ASSERT(pPanel);

	// First Panel
	//
	if (pPanel == this->pZOrder)
	{
		this->pZOrder = (CPanel*)pPanel->pNext;
		if (pZOrder)
			((CPanel*)this->pZOrder)->pPrev = NULL;
	}
	else
	{
		if (pPanel->pPrev)
			pPanel->pPrev->pNext = pPanel->pNext;

		if (pPanel->pNext)
			pPanel->pNext->pPrev = pPanel->pPrev;
	}

	pPanel->pPrev = NULL;
	pPanel->pNext = NULL;

	return (pPanel != NULL);
}
// DeLinkFromZOrder()


// ************************************************************************************************
//
//	Function:	LinkInFront
//
//	Usage:		
//
//	Params:
//
//	Returns:	
//
//	Notes:		Mutex Enter/Exit outside
//
// ************************************************************************************************
//
BOOL CMonitor::LinkInFront(CPanel* pNewPanel)
{
	if (this->pZOrder)
	{
		this->pZOrder->pPrev = pNewPanel;
		pNewPanel->pNext = this->pZOrder;
	}

	this->pZOrder = pNewPanel;

	return (this->pZOrder != NULL);
}
// LinkInFront()


// ************************************************************************************************
//
//	Function:	LinkAtEnd
//
//	Usage:		
//
//	Params:
//
//	Returns:	
//
//	Notes:		Mutex Enter/Exit outside
//
// ************************************************************************************************
//
BOOL CMonitor::LinkAtEnd(CPanel* pNewPanel)
{
	CPanel*	pPanel;

	if (pZOrder)
	{
		pPanel = (CPanel*)pZOrder;
		while (pPanel->pNext)
			pPanel = (CPanel*)pPanel->pNext;
		pPanel->pNext = pNewPanel;
		pNewPanel->pPrev = pPanel;
	}
	else
	{
		pZOrder = pNewPanel;
	}

	return (this->pZOrder != NULL);
}
// LinkAtEnd()


// ************************************************************************************************
//
//	Function:	MouseCapture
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
BOOL CMonitor::MouseCapture(CCtrl* pCtrl)
{
	if (this->pCtrlCapture)
	{
		//TRACE("MouseCapture()::ReleaseCapture(%s)\n", this->pCtrlCapture->szName);
		::ReleaseCapture();
	}

	this->pCtrlCapture = pCtrl;
	
	if (this->pCtrlCapture)
	{
		//TRACE("MouseCapture()::SetCapture(%s)\n", this->pCtrlCapture->szName);
		::SetCapture(this->hWnd);
	}

	return TRUE;
}
// MouseCapture()


// ************************************************************************************************
//
//	Function:	IsCapture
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
BOOL CMonitor::IsCapture(CCtrl* pCtrl)
{
	return pCtrl ? (pCtrl == pCtrlCapture) : FALSE;
}
// IsCapture()


// ************************************************************************************************
//
//	Function:	Render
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
BOOL CMonitor::Render(void)
{
	CPanel* pPanel;

	// Seek bottom Panel
	//
	pPanel = pZOrder;
	while (pPanel && pPanel->pNext)
		pPanel = (CPanel*)pPanel->pNext;

	// Render Panels from Bottom up
	//	
	while (pPanel)
	{
		if (CTRL_VISIBLE(pPanel))
			pPanel->Render(this);				// Render each Visible Panel onto Monitor Surface (Composite)
		pPanel = (CPanel*)pPanel->pPrev;
	}

	// DEBUG: FSCK!! Crashes below because pCtrlNewHover goes NULL between the check and use.  Need Mutex
	/*
	// New Hover?
	//
	if (this->pCtrlNewHover && (this->pCtrlHover != this->pCtrlNewHover))
		this->pCtrlHover = this->pCtrlNewHover;
	else if (this->pCtrlNewHover == NULL)
		this->pCtrlHover = NULL;
	*/

	return TRUE;
}
// Render()


// ************************************************************************************************
//
//	Function:	MonitorToCtrl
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
BOOL CMonitor::MonitorToCtrl(CCtrl* pCtrl, Point_t* pPt)
{
	if ((pCtrl == NULL) || (pPt == NULL))
		RETURN_SILENTFAIL(FALSE);

	while (pCtrl)
	{
		pPt->x -= pCtrl->rBounds.left;
		pPt->y -= pCtrl->rBounds.top;
		pCtrl = pCtrl->pParent;
	}

	return TRUE;
}
// MonitorToCtrl()


// ************************************************************************************************
//
//	Function:	PanelFromPt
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
CPanel* CMonitor::PanelFromPt(POINT _ptMouseMonitor)
{
	CCtrl* pPanel = pZOrder;

	// Assuming that Panels do not Obscure each other (If they do, you need to move to bottom and test on the way up)
	//
	while (pPanel && !PtInRect(&pPanel->rBounds, _ptMouseMonitor) && CTRL_VE(pPanel))
		pPanel = pPanel->pNext;
	
	return (CPanel*)pPanel;
}
// PanelFromPt()


// ************************************************************************************************
//
//	Function:	GetWidth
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
uint32_t CMonitor::GetWidth(void)
{
	RECT rWnd;

	GetWindowRect(this->hWnd, &rWnd);

	return (rWnd.right - rWnd.left);
}
// GetWidth()


// ************************************************************************************************
//
//	Function:	GetHeight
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
uint32_t CMonitor::GetHeight(void)
{
	RECT rWnd;

	GetWindowRect(this->hWnd, &rWnd);

	return (rWnd.bottom - rWnd.top);
}
// GetHeight()


// ************************************************************************************************
//
//	Function:	SetTitle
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
BOOL CMonitor::SetTitle(char* szDevice)
{
	TCHAR szTextW[MAX_PATH];

	StringWCopy(szTextW, TEXT(SZ_BUILD_NAME));
	StringWCat(szTextW, TEXT(" \x00B7 "));
	StringWCat(szTextW, TEXT(SZ_VERSION));

	if (szDevice)
	{
		StringWCat(szTextW, TEXT(" \x00B7 "));
		StringWCat(szTextW, _CHAR2TCHAR(szDevice));
	}

	::SetWindowText(hWnd, szTextW);

	return TRUE;
}
// SetTitle()


// ************************************************************************************************
//
//	Function:	Finalize
//
//	Usage:		
//
//	Params:
//
//	Returns:	
//
//	Notes:		Gets called from </Monitor> in UI.cpp
//
// ************************************************************************************************
//
BOOL CMonitor::Finalize(void)
{
	char szText[MAX_PATH];


	if (IsPrimary() == FALSE)
		return FALSE;

	// Monitor Caption
	//
	SetTitle(NULL);

	// Resources
	//
	pFToolTip = CFont::pFontSmall;
	cToolTip = COLOR_RGB(255,255,255);

	/*
	// Debug Resolutions
	//
	Resolution_t* pRes = (Resolution_t*)&cResolution[1];
	while (pRes->u16ID)
	{
		if ((pRes->w == WIDTH(myContext.mi.rcWork)) && (pRes->h == HEIGHT(myContext.mi.rcWork)))
			LogPrintf(LOG_INFO, "%03d%t5%dx%d%t20 '%s'%t35 - [%d:%d]%t50 \"%s\"",
				pRes->u16ID,
				pRes->w,
				pRes->h,
				pRes->szName,
				(uint32_t)pRes->dAspect[0],
				(uint32_t)pRes->dAspect[1],
				pRes->szDescription);
		++pRes;
	}
	*/

	// Monitor is Finalized
	//
	this->u32Flags |= MONITOR_FLAG_FINALIZED;

	// Default Cursor
	//
//	::SetCursor( CMonitor::hCursor[CURS_ARROW] );

	// Start Primary Processing Thread (Not Rendering yet)
	//
	SPrintf(szText, "PrimaryThreadProcess[%d]", this->myContext.dwDevNum);
	pThreadProcess = Thread_Create(szText, THREAD_PRI_NORMAL, (ThreadFN)PrimaryThreadProcess, this, NULL);
	Thread_Resume(pThreadProcess);

	// Report
	//
	LogPrintf(LOG_INFO, "%s Monitor (%s) [%dx%d] DPI:%1.4f '%s' (%s)",
		szMonitorName,
		myContext.dd.DeviceName,
		WIDTH(myContext.rect),
		HEIGHT(myContext.rect),
		dDPIScale,
		pResolution ? pResolution->szDescription : "",
		pResolution ? pResolution->szName : "");

	// Show Window (Monitor)
	//
	ShowWindow(hWnd, SW_NORMAL);

	return TRUE;
}
// Finalize()

// Monitor.cpp
