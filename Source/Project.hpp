// ************************************************************************************************
//
//	Copyright (C) 2024 - Syntactics
//
//	File:		Project.hpp
//
//	Author:		A. Jones
//
//	Date:		20 Feb/2023
//
//	Brief:		Terminus - the App's globals, Resources and Panel Classes
//
//	Notes:		Rival's Ctrls / UI include this, so what they need lives here: RES_xxx (and
//				g_IResources), EDIT_CMD_xxx, the mouse globals, Project_EditContextMenu() ...
//
// ************************************************************************************************

#ifndef _PROJECT_H_
#define _PROJECT_H_


// *** I N C L U D E S ****************************************************************************

#include "StdAfx.h"
#include "Resource.h"

extern "C" {
	#include "Base.h"
	#include "Port_c.h"
	#include "Application.h"
};


// *** D E F I N E S ******************************************************************************

#define REG_VERSION							0x00000001

// Static Images
//
#define RES_NONE							(uint8_t)0		// Cast needed for ambiguous call on GetResource()
#define RES_TOOLS							(uint8_t)1		// 
#define RES_SPINNER_01						(uint8_t)2		// Z
#define RES_CHECK_01						(uint8_t)3		// CCtrlCheck
#define RES_IMAGE_BUTTON_04					(uint8_t)4
#define RES_DIALOG_PROP						(uint8_t)5		// CDialog background
#define RES_DIALOG_PROP_WIDE				(uint8_t)6		// 800x350 - wider, not as tall
#define RES_DIALOG_SERIAL					(uint8_t)7		// Serial Connection Tab
#define RES_DIALOG_ETHERNET					(uint8_t)8		// Ethernet Connection Tab
#define RES_DIALOG_BLUETOOTH				(uint8_t)9		// Bluetooth Connection Tab
#define RES_TITLEBAR						(uint8_t)10		// Title Bar
#define RES_COUNT							(uint8_t)11

// Panel Classes
//
#define PANEL_CLASS_VIEW					0x0000			// The main area (future: the Session's traffic)
#define PANEL_CLASS_DIALOG_CONNECTIONS		0x0105			// Connections (add / delete / change)

// Misc
//
#define MAX_RECENT							10
#define MNU_RECENT_BASE						0x3000
#define MNU_RECENT_REFRESH					0x2FFF				// Main Thread: rebuild the Recent Files menu

#define EDIT_CMD_CUT						1				// Right click Menu in an Edit or Spinner being typed in
#define EDIT_CMD_COPY						2
#define EDIT_CMD_PASTE						3
#define EDIT_CMD_DELETE						4
#define EDIT_CMD_SELECT_ALL					5
#define EDIT_CMD_SET_TEXT					6				// Browse result: data2 = the text (StringMalloc)

#define WM_APP_PANEL_TOGGLE					(WM_APP + 1)	// Render thread: wParam = IDM_WINDOW_xxx
#define WM_APP_EDIT_CMD						(WM_APP + 2)	// Render thread: wParam = EDIT_CMD_xxx, lParam = the CCtrlEdit / CCtrlSpinner


// *** F O R E C A S T ****************************************************************************

class CMonitor;
class CCtrl;
class CPanel;
class CPanelCanvas;
class CSurface;
class CPen;
class CBrush;
class CFont;


// *** T Y P E D E F S ****************************************************************************

typedef struct RecentFile_t
{
	char									szFileSpec[MAX_PATH];
	BOOL									bOpen;
} RecentFile_t;


// *** P R O T O T Y P E S ************************************************************************

extern "C" char*							Project_SignOn(BOOL bColor);
extern "C" BOOL								Project_SignalShutdown(void);
extern "C" BOOL								Project_Destroy(void);

extern BOOL									Reg_Load(CMonitor* pMonitor);
extern BOOL									Reg_LoadMonitor(CMonitor* pMonitor);
extern BOOL									Reg_Save(CMonitor* pMonitor);


// *** G L O B A L S ******************************************************************************

extern "C" HINSTANCE						g_hInst;
extern "C" HWND								g_hWnd;
extern HICON								g_hIcon;
extern HICON								g_hIconSmall;

extern WINDOWPLACEMENT						g_wp;

extern float								g_fRenderFPS;
extern uint64_t								g_u64RenderFrame;
extern int32_t								g_s32WindowX;
extern int32_t								g_s32WindowY;

extern POINT								g_ptMouse;
extern POINT								g_ptMouseDown;
extern BOOL									g_bLMouseDown;
extern BOOL									g_bRMouseDown;

extern CPanelCanvas*						g_pPanelCanvas;		// The main area
extern class CDialogConnections*			g_pDialogConnections;	// Connections > (modal)

extern RecentFile_t							g_tsRecentFiles[MAX_RECENT];


// *** C O N S T S ********************************************************************************

extern struct IResource_t					g_IResources[RES_COUNT];


// *** E X T E R N S ******************************************************************************

extern uint32_t								threadProcess(void* vpThread);

extern BOOL									TM_FindMyResource(char* szDest, char* szResource);
extern BOOL									Project_EditContextMenu(class CCtrl* pCtrl, POINT ptMonitor, BOOL bSelection);
extern BOOL									Project_CanvasContextMenu(void);		// Process Thread: show CPanelCanvas::tsCtx's menu (main Thread)
extern BOOL									TM_RequestFileBrowse(class CCtrlEdit* pEdit);
extern BOOL									TM_RequestFolderBrowse(class CCtrlEdit* pEdit);
extern BOOL									TM_UpdateRecentFilesMenu(void);
extern BOOL									TM_AddRecentFile(const char* szSpec);
extern BOOL									TM_RemoveRecentFile(const char* szSpec);
extern BOOL									TM_RequestRecentMenu(void);

#endif // _PROJECT_H_

// Project.hpp
