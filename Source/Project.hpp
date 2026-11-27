// ************************************************************************************************
//
//	Copyright @ 2023 - ChimeraTekk (Syntactics)
//
//	File:		Project.hpp
//
//	Author:		A. Jones
//
//	Date:		20 Feb/2023
//
//	Brief:		
//
//	Notes:		
//
// ************************************************************************************************

#ifndef _PROJECT_H_
#define _PROJECT_H_

// *** I N C L U D E S ****************************************************************************

#include "StdAfx.h"
#include "Resource.h"

extern "C" {
	#include "Base.h"
};


// *** D E F I N E S ******************************************************************************

#define REG_VERSION							0x00000001
#define PROCESS_PUMP_MAX					256
#define PROJECT_VERSION_001					0x0100
#define PROJECT_VERSION_LATEST				PROJECT_VERSION_001

// Devices/Protocols
//
#define DEVICE_NONE							0x0000
#define DEVICE_COUNT						1

// Static Images
//
#define RES_NONE							(uint8_t)0		// Cast needed for ambiguous call on GetResource()
#define RES_COUNT							(uint8_t)1

// Menus
//
#define MENU_FILE_POS						0
#define MENU_ABOUT_POS						1

// Displays
//
#define DISPLAY_TBD							0x00000001
#define DISPLAY_COUNT						1


// *** M A C R O S ********************************************************************************

#define DISPLAY_ACTIVE(X)					( (X) & u32Displays )


// *** F O R E C A S T ****************************************************************************

class CMonitor;
class CSession;


// *** P R O T O T Y P E S ************************************************************************

extern "C" BOOL								Project_SignalShutdown(void);
extern "C" BOOL								Project_Destroy(void);
extern "C" BOOL								Project_Save(char* szXMLSpec);
extern "C" BOOL								Project_Load(char* szXMLSpec);

extern BOOL									Reg_Load(void);
extern BOOL									Reg_Load(CMonitor* pMonitor);
extern BOOL									Reg_Save(CMonitor* pMonitor);


// *** F O R E C A S T ****************************************************************************

class CPanelView;


// *** T Y P E D E F S ****************************************************************************


// *** G L O B A L S ******************************************************************************

extern "C" HINSTANCE						g_hInst;
extern "C" HWND								g_hWnd;
extern "C" HICON							g_hIcon;
extern "C" HICON							g_hIconSmall;
extern "C" WINDOWPLACEMENT					g_wp;
extern "C" float							g_fRenderFPS;
extern "C" uint64_t							g_u64RenderFrame;
extern "C" HWND								g_hWndToolBar;

extern "C" POINT							g_ptMouse;
extern "C" POINT							g_ptMouseDown;
extern "C" BOOL								g_bLMouseDown;
extern "C" BOOL								g_bRMouseDown;

extern "C" uint8_t							g_u8Device;

extern "C" CPanelView*						g_pPanelView;
extern "C" CSession*						g_pSession;


// *** C O N S T S ********************************************************************************

extern "C" struct IResource_t				g_IResources[RES_COUNT];


// *** E X T E R N S ******************************************************************************

extern ATOM									PrimaryRegisterWndClass(HINSTANCE hInstance);
extern LRESULT CALLBACK						PrimaryWndProc(HWND, UINT, WPARAM, LPARAM);
extern uint32_t								PrimaryThreadProcess(void* vpThread);

#endif // _PROJECT_H_

// Project.hpp