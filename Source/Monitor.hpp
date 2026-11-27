#if !defined(_MONITOR_H__INCLUDED_)
#define _MONITOR_H__INCLUDED_

// *** I N C L U D E S ****************************************************************************
//
extern "C" {
	#include "Base.h"
	#include "Mutex.h"
	#include "Resolutions.h"
}

#include "UI.hpp"
#include "XML.hpp"


// *** D E F I N E S ******************************************************************************

#define SZ_WND_CLASS_PRIMARY			"WND_PRIMARY"
#define SZ_WND_CLASS_SECONDARY			"WND_SECONDARY"

#define MONITOR_SIGNATURE				0x77778888
#define MONITOR_MAX						4				// Reducing this blows up the Monitor Class (Not all Monitor's are Hardware)

// <Tokenize Monitor_Flag MONITOR >
//
#define MONITOR_FLAG_NONE				0x00000000
#define MONITOR_FLAG_VISIBLE			0x00000001
#define MONITOR_FLAG_PRIMARY			0x00000002
#define MONITOR_FLAG_SECONDARY			0x00000004
#define MONITOR_FLAG_FINALIZED			0x10000000
//
// </Tokenize>

// Monitor Message Pump
//
#define MONITOR_PUMP_MAX				256

// Cursors
//
#define	CURS_NO_CHANGE					0		// Arrow
#define	CURS_ARROW						1		// Arrow
#define	CURS_IBEAM						2		// I-beam
#define CURS_WAIT						3		// Wait
#define CURS_CROSSHAIR					4		// Crosshair
#define CURS_WAITARROW					5		// Small wait cursor (or Wait if not available)
#define CURS_SIZENWSE					6		// Double arrow pointing northwest and southeast
#define CURS_SIZENESW					7		// Double arrow pointing northeast and southwest
#define CURS_SIZEWE						8		// Double arrow pointing west and east
#define CURS_SIZENS						9		// Double arrow pointing north and south
#define CURS_SIZEALL					10	 	// Four pointed arrow pointing north, south, east, and west
#define CURS_NO							11		// <Ignore> Slashed circle or crossbones
#define CURS_HAND						12		// <Ignore> Hand
#define CURS_ADD						13		// <Ignore> Arrow +
#define CURS_SUBTRACT					14		// <Ignore> Arrow -
#define CURS_COUNT						11


// *** T Y P E D E F S ****************************************************************************

// MonitorMsg_t (Monitor Pump)
//
typedef struct MonitorMsg_t
{
	uint32_t							u32Msg;
	WPARAM								wParam;
	LPARAM								lParam;
	uint32_t							u32Seq;
	
} MonitorMsg_t;


// MonitorContext_t ( Holds Monitor info for MyDisplayEnumProc() )
//
typedef struct MonitorContext_t
{

	HMONITOR							hMonitor;
	DWORD								dwDevNum;
	HDC									hDC;
	RECT								rect;	
	MONITORINFO							mi;
	DISPLAY_DEVICEA						dd;
		
} MonitorContext_t;


// *** F O R E C A S T ****************************************************************************

class CCtrl;
class CRoot;
class CPanel;
class CFont;
class CResource;


// ************************************************************************************************
// ***                                   class CMonitor                                         ***
// ************************************************************************************************

class CMonitor : public CSurface
{
public:		// public static functions

	static BOOL							ClassInit(void);
	static BOOL							EnumAllMonitors(void);
	static BOOL							Shutdown(void);
	static BOOL							Lock(BOOL bState);
	
public:		// public static members

	static DWORD						dwMonitorCount;						// Used Monitors from Pool
	static MonitorContext_t				context[MONITOR_MAX];				// All Contexts
	static CMonitor*					pPrimary;							// Primary Monitor (in Pool)
	static CMonitor*					pSecondary;							// Decondary Monitor (in Pool)
	static Thread_t*					pThreadVisible;						// "VIS" Command
	static HCURSOR						hCursor[CURS_COUNT];				// Mouse Cursors
	static Mutex_t						tsMutex;							// Mutex
	
public:		// public Functions

										CMonitor(char* szMonitorName, uint32_t u32Flags, MonitorContext_t* pContext);
	virtual								~CMonitor();
	
	BOOL								IsPrimary(void);
	BOOL								IsSecondary(void);
	BOOL								BringToTop(CPanel* pPanel);
	BOOL								SendToBottom(CPanel* pPanel, BOOL bHide);
	CPanel*								AddPanel(CPanel* pPanel);
	CPanel*								GetTopPanel(void);
	CPanel*								FindPanelByName(char* szPanel);
	CPanel*								PanelFromPt(POINT _ptMouseMonitor);
	BOOL								MouseCapture(CCtrl* pCtrl);
	BOOL								IsCapture(CCtrl* pCtrl);
	BOOL								Render(void);	
	BOOL								PushThreadMessage(uint32_t u32Msg, WPARAM wParam, LPARAM lParam);
	BOOL								GetThreadMessage(MonitorMsg_t* pMsg);
	uint32_t							GetWidth(void);
	uint32_t							GetHeight(void);
	BOOL								SetTitle(char* szDevice);
	Rect_t								GetMonitorRect(void);
	Rect_t								GetMonitorClientRect(void);
	BOOL								MonitorToCtrl(CCtrl* pCtrl, Point_t* pPt);	
	BOOL								SetBorder(int32_t w, int32_t h);
	BOOL								Finalize(void);

private:	// private functions

	CPanel*								GetPanelFromPt(int32_t x, int32_t y);
	BOOL								DeLinkFromZOrder(CPanel* pPanel);
	BOOL								LinkInFront(CPanel* pPanel);
	BOOL								LinkAtEnd(CPanel* pPanel);

protected:	// protected members

	uint32_t							u32Signature;
	MonitorMsg_t						msgPump[MONITOR_PUMP_MAX];
	uint16_t							u16PumpHead;
	uint16_t							u16PumpTail;
	uint32_t							u32MsgSeq;
			
public:		// public members
	
	MonitorContext_t					myContext;					// hMonitor, dd, mi, etc...
	Resolution_t*						pResolution;				// see Resolutions.h
	char*								szMonitorName;				// "Primary"
	BOOL								bRenderEnabled;				// Rendering Enabled
	uint32_t							u32RenderFrame;				// Renderniog Frame
	uint32_t							u32Flags;					// MONITOR_FLAG_PRIMARY
//	uint16_t							u16MonitorResolution;		// MONITOR_4K
//	char								szMonitorRes[MAX_NAME];		// 'MONITOR_4K'
	double								dDPIScale;					// From Registry
	HWND								hWnd;						// Monitor Window

	TRACKMOUSEEVENT						mouseTrackEv;				// WM_MOUSELEAVE
		
	Thread_t*							pThreadProcess;				// Render and Message Processing Thread
	CPanel*								pZOrder;					// Top -> Bottom (Panels)

	char*								szTooltip;

	COLORREF							cHelpFore;
	COLORREF							cHelpCaption;
	COLORREF							cHelpDim;
	COLORREF							cHelpBack;
	CBrush*								pBrushHelpShader;
	
	CCtrl*								pCtrlCapture;				// Ctrl that has Capture
	CCtrl*								pCtrlNewHover;				// Ctrl that might become the Hover Ctrl
	CCtrl*								pCtrlHover;					// Ctrl that is  the Hover Ctrl

	CResource*							pRToolTip;
	COLORREF							cToolTip;
	CFont*								pFToolTip;
	
};

#endif // _MONITOR_H__INCLUDED_

// CMonitor

