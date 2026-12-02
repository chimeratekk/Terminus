// ************************************************************************************************
//
//	Copyright (C) 2024 - Syntactics
//
//	File:		Project.cpp
//
//	Author:		A. Jones
//
//	Date:		10 Jan/2023
//
//	Brief:		
//
//	Notes:		
//
// ************************************************************************************************

// *** H E A D E R S ******************************************************************************

#include "Project.hpp"

extern "C" {
	#include "Application.h"
	#include "Version.h"
	#include "File.h"
	#include "Data.h"
	#include "DataItems.h"
	#include "CRC.h"
	#include "SOK.h"
	#include "UART.h"
};

#include "Registry.hpp"
#include "UI.hpp"
#include "TTF.hpp"
#include "Monitor.hpp"
#include "Ctrl.hpp"
#include "Panel.hpp"
#include "Dialog.hpp"
#include "PanelCanvas.hpp"
#include "LogEntry.hpp"
#include "DialogConnections.hpp"
#include "Connection.hpp"
#include "Session.hpp"
#include "CtrlEdit.hpp"
#include "CtrlSpinner.hpp"

#include <SDL3/SDL.h>
#include <shobjidl.h>									// IFileOpenDialog - Folder Browse

#ifdef USE_SDL3
#include <SDL3_ttf/SDL_ttf.h>
#include <SDL3_image/SDL_image.h>
#endif // USE_SDL3


// *** L I B R A R I E S **************************************************************************

#pragma comment(lib, "Winmm.lib")


// *** D E F I N E S ******************************************************************************

#define EDIT_MENU_BROWSE					2				// u32EditMenuEvent code: File Browse, not the Menu
#define EDIT_MENU_BROWSE_FOLDER				3				// u32EditMenuEvent code: Folder Browse


// *** G L O B A L S ******************************************************************************

HINSTANCE							g_hInst = NULL;
HWND								g_hWnd = NULL;
HICON								g_hIcon = NULL;
HICON								g_hIconSmall = NULL;

WINDOWPLACEMENT						g_wp = { 0 };

float								g_fRenderFPS = 40.0f;
uint64_t							g_u64RenderFrame = 0;
int32_t								g_s32WindowX = 55;
int32_t								g_s32WindowY = 45;

POINT								g_ptMouse = { -1, -1 };
POINT								g_ptMouseDown = { -1, -1 };
BOOL								g_bLMouseDown = FALSE;
BOOL								g_bRMouseDown = FALSE;

CPanelCanvas*						g_pPanelCanvas = NULL;
CDialogConnections*					g_pDialogConnections = NULL;
CSession*							g_pSession = NULL;

RecentFile_t						g_tsRecentFiles[MAX_RECENT] = { 0 };


// *** C O N S T S ********************************************************************************

IResource_t							g_IResources[RES_COUNT] = {
	{ RES_NONE,				"",		0,							0,	0,		RES_FLAG_NONE },		// 0		// Semi const (back half gets calculated at runtime)
	{ RES_TOOLS,			"",		IDB_PNG_TOOLS,				4,	20,		RES_FLAG_NONE },		// 1
	{ RES_SPINNER_01,		"",		IDB_PNG_SPINNER_01,			4,	4,		RES_FLAG_NONE },		// 2
	{ RES_CHECK_01,			"",		IDB_PNG_CHECK_01,			1,	2,		RES_FLAG_NONE },		// 3
	{ RES_IMAGE_BUTTON_04,	"",		IDB_PNG_IMAGE_BUTTON_04,	1,	3,		RES_FLAG_NONE },		// 4
	{ RES_DIALOG_PROP,		"",		IDB_PNG_DIALOG_PROP,		1,	1,		RES_FLAG_NONE },		// 5	
	{ RES_DIALOG_PROP_WIDE,	"",		IDB_PNG_DIALOG_PROP_WIDE,	1,	1,		RES_FLAG_NONE },		// 6
	{ RES_DIALOG_SERIAL,	"",		IDB_PNG_DIALOG_SERIAL,		1,	1,		RES_FLAG_NONE },		// 7
	{ RES_DIALOG_ETHERNET,	"",		IDB_PNG_DIALOG_ETHERNET,	1,	1,		RES_FLAG_NONE },		// 8
	{ RES_DIALOG_BLUETOOTH,	"",		IDB_PNG_DIALOG_BLUETOOTH,	1,	1,		RES_FLAG_NONE },		// 9
	{ RES_TITLEBAR,			"",		IDB_PNG_TITLEBAR,			1,	1,		RES_FLAG_NONE },		// 10	
};


// *** L O C A L S ********************************************************************************

static uint64_t						u64Render_us = 0;

static GdiplusStartupInput			gdiplusStartupInput;
static GdiplusStartupOutput			gdiplusStartupOutput;
static ULONG_PTR					gdiplusToken;
static Gdiplus::Status				gdiStatus;

static CUI*							pUI = NULL;

static Uint32						u32MenuEvent = 0;						// SDL user event: a menu command (user.code = IDM_xxx)
static Uint32						u32CharEvent = 0;						// SDL user event: a typed character (user.code = character)
static Uint32						u32EditMenuEvent = 0;					// SDL user event: show an Edit's right click Menu (Main Thread, data1 = the Ctrl)
static Uint32						u32EditCmdEvent = 0;					// SDL user event: an Edit Menu command (user.code = EDIT_CMD_xxx, data1 = the Ctrl, process Thread)
static Uint32						u32PanelCmdEvent = 0;					// SDL user event: a menu command for the Panels (user.code = IDM_xxx, process Thread)
static Uint32						u32CanvasMenuEvent = 0;					// SDL user event: show the Canvas's right-click menu (Main Thread, CPanelCanvas::tsCtx)
static BOOL							bQuit = FALSE;							// Ends the main event loop

static char							szCOMPorts[20][MAX_NAME] = { 0 };		// COM ports Windows knows about


// *** S T A T I C - F U N C T I O N S ************************************************************

static BOOL							InitInstance(HINSTANCE hInstance, TCHAR* szExeW, TCHAR* szCmdLineW, int nCmdShow);
static INT_PTR CALLBACK				WndProcAbout(HWND hDlg, UINT message, WPARAM wParam, LPARAM lParam);

static BOOL							HandleMouseLDown(CMonitor* pMonitor, POINT ptMouseMonitor);
static BOOL							HandleMouseLUp(CMonitor* pMonitor, POINT ptMouseMonitor);
static BOOL							HandleLDoubleClick(CMonitor* pMonitor, POINT ptMouseMonitor);
static BOOL							HandleMouseRDown(CMonitor* pMonitor, POINT ptMouseMonitor);
static BOOL							HandleMouseRUp(CMonitor* pMonitor, POINT ptMouseMonitor);
static BOOL							HandleMouseMove(CMonitor* pMonitor, POINT ptMouseMonitor);
static BOOL							HandleMouseWheel(CMonitor* pMonitor, POINT ptMouseMonitor, int16_t s16Delta);
static BOOL							HandleChar(CMonitor* pMonitor, KeyTranslation_t tsKey);
static BOOL							HandleKeyDown(CMonitor* pMonitor, KeyTranslation_t tsKey);

static BOOL							OnMouseLeave(CMonitor* pMonitor);
static BOOL							OnSizeChanged(CMonitor* pMonitor);
static BOOL							OnMinimized(CMonitor* pMonitor);
static BOOL							OnMaximized(CMonitor* pMonitor);

static bool SDLCALL					Project_WindowsMessageHook(void* userdata, MSG* pMsg);
static void							Project_HandleEvent(SDL_Event* pEv);
static void							Project_OnMenuCommand(int wmId);
static BOOL							Project_ProcessFrame(CMonitor* pMonitor);
static WORD							VKFromSDL(SDL_Keycode key, SDL_Scancode sc, SDL_Keymod mod);
static BOOL							KeyFromSDL(const SDL_KeyboardEvent* pKey, KeyTranslation_t* pTranslation);
static WORD							ControlCharFromSDL(const SDL_KeyboardEvent* pKey);
static POINT						PointFromSDL(CMonitor* pMonitor, float x, float y);


// *** E X T E R N S ******************************************************************************




// ************************************************************************************************
//
//	Function:	_tWinMain
//
//	Usage:		Entry Point
//
//	Params:		
//
//	Returns:	
//
//	Notes:
//
// ************************************************************************************************
//
int APIENTRY _tWinMain(_In_ HINSTANCE hInstance, _In_opt_ HINSTANCE hPrevInstance, _In_ LPTSTR lpCmdLine, _In_ int nCmdShow)
{
	SDL_Event	ev;
	TCHAR		szExeW[MAX_PATH];
	TCHAR		szCmdLineW[MAX_PATH];

	UNUSED(hPrevInstance);

	// SDL3 (SDL3.dll is copied next to the exe by SDL3\SDL3.props)
	//
	SDL_SetHint(SDL_HINT_WINDOWS_ENABLE_MENU_MNEMONICS, "1");		// Alt+F etc. open the menu bar
	if (!SDL_Init(SDL_INIT_VIDEO))
	{
		SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, "SDL_Init failed", SDL_GetError(), NULL);
		return 0;
	}
	// SDL3_ttf (text) - the SDL drawing backend (USE_SDL3) needs it
	//
	#ifdef USE_SDL3
	if (!TTF_Init())
	{
		SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, "TTF_Init failed", SDL_GetError(), NULL);
		SDL_Quit();
		return 0;
	}
	#endif // USE_SDL3

	u32MenuEvent = SDL_RegisterEvents(4);
	u32CharEvent = u32MenuEvent + 1;
	u32EditMenuEvent = u32MenuEvent + 2;
	u32EditCmdEvent = u32MenuEvent + 3;
	u32PanelCmdEvent = SDL_RegisterEvents(1);
	u32CanvasMenuEvent = SDL_RegisterEvents(1);
	SDL_SetWindowsMessageHook(Project_WindowsMessageHook, NULL);

	// Perform Application Initialization (creates the SDL window in CMonitor)
	//
	wcsncpy(szExeW, __wargv[0], MAX_PATH - 1);			// Bounded - several files dropped on the exe overflowed this
	szExeW[MAX_PATH - 1] = 0;
	wcsncpy(szCmdLineW, lpCmdLine, MAX_PATH - 1);
	szCmdLineW[MAX_PATH - 1] = 0;
	if (InitInstance(hInstance, szExeW, szCmdLineW, nCmdShow) == FALSE)
	{
		SDL_Quit();
		return 0;
	}

	// Typed characters arrive as SDL_EVENT_TEXT_INPUT
	//
	if (CMonitor::pPrimary && CMonitor::pPrimary->sdlWindow)
		SDL_StartTextInput(CMonitor::pPrimary->sdlWindow);

	// Main Event Loop (SDL)
	//
	#ifdef USE_SDL3
	// The Main Thread handles the events, Renders and presents (SDL rendering belongs to the Main Thread).
	// Vsync in PresentSDL() paces it; minimised or hidden it waits for events instead.
	//
	while (!bQuit && APP_ENABLED())
	{
		if (CMonitor::pPrimary && CMonitor::pPrimary->sdlWindow && (SDL_GetWindowFlags(CMonitor::pPrimary->sdlWindow) & (SDL_WINDOW_MINIMIZED | SDL_WINDOW_OCCLUDED | SDL_WINDOW_HIDDEN)))
		{
			if (SDL_WaitEventTimeout(&ev, 100))
				Project_HandleEvent(&ev);
		}

		while (!bQuit && SDL_PollEvent(&ev))
			Project_HandleEvent(&ev);

		if (!bQuit && CMonitor::pPrimary)
		{
			Project_ProcessFrame(CMonitor::pPrimary);
			++g_u64RenderFrame;
		}
	}
	#else
	// The Main Thread handles the events, threadProcess Renders
	//
	while (!bQuit && APP_ENABLED())
	{
		if (SDL_WaitEventTimeout(&ev, 100))
		{
			do
			{
				Project_HandleEvent(&ev);
			}
			while (!bQuit && SDL_PollEvent(&ev));
		}
	}
	#endif // USE_SDL3

	// Cleanup
	//
	Project_Destroy();

	#ifdef USE_SDL3
	TTF_Quit();
	#endif // USE_SDL3

	SDL_Quit();

	return 0;
}
// _tWinMain()


// ************************************************************************************************
// ***                                       Registry                                           ***
// ************************************************************************************************

// Reg_Load/Reg_Save are Defined here instead of Registry.hpp because they are highly 
// application specific.

// ************************************************************************************************
//
//	Function:	Reg_LoadMonitor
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
BOOL Reg_LoadMonitor(CMonitor* pMonitor)
{
	char			szFullKey[MAX_PATH];
	HKEY			hKey = NULL;
	DWORD			dwType;
	DWORD			dwLen;
//	DWORD			dwValue;
	LONG			lRet;

	ASSERT(pMonitor);

	// 'Primary' Monitor
	//
	Reg_BuildKey("Primary", szFullKey);
	RegOpenKeyExA(HKEY_CURRENT_USER, szFullKey, 0, KEY_QUERY_VALUE, &hKey);
	if (hKey == NULL)
		return FALSE;				// Forgivable (Non Verbose) on virgin run

	// Window Placement
	//
	dwType = 0;
	dwLen = sizeof(WINDOWPLACEMENT);
	lRet = RegQueryValueExA(hKey, "WindowPlacement", 0, &dwType, (BYTE*)&g_wp, &dwLen);
	if (lRet != ERROR_SUCCESS)
	{
		GetWindowPlacement(g_hWnd, &g_wp);
		RegCloseKey(hKey);
		return FALSE;
	}
	SetWindowPlacement(g_hWnd, &g_wp);

	RegCloseKey(hKey);

	return TRUE;
}
// Reg_LoadMonitor()


// ************************************************************************************************
//
//	Function:	Reg_Load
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
BOOL Reg_Load(CMonitor* pMonitor)
{
	char			szFullKey[MAX_PATH];
	char			szName[MAX_PATH];
	HKEY			hKey = NULL;
	DWORD			dwType;
	DWORD			dwLen;
	DWORD			dwValue = 0;
	LONG			lRet;
	RecentFile_t*	pRecent;

	ASSERT(pMonitor);

	// Root Things
	//
	Reg_BuildKey("", szFullKey);
	RegOpenKeyExA(HKEY_CURRENT_USER, szFullKey, 0, KEY_QUERY_VALUE, &hKey);
	if (hKey == NULL)
		return FALSE;				// Forgivable (Non Verbose) on virgin run

	// Reg Version
	//
	dwType = 0;
	dwLen = sizeof(DWORD);
	lRet = RegQueryValueExA(hKey, "RegVersion", 0, &dwType, (BYTE*)&dwValue, &dwLen);
	if (dwValue != REG_VERSION)
	{
		RegCloseKey(hKey);
		return FALSE;				// Forgivable (Non Verbose) on Version Roll
	}

	// Recent Files
	//
	for (int n = 0; n < MAX_RECENT; ++n)
	{
		pRecent = &g_tsRecentFiles[n];
		dwType = 0;
		dwLen = sizeof(RecentFile_t);
		SPrintf(szName, "Recent[%d]", n);
		lRet = RegQueryValueExA(hKey, szName, 0, &dwType, (BYTE*)pRecent, &dwLen);
		if (lRet != ERROR_SUCCESS)
			ZeroMemory(pRecent, sizeof(RecentFile_t));
	}

	RegCloseKey(hKey);

	return TRUE;
}
// Reg_Load()


// ************************************************************************************************
//
//	Function:	Reg_Save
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
BOOL Reg_Save(CMonitor* pMonitor)
{
	HKEY			hKey = NULL;
	DWORD			dwDisposition = 0;
	DWORD			dwValue;
	char			szFullKey[MAX_PATH];
	char			szName[MAX_PATH];
	WINDOWPLACEMENT	wp;
	int32_t			n;
	RecentFile_t*	pRecent;
	
	if (pMonitor == NULL)
		return FALSE;

	// Root things
	//
	Reg_BuildKey("", szFullKey);
	RegCreateKeyExA(HKEY_CURRENT_USER, szFullKey, 0, NULL, REG_OPTION_NON_VOLATILE, KEY_ALL_ACCESS, NULL, &hKey, &dwDisposition);
	if (hKey == NULL)
		RETURN_SILENTFAIL(FALSE);

	// Reg Version
	//
	dwValue = REG_VERSION;
	RegSetValueExA(hKey, "RegVersion", 0, REG_DWORD, (BYTE*)&dwValue, sizeof(DWORD));

	// Recents
	//
	for (n = 0; n < MAX_RECENT; ++n)
	{
		pRecent = &g_tsRecentFiles[n];
		pRecent->bOpen = FALSE;

// FSCK

		// Save Recent
		//
		SPrintf(szName, "Recent[%d]", n);
		RegSetValueExA(hKey, szName, 0, REG_BINARY, (BYTE*)&g_tsRecentFiles[n], sizeof(RecentFile_t));
	}


	
	RegFlushKey(hKey);
	RegCloseKey(hKey);

	// "Primary"
	//
	Reg_BuildKey("Primary", szFullKey);
	RegCreateKeyExA(HKEY_CURRENT_USER, szFullKey, 0, NULL, REG_OPTION_NON_VOLATILE, KEY_ALL_ACCESS, NULL, &hKey, &dwDisposition);
	if (hKey == NULL)
		RETURN_SILENTFAIL(FALSE);

	// Window Position
	//	
	if (GetWindowPlacement(g_hWnd, &wp))
		RegSetValueExA(hKey, "WindowPlacement", 0, REG_BINARY, (BYTE*)&wp, sizeof(WINDOWPLACEMENT));

	RegFlushKey(hKey);
	RegCloseKey(hKey);

	return TRUE;
}
// Reg_Save()


// ************************************************************************************************
//
//	Function:	Terminus_LogCB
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
void Terminus_LogCB(uint64_t u64Timestamp_us, uint8_t u8Flags, const char* szMsg)
{
	new CLogEntry(u64Timestamp_us, u8Flags, (char*)szMsg);
}
// Terminus_LogCB()


// ************************************************************************************************
//
//	Function:	InitInstance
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
BOOL InitInstance(HINSTANCE hInstance, TCHAR* szExeW, TCHAR* szCmdLineW, int nCmdShow)
{
	char			szCmdLine[MAX_PATH] = "";
	char			szSwitch[MAX_PATH] = "";
	char			szArg[MAX_PATH] = "";
	char			szValue[MAX_PATH] = "";
	char			szName[MAX_PATH] = "";
	char			szSpec[MAX_PATH] = "";
	char			szLogicalName[MAX_NAME];
	char*			pT;
	char*			pD;
	char*			pS;
	CMonitor*		pMonitor;
	Port_t*			pPort;
//	RecentFile_t*	pRecent;
	uint8_t			u8Ports = 0;
		
	g_hInst = hInstance;

	// Icons
	//
	g_hIcon = LoadIcon(g_hInst, MAKEINTRESOURCE(IDI_ICON_64));
	g_hIconSmall = LoadIcon(g_hInst, MAKEINTRESOURCE(IDI_ICON_16));

	srand((unsigned int)time(NULL));

	// App is Running
	//
	App_SetFlags(APP_FLAG_ENABLED | APP_FLAG_RUNNING, 0);						// The App is Enabled and Running

	// Initialize COM
	//
	if (CoInitialize(NULL) == S_FALSE)
	{
		LogPrintf(LOG_FAIL, "InitInstance::CoInitialize()::Failed.");
	}

	// Initialize GDI+ (Needs to be done per Thread)
	//
	gdiStatus = GdiplusStartup(&gdiplusToken, &gdiplusStartupInput, &gdiplusStartupOutput);
	if (gdiStatus == Ok)
		LogPrintf(LOG_INFO, "GDI+ v%d (Main)", gdiplusStartupInput.GdiplusVersion);
	else
		LogPrintf(LOG_FAIL, "GdiplusStartup()::Failed", cGdiplusStatus[gdiStatus]);

	// Registry
	//
	Reg_Init(SZ_REG_KEY);

	// Install LOG (benign)
	//
	LogInstall();
	LogInstalllCB(&Terminus_LogCB);

	// Copyright
	//
	LogPrintf(LOG_INFO, "%s - v%s - %s %s", SZ_BUILD_NAME, SZ_VERSION, SZ_COPYRIGHT, SZ_WEBSITE);
	LogPrintf(LOG_INFO, "GIT: %s", VERSION_COMMIT_HASH);
	#ifdef USE_SDL3
	LogPrintf(LOG_INFO, "SDL %d.%d.%d, SDL_ttf %d.%d.%d, SDL_image %d.%d.%d (USE_SDL3)", SDL_VERSIONNUM_MAJOR(SDL_GetVersion()), SDL_VERSIONNUM_MINOR(SDL_GetVersion()), SDL_VERSIONNUM_MICRO(SDL_GetVersion()),
		SDL_VERSIONNUM_MAJOR(TTF_Version()), SDL_VERSIONNUM_MINOR(TTF_Version()), SDL_VERSIONNUM_MICRO(TTF_Version()), SDL_VERSIONNUM_MAJOR(IMG_Version()), SDL_VERSIONNUM_MINOR(IMG_Version()), SDL_VERSIONNUM_MICRO(IMG_Version()));
	#else
	LogPrintf(LOG_INFO, "SDL %d.%d.%d (GDI drawing)", SDL_VERSIONNUM_MAJOR(SDL_GetVersion()), SDL_VERSIONNUM_MINOR(SDL_GetVersion()), SDL_VERSIONNUM_MICRO(SDL_GetVersion()));
	#endif // USE_SDL3
	LogPrintf(LOG_INFO, "     %s", VERSION_COMMIT_AUTHOR);
	LogPrintf(LOG_INFO, "     '%s", VERSION_COMMIT_COMMENT);

	// AES Encryption
	//
	#ifdef USE_AES
	//AES_GenTables();
	#endif

	// --- szRegRootFolder - Root Folder (via exe) ----------------------------
	//
	TCHAR2CHAR(szRegRootFolder, szExeW);									// 'C:\Terminus\_Bin\Terminus.exe'
	StringToLinux(szRegRootFolder);											// 'C:/Terminus/_Bin/Terminus.exe'
	StringGetFilePath(szRegRootFolder, szRegRootFolder);					// 'C:/Terminus/_Bin'
	StringGetFilePath(szRegRootFolder, szRegRootFolder);					// 'C:/Terminus'

	// Command Line (any order)
	//
	//	Terminus.exe </<Switch>=<Value> /#="Define"
	//
	//			/#="Define"			Create a Runtime define
	//
	TCHAR2CHAR(szCmdLine, szCmdLineW);
	pS = StringNextDelimited(szArg, szCmdLine, ' ');
	while (szArg[0])
	{
		StringTrimQuotes(szArg);
		if (szArg[0] == '/')
		{
			pT = szArg;
			++pT;
			pD = szSwitch;
			while (*pT && (*pT != '='))
				*pD++ = *pT++;
			*pD = 0;
			if (*pT == '=')
				++pT;
			pD = szValue;
			while (*pT)
				*pD++ = *pT++;
			*pD = 0;
			if (StringEquals(szSwitch, "#"))
				Define_New(szValue, "");
		}
		pS = StringNextDelimited(szArg, pS, ' ');
	}

	// _Bin Folder
	//
	StringCopy(szRegBinFolder, szRegRootFolder);							// 'C:/Terminus'
	StringAppendSlash(szRegBinFolder);										// 'C:/Terminus/'
	StringCat(szRegBinFolder, SZ_BIN_FOLDER);								// 'C:/Terminus/_Bin'

	// _Resources Folder
	//
	StringCopy(szRegResourcesFolder, szRegRootFolder);						// 'C:/Terminus'
	StringAppendSlash(szRegResourcesFolder);								// 'C:/Terminus/'
	StringCat(szRegResourcesFolder, SZ_RESOURCE_FOLDER);					// 'C:/Terminus/_Resources'

	// _Output Folder
	//
	StringCopy(szRegOutputFolder, szRegRootFolder);							// 'C:/Terminus'
	StringAppendSlash(szRegOutputFolder);									// 'C:/Terminus/'
	StringCat(szRegOutputFolder, SZ_OUTPUT_FOLDER);							// 'C:/Terminus/~Output'

	// Initialize Key
	// 
	#ifdef GM
	//AES_CreateKey(g_u8Key, g_u8Copyright, g_u8Password, 256);
	#endif

	// Create Kernel
	//
	App_Create();

	// Config Device Specifics / Shell
	//
	App_Install(NULL);

	// Create a Shell Port SOK[0] (No Config File)
	//
	StringCopy(szLogicalName, "SOK1:");
	pPort = PORT_CreateSOK(szLogicalName, SOK_CreateSOK());					// Create SOK on Demand
	if (pPort)
		SOK_Configure(pPort->pSOK, szLogicalName, SOK_FLAG_UDP, 64, "127.0.0.1", 2000, NULL, 0);
	else
		LogPrintf(LOG_WARN, "Failed to Create Shell Port (SOK1:)");

	// Create a SOK Port SOK[1]
	//
//	StringCopy(szLogicalName, "SOK2:");
//	pPort = PORT_CreateSOK(szLogicalName, SOK_CreateSOK());					// Create SOK on Demand

	// Create a COM Port using first Available Port
	//
//	StringCopy(szLogicalName, "COM1:");
//	if (UART_GetAvailablePort(szPhysicalName, 0))							// Find an unused Port FIXME
//		pPort = PORT_CreateCOM(szLogicalName, szPhysicalName, UART_Create());

	// Instance Modules
	//
	App_Instance();

	// Display PNGs (hBM)
	//
	CResource::ClassInit();

	// We can now have Log Files (we have an output folder)
	//
	LogRoll(FALSE);

	// Init App
	//
	App_Init();

	// Override GPS Port Physical Name
	//
//	Reg_LoadString("GPSPort", szRegGPSPhysicalPort);
//	GPS_SetPhysicalPort(szRegGPSPhysicalPort);

	// Enumerate Monitors/Displays (Instance CMonitor)
	//
	CMonitor::ClassInit();		// Reg_Load()

	// Instance UI
	//
	pMonitor = CMonitor::pPrimary;
	pUI = new CUI(pMonitor);

	// The main area (OnSizeChanged)
	//
	g_pPanelCanvas = (CPanelCanvas*)pMonitor->AddPanel(new CPanelCanvas(NULL));

	// Connections (and their dialog, hidden until Connections... is picked)
	//
	CConnection::Load(CConnection::DefaultSpec());
	g_pDialogConnections = (CDialogConnections*)pMonitor->AddPanel(new CDialogConnections(NULL));
	g_pDialogConnections->SetVisible(FALSE);

	OnSizeChanged(CMonitor::pPrimary);

	// Load NV Variables
	//
	DATA_Load();

	// Start Scheduler
	//
	App_Startup();

	// App is Up and Running
	//
	LogPrintf(LOG_INFO, "--- App Startup Complete ---");

	// Start Rendering
	//
	u64Render_us = Now_us() + 1;

	// Serial Ports
	//
	u8Ports = CSerial::Enumerate(szCOMPorts, 20);

	// Default Session
	//
	if ((g_pPanelCanvas == NULL) || (g_pPanelCanvas->RestoreSessions() == 0))		// The Sessions open at the last quit, or this one
	{
		CSession* pSession = new CSession();
		pSession->pPort = CPort::CreateSerialPort(szCOMPorts[0], 115200, 'N', 8, 1);
		pSession->Open();
	}

	ShowWindow(g_hWnd, nCmdShow);
	UpdateWindow(g_hWnd);

	// Recent Files menu
	//
	TM_UpdateRecentFilesMenu();

	return TRUE;
}
// InitInstance()


// ************************************************************************************************
//
//	Function:	Project_SignOn
//
//	Usage:		Build the SignOn in a String for Printing or transmitting
//
//	Params:
//
//	Returns:
//
//	Notes:
//
// ************************************************************************************************
//
char* Project_SignOn(BOOL bColor)
{
	#define				MAX_SIGNON	2048

	static char			szText[MAX_SIGNON];

	char				szTemp[MAX_PATH];

	#ifdef WIN32
	FILETIME			ft;
	FILETIME			ftLocal;
	SYSTEMTIME			stUTC;
	SYSTEMTIME			stLocal;
	#endif

	UNUSED(bColor); // WTF!! FSCK

	szText[0] = 0;

	// Copyright
	//
	StringNCat(szText, "\n\n", MAX_SIGNON);
	StringNCat(szText, SZ_COPYRIGHT, MAX_SIGNON);
	StringNCat(szText, "\n\n", MAX_SIGNON);

	// Terminus
	//
	StringNCat(szText, " - T e r m i n u s -\n\n", MAX_SIGNON);

	// Software
	//
	SPrintf(szTemp, "    Software: %s\n", SZ_VERSION);
	StringNCat(szText, szTemp, MAX_SIGNON);
	SPrintf(szTemp, "    Compiled: %s %s\n", __DATE__, __TIME__);
	StringNCat(szText, szTemp, MAX_SIGNON);

	// System Time
	//
	#ifdef WIN32
	GetSystemTime(&stUTC);
	SPrintf(szTemp, "         UTC: %02d/%02d/%02d %02d:%02d:%02d\n",
		stUTC.wYear, stUTC.wMonth, stUTC.wDay, stUTC.wHour, stUTC.wMinute, stUTC.wSecond);
	StringNCat(szText, szTemp, MAX_SIGNON);
	SystemTimeToFileTime(&stUTC, &ft);
	FileTimeToLocalFileTime(&ft, &ftLocal);
	FileTimeToSystemTime(&ftLocal, &stLocal);
	SPrintf(szTemp, "  Local Time: %02d/%02d/%02d %02d:%02d:%02d\n",
		stLocal.wYear, stLocal.wMonth, stLocal.wDay, stLocal.wHour, stLocal.wMinute, stLocal.wSecond);
	StringNCat(szText, szTemp, MAX_SIGNON);
	#endif

	// Network
	//
	#ifdef USE_SOK
	SOK_LogAdaptors();
	#endif

	StringNCat(szText, "\n", MAX_SIGNON);

	return szText;
}
// Project_SignOn()


// ************************************************************************************************
//
//	Function:	PowerdownMachine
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
BOOL PowerdownMachine(void)
{
	HANDLE				hToken; 
	TOKEN_PRIVILEGES	tkp = { 0 };
 
	// Get a token for this process.
	//
	if (OpenProcessToken(GetCurrentProcess(), TOKEN_ADJUST_PRIVILEGES | TOKEN_QUERY, &hToken) == FALSE)
		RETURN_SILENTFAIL(FALSE);
 
	// Get the LUID for the shutdown privilege.
	//
	LookupPrivilegeValue(NULL, SE_SHUTDOWN_NAME, &tkp.Privileges[0].Luid);
 
	tkp.PrivilegeCount = 1;										// one privilege to set    
	tkp.Privileges[0].Attributes = SE_PRIVILEGE_ENABLED; 
 
	// Get the shutdown privilege for this process.
	//
	AdjustTokenPrivileges(hToken, FALSE, &tkp, 0, (PTOKEN_PRIVILEGES)NULL, 0);
	if (GetLastError() != ERROR_SUCCESS) 
		RETURN_SILENTFAIL(FALSE);
 
	// Shut down the system and force all applications to close.
	//
	if (ExitWindowsEx(EWX_SHUTDOWN | EWX_FORCE, SHTDN_REASON_MAJOR_OPERATINGSYSTEM | SHTDN_REASON_MINOR_UPGRADE | SHTDN_REASON_FLAG_PLANNED) == FALSE)
		RETURN_SILENTFAIL(FALSE);

	// Shutdown was successful
	//
	return TRUE;
}
// PowerdownMachine()


// ************************************************************************************************
//
//	Function:	RestartMachine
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
BOOL RestartMachine(void)
{
	HANDLE				hToken;
	TOKEN_PRIVILEGES	tkp = { 0 };
 
	// Get a token for this process.
	//
	if (OpenProcessToken(GetCurrentProcess(), TOKEN_ADJUST_PRIVILEGES | TOKEN_QUERY, &hToken) == FALSE)
		RETURN_SILENTFAIL(FALSE);
 
	// Get the LUID for the shutdown privilege.
	//
	LookupPrivilegeValue(NULL, SE_SHUTDOWN_NAME, &tkp.Privileges[0].Luid);
 
	tkp.PrivilegeCount = 1;										// one privilege to set    
	tkp.Privileges[0].Attributes = SE_PRIVILEGE_ENABLED; 
 
	// Get the shutdown privilege for this process.
	//
	AdjustTokenPrivileges(hToken, FALSE, &tkp, 0, (PTOKEN_PRIVILEGES)NULL, 0);
	if (GetLastError() != ERROR_SUCCESS) 
		RETURN_SILENTFAIL(FALSE);
 
	// Shut down the system and force all applications to close.
	//
	if (ExitWindowsEx(EWX_REBOOT | EWX_FORCE, SHTDN_REASON_MAJOR_OPERATINGSYSTEM | SHTDN_REASON_MINOR_UPGRADE | SHTDN_REASON_FLAG_PLANNED) == FALSE)
		RETURN_SILENTFAIL(FALSE);

	// Shutdown was successful
	//
	return TRUE;
}
// RestartMachine()


// ************************************************************************************************
//
//	Function:	Project_SignalShutdown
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
BOOL Project_SignalShutdown(void)
{
	LogPrintf(LOG_INFO, "Terminus Shutdown");

	u64Render_us = 0;

	if (g_pSession)
		g_pSession->Close();

	if (g_pDialogConnections && g_pDialogConnections->IsVisible())		// Closing with Connections open - keep its changes
		g_pDialogConnections->Close();

	CConnection::Save(CConnection::DefaultSpec());						// The Connections, and the Sessions open now (reopened next time)

	App_SignalShutdown();

	Reg_Save(CMonitor::pPrimary);

	CMonitor::Shutdown();
	
	LogShutdown();

	GdiplusShutdown(gdiplusToken);

	bQuit = TRUE;							// Ends the main event loop in _tWinMain()

	return TRUE;
}
// Project_SignalShutdown()


// ************************************************************************************************
//
//	Function:	Project_Destroy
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
BOOL Project_Destroy(void)
{
	LogPrintf(LOG_INFO, "Terminus Destroy");

	// Powerdown Machine
	//
	if (App_TestFlags(APP_FLAG_POWERDOWN))
	{
		PowerdownMachine();
	}

	// Restart Machine
	//
	if (App_TestFlags(APP_FLAG_POWERDOWN))
	{
		RestartMachine();
	}

	App_SetFlags(APP_FLAG_SHUTDOWN_COMPLETE, 0);

	Mutex_Shutdown();

	return TRUE;
}
// Project_Destroy()


// ************************************************************************************************
//
//	Function:	WndProcAbout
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
INT_PTR CALLBACK WndProcAbout(HWND hDlg, UINT message, WPARAM wParam, LPARAM lParam)
{
	UNREFERENCED_PARAMETER(lParam);

	switch (message)
	{
		case WM_INITDIALOG:

			// Change Dialog's Icon
			//
			SendMessage(hDlg, WM_SETICON, ICON_SMALL, (LPARAM)g_hIconSmall);

			// Center Window
			//
			CenterWindow(hDlg, -1, -1);

			return (INT_PTR)TRUE;

		case WM_COMMAND:
			if (LOWORD(wParam) == IDOK || LOWORD(wParam) == IDCANCEL)
			{
				EndDialog(hDlg, LOWORD(wParam));
				return (INT_PTR)TRUE;
			}
			break;
	}

	return (INT_PTR)FALSE;
}
// WndProcAbout()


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
BOOL HandleMouseLDown(CMonitor* pMonitor, POINT _ptMouseMonitor)
{
	BOOL	bHandled = FALSE;
	CPanel* pPanel;

	ASSERT(pMonitor);

	g_ptMouse = _ptMouseMonitor;
	g_ptMouseDown = _ptMouseMonitor;
	g_bLMouseDown = TRUE;
	g_bRMouseDown = FALSE;

	// Give Capture first Shot (FIXME - This is new code)
	//
	if (pMonitor->pCtrlCapture && pMonitor->pCtrlCapture->HandleMouseLDown(_ptMouseMonitor))
		return TRUE;

	// Give Modal next Shot (FIXME - This is new code)
	//
	if (pMonitor->pCtrlModal && pMonitor->pCtrlModal->HandleMouseLDown(_ptMouseMonitor))
		return TRUE;

	// Children
	//
	pPanel = pMonitor->pZOrder;
	while (!bHandled && pPanel)
	{
		bHandled = pPanel->HandleMouseLDown(_ptMouseMonitor);
		pPanel = (CPanel*)pPanel->pNext;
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
BOOL HandleMouseLUp(CMonitor* pMonitor, POINT _ptMouseMonitor)
{
	BOOL bHandled = FALSE;

	ASSERT(pMonitor);

	g_ptMouse = _ptMouseMonitor;
	g_ptMouseDown = { -1, -1 };
	g_bLMouseDown = FALSE;
	g_bRMouseDown = FALSE;

	// Give Capture first Shot
	//
	if (pMonitor->pCtrlCapture && pMonitor->pCtrlCapture->HandleMouseLUp(_ptMouseMonitor))
		return TRUE;

	// Give Modal next Shot
	//
	if (pMonitor->pCtrlModal && pMonitor->pCtrlModal->HandleMouseLUp(_ptMouseMonitor))
		return TRUE;

	// Children
	//
	CPanel*	pPanel = pMonitor->pZOrder;
	while (!bHandled && pPanel)
	{
		pPanel->HandleMouseLUp(_ptMouseMonitor);
		pPanel = (CPanel*)pPanel->pNext;
	}

	return bHandled;
}
// HandleMouseLUp()


// ************************************************************************************************
//
//	Function:	HandleLDoubleClick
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
BOOL HandleLDoubleClick(CMonitor* pMonitor, POINT _ptMouseMonitor)
{
	BOOL bHandled = FALSE;

	ASSERT(pMonitor);

	g_ptMouse = _ptMouseMonitor;
	g_ptMouseDown = _ptMouseMonitor;
	g_bLMouseDown = FALSE;
	g_bRMouseDown = FALSE;

	// Give Capture first Shot (FIXME - This is new code)
	//
	if (pMonitor->pCtrlCapture && pMonitor->pCtrlCapture->HandleMouseLDoubleClick(_ptMouseMonitor))
		return TRUE;

	// Give Modal next Shot (FIXME - This is new code)
	//
	if (pMonitor->pCtrlModal && pMonitor->pCtrlModal->HandleMouseLDoubleClick(_ptMouseMonitor))
		return TRUE;

	// Children
	//
	CPanel*	pPanel = pMonitor->pZOrder;
	while (!bHandled && pPanel)
	{
		bHandled = pPanel->HandleMouseLDoubleClick(_ptMouseMonitor);
		pPanel = (CPanel*)pPanel->pNext;
	}

	return bHandled;
}
// HandleLDoubleClick()


// ************************************************************************************************
//
//	Function:	HandleMouseRDown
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
BOOL HandleMouseRDown(CMonitor* pMonitor, POINT _ptMouseMonitor)
{
	BOOL bHandled = FALSE;

	ASSERT(pMonitor);

	g_ptMouse = _ptMouseMonitor;
	g_ptMouseDown = _ptMouseMonitor;
	g_bLMouseDown = FALSE;
	g_bRMouseDown = TRUE;

	// Children
	//
	CPanel*	pPanel = pMonitor->pZOrder;
	while (!bHandled && pPanel)
	{
		bHandled = pPanel->HandleMouseRDown(_ptMouseMonitor);
		pPanel = (CPanel*)pPanel->pNext;
	}

	return bHandled;
}
// HandleMouseRDown()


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
BOOL HandleMouseRUp(CMonitor* pMonitor, POINT _ptMouseMonitor)
{
	BOOL bHandled = FALSE;

	ASSERT(pMonitor);

	g_ptMouse = _ptMouseMonitor;
	g_ptMouseDown = { -1, -1 };
	g_bLMouseDown = FALSE;
	g_bRMouseDown = FALSE;

	// Something being typed in has its own Menu (Cut, Copy, Paste...)
	//
	if (pMonitor->pCtrlModal && pMonitor->pCtrlModal->HandleMouseRUp(_ptMouseMonitor))
		return TRUE;

	// Children
	//
	CPanel*	pPanel = pMonitor->pZOrder;
	while (!bHandled && pPanel)
	{
		bHandled = pPanel->HandleMouseRUp(_ptMouseMonitor);
		pPanel = (CPanel*)pPanel->pNext;
	}

	return bHandled;
}
// HandleMouseRUp()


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
BOOL HandleMouseMove(CMonitor* pMonitor, POINT _ptMouseMonitor)
{
	BOOL bHandled = FALSE;

	ASSERT(pMonitor);

	g_ptMouse = _ptMouseMonitor;

	// Enter/Leave Logic
	//
	ZeroMemory(&pMonitor->mouseTrackEv, sizeof(TRACKMOUSEEVENT));
	pMonitor->mouseTrackEv.cbSize = sizeof(TRACKMOUSEEVENT);
	pMonitor->mouseTrackEv.dwFlags = TME_LEAVE;
	pMonitor->mouseTrackEv.hwndTrack = pMonitor->hWnd;
	TrackMouseEvent(&pMonitor->mouseTrackEv);
	
	// Give Capture first Shot
	//
	if (pMonitor->pCtrlCapture && pMonitor->pCtrlCapture->HandleMouseMove(_ptMouseMonitor))
		return TRUE;

	// Give Modal next Shot
	//
	if (pMonitor->pCtrlModal && pMonitor->pCtrlModal->HandleMouseMove(_ptMouseMonitor))
		return TRUE;

	// Children
	//
	CPanel* pPanel = pMonitor->pZOrder;
	while (!bHandled && pPanel)
	{
		bHandled = pPanel->HandleMouseMove(_ptMouseMonitor);
		//if (bHandled) TRACE("CMonitor::HandleMouseMove(%s)\n", pPanel->szName);
		pPanel = (CPanel*)pPanel->pNext;
	}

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
BOOL HandleMouseWheel(CMonitor* pMonitor, POINT _ptMouseMonitor, int16_t s16Delta)
{
	BOOL bHandled = FALSE;

	ASSERT(pMonitor);

//	g_ptMouse = _ptMouseMonitor;

	if (pMonitor->pZOrder == NULL)
		return FALSE;						// Nothing to do

	// Give Capture first Shot
	//
	if (pMonitor->pCtrlCapture && pMonitor->pCtrlCapture->HandleMouseWheel(_ptMouseMonitor, s16Delta))
		return TRUE;

	// Give Modal next Shot
	//
	if (pMonitor->pCtrlModal && pMonitor->pCtrlModal->HandleMouseWheel(_ptMouseMonitor, s16Delta))
		return TRUE;

	// Children
	//
	CPanel*	pPanel = pMonitor->pZOrder;
	while (!bHandled && pPanel)
	{
		bHandled = pPanel->HandleMouseWheel(_ptMouseMonitor, s16Delta);
		pPanel = (CPanel*)pPanel->pNext;
	}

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
//	Notes:		Per Microsoft
//
//		wParam	- The virtual - key code of the nonsystem key.See Virtual - Key Codes.
//
//		lParam	- The repeat count, scan code, extended - key flag, context code, previous key - state flag,
//				   and transition - state flag, as shown following.
// 
//		Bits	Mask		Meaning
//		-----	----------	-----------------------------------------------------------------------
//		0-15 	0x0000FFFF	The repeat count for the current message.  The value is the number of 
//							times the keystroke is autorepeated as a result of the user holding
//							down the key.  If the keystroke is held long enough, multiple messages
//							are sent.  However, the repeat count is not cumulative.
// 
//		16-23 	0x007F0000	The scan code.The value depends on the OEM.
// 
//		24 		0x00800000	Indicates whether the key is an extended key, such as the right-hand
//							ALT and CTRL keys that appear on an enhanced 101/102 keyboard.
//							The value is 1 if it is an extended key; otherwise, it is 0.
// 
//		25-28 	0x1F00000	Reserved; do not use.
// 
//		29 		0x20000000	The context code. The value is always 0 for a WM_KEYDOWN message.
// 
//		30 		0x40000000	The previous key state. The value is 1 if the key is down before the
//							message is sent, or it is zero if the key is up.
// 
//		31 		0x80000000	The transition state.  The value is always 0 for a WM_KEYDOWN message.
// 
// ************************************************************************************************
//
BOOL HandleKeyDown(CMonitor* pMonitor, KeyTranslation_t tsKey)
{
	BOOL				bHandled = FALSE;

	ASSERT(pMonitor);

	if (pMonitor->pZOrder == NULL)
		return FALSE;						// Nothing to do

	// Give Capture first Shot (FIXME - This is new code)
	//
	if (pMonitor->pCtrlCapture && pMonitor->pCtrlCapture->HandleKeyDown(tsKey))
		return TRUE;

	// Give Modal next Shot (FIXME - This is new code)
	//
	if (pMonitor->pCtrlModal && pMonitor->pCtrlModal->HandleKeyDown(tsKey))
		return TRUE;

	// Repeats
	//
	tsKey.wRepeats = tsKey.wRepeatCount;
	while (!bHandled && tsKey.wRepeats--)
	{
		CPanel* pPanel = pMonitor->pZOrder;
		while (!bHandled && pPanel)
		{
			bHandled = pPanel->HandleKeyDown(tsKey);
			pPanel = (CPanel*)pPanel->pNext;
		}
	}

	return bHandled;
}
// HandleKeyDown()


// ************************************************************************************************
//
//	Function:	HandleChar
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
BOOL HandleChar(CMonitor* pMonitor, KeyTranslation_t tsKey)
{
	BOOL				bHandled = FALSE;

	ASSERT(pMonitor);

	if (pMonitor->pZOrder == NULL)
		return FALSE;						// Nothing to do

	// Give Capture first Shot (FIXME - This is new code)
	//
	if (pMonitor->pCtrlCapture && pMonitor->pCtrlCapture->HandleChar(tsKey))
		return TRUE;

	// Give Modal next Shot (FIXME - This is new code)
	//
	if (pMonitor->pCtrlModal && pMonitor->pCtrlModal->HandleChar(tsKey))
		return TRUE;

	// Repeats
	//
	tsKey.wRepeats = tsKey.wRepeatCount;
	while (!bHandled && tsKey.wRepeats--)
	{
		CPanel* pPanel = pMonitor->pZOrder;
		while (!bHandled && pPanel)
		{
			bHandled = pPanel->HandleChar(tsKey);
			pPanel = (CPanel*)pPanel->pNext;
		}
	}

	return bHandled;
}
// HandleChar()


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
BOOL OnMouseLeave(CMonitor* pMonitor)
{
	BOOL bHandled = FALSE;

	ASSERT(pMonitor);

	if (pMonitor->pCtrlCapture)	// Hmm
		return TRUE;

	g_ptMouse = { -1, -1 };
	g_ptMouseDown = { -1, -1 };

	// Hover / Potential Hover
	//
	pMonitor->pCtrlNewHover = NULL;
	pMonitor->pCtrlHover = NULL;

	// Children (Panels)
	//
	CPanel* pPanel = pMonitor->pZOrder;
	while (pPanel)
	{
		pPanel->HandleMouseLeave();
		//LogPrintf(LOG_INFO, "OnMouseLeave(%s)", pPanel->szName);
		pPanel = (CPanel*)pPanel->pNext;
	}

	return bHandled;
}
// OnMouseLeave()


// ************************************************************************************************
//
//	Function:	OnMaximized
//
//	Usage:		From WM_SIZE call
//
//	Params:		w	- Client Width
//				h	- Client Height
//
//	Returns:	
//
//	Notes:
//
// ************************************************************************************************
//
BOOL OnMaximized(CMonitor* pMonitor)
{
	BOOL bHandled = FALSE;

	ASSERT(pMonitor);

	if (pMonitor->pZOrder == NULL)
		return FALSE;						// Nothing to do

	bHandled = OnSizeChanged(pMonitor);

	return bHandled;
}
// OnMaximized()


// ************************************************************************************************
//
//	Function:	OnMinimized
//
//	Usage:		From WM_SIZE call
//
//	Params:		w	- Client Width
//				h	- Client Height
//
//	Returns:	
//
//	Notes:
//
// ************************************************************************************************
//
BOOL OnMinimized(CMonitor* pMonitor)
{
	BOOL bHandled = FALSE;

	ASSERT(pMonitor);

	if (pMonitor->pZOrder == NULL)
		return FALSE;						// Nothing to do

	// do something and set bHandled = TRUE;
	
	return bHandled;
}
// OnMinimized()


// ************************************************************************************************
//
//	Function:	OnSizeChanged
//
//	Usage:		From WM_SIZE call
//
//	Params:		w	- Client Width
//				h	- Client Height
//
//	Returns:	
//
//	Notes:
//
// ************************************************************************************************
//
BOOL OnSizeChanged(CMonitor* pMonitor)
{
	Rect_t		rect = { 0 };
	int32_t		w;
	int32_t		h;

	ASSERT(pMonitor);

	u64Render_us = Now_us() + 50;			// Delay Rendering while Sizing

	// Set Monitor Bounds
	//	
	GetClientRect(g_hWnd, &rect);
	w = WIDTH(rect) - 2;
	h = HEIGHT(rect) - 2;
	rect.left = GetSystemMetrics(SM_CXBORDER) + GetSystemMetrics(SM_CXSIZEFRAME) + 6;
	rect.top = GetSystemMetrics(SM_CYBORDER) + GetSystemMetrics(SM_CYSIZEFRAME) + GetSystemMetrics(SM_CYCAPTION) + GetSystemMetrics(SM_CYMENU) + 6;
	rect.right = rect.left + w;
	rect.bottom = rect.top + h;
	pMonitor->SetBounds(&rect);
	pMonitor->Prep();


	// **********************************************************************
	// ***                           Primary                              ***
	// **********************************************************************

	// The View - the whole window
	//
	rect.left = 0;
	rect.top = 0;
	rect.right = w;
	rect.bottom = h;
	if (g_pPanelCanvas)
		g_pPanelCanvas->SetBounds(&rect);

	return TRUE;
}
// OnSizeChanged()


// ************************************************************************************************
//
//	Function:	Project_WindowsMessageHook
//
//	Usage:		SDL calls this for every Windows message before dispatching it
//
//	Params:		pMsg	- The Windows message
//
//	Returns:	false if the message was consumed here
//
//	Notes:		SDL ignores WM_COMMAND, so menu commands become an SDL user event that the
//				main event loop hands to Project_OnMenuCommand()
//
// ************************************************************************************************
//
bool SDLCALL Project_WindowsMessageHook(void* userdata, MSG* pMsg)
{
	SDL_Event	ev;

	UNUSED(userdata);

	if ((pMsg->message == WM_COMMAND) && (pMsg->hwnd == g_hWnd) && (pMsg->lParam == 0))		// Menu or Accelerator
	{
		SDL_zero(ev);
		ev.type = u32MenuEvent;
		ev.user.code = LOWORD(pMsg->wParam);
		SDL_PushEvent(&ev);
		return false;
	}

	return true;
}
// Project_WindowsMessageHook()


// ************************************************************************************************
//
//	Function:	Project_HandleEvent
//
//	Usage:		Main thread - one SDL event from the main event loop
//
//	Params:		pEv		- The SDL event
//
//	Returns:
//
//	Notes:		Input and window changes go to the Monitor's process thread (threadProcess) so
//				they are handled inline with Render()
//
// ************************************************************************************************
//
void Project_HandleEvent(SDL_Event* pEv)
{
	CMonitor*	pMonitor = CMonitor::pPrimary;
	SDL_Event	evChar;
	const char*	pText;
	Uint32		u32Char;

	// Menu Command
	//
	if (pEv->type == u32MenuEvent)
	{
		Project_OnMenuCommand(pEv->user.code);
		return;
	}

	// Edit / Spinner right click Menu - shown here, the command goes back to the process Thread
	//
	if ((pEv->type == u32EditMenuEvent) && (pEv->user.code == EDIT_MENU_BROWSE_FOLDER))
	{
		// Folder Browse for an Edit (New Project's Location) - the folder goes back to the Edit
		//
		IFileOpenDialog*	pFOD = NULL;
		IShellItem*			pItem = NULL;
		IShellItem*			pStart = NULL;
		PWSTR				szPickedW = NULL;
		TCHAR				szStartW[MAX_PATH];
		FILEOPENDIALOGOPTIONS fos;
		char				szFolder[MAX_PATH];
		CCtrlEdit*			pEdit = (CCtrlEdit*)pEv->user.data1;
		HRESULT				hrInit = CoInitializeEx(NULL, COINIT_APARTMENTTHREADED | COINIT_DISABLE_OLE1DDE);

		if (pEdit && pMonitor && SUCCEEDED(CoCreateInstance(CLSID_FileOpenDialog, NULL, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&pFOD))))
		{
			pFOD->GetOptions(&fos);
			pFOD->SetOptions(fos | FOS_PICKFOLDERS | FOS_FORCEFILESYSTEM | FOS_PATHMUSTEXIST);
			pFOD->SetTitle(L"Project Location");

			MultiByteToWideChar(CP_ACP, 0, pEdit->szTextBuffer, -1, szStartW, MAX_PATH);
			if (szStartW[0] && SUCCEEDED(SHCreateItemFromParsingName(szStartW, NULL, IID_PPV_ARGS(&pStart))))
			{
				pFOD->SetFolder(pStart);
				pStart->Release();
			}

			if (SUCCEEDED(pFOD->Show(g_hWnd)) && SUCCEEDED(pFOD->GetResult(&pItem)))
			{
				if (SUCCEEDED(pItem->GetDisplayName(SIGDN_FILESYSPATH, &szPickedW)))
				{
					WideCharToMultiByte(CP_ACP, 0, szPickedW, -1, szFolder, MAX_PATH - 1, NULL, NULL);
					if (szFolder[0] && (szFolder[strlen(szFolder) - 1] != '\\'))
						StringCat(szFolder, "\\");						// A trailing '\' - it's a folder
					CoTaskMemFree(szPickedW);

					SDL_zero(evChar);
					evChar.type = u32EditCmdEvent;
					evChar.user.code = EDIT_CMD_SET_TEXT;
					evChar.user.data1 = pEdit;
					evChar.user.data2 = StringMalloc(szFolder);
					pMonitor->PushThreadMessage(&evChar);
				}
				pItem->Release();
			}
			pFOD->Release();
		}
		if (SUCCEEDED(hrInit))
			CoUninitialize();
		return;
	}

	if ((pEv->type == u32EditMenuEvent) && (pEv->user.code == EDIT_MENU_BROWSE))
	{
		// File Browse for an Edit - the path goes back to the Edit
		//
		OPENFILENAME	ofn;
		TCHAR			szFileW[MAX_PATH] = L"";
		char			szFile[MAX_PATH];
		CCtrlEdit*		pEdit = (CCtrlEdit*)pEv->user.data1;

		if (pEdit)
			MultiByteToWideChar(CP_ACP, 0, pEdit->szTextBuffer, -1, szFileW, MAX_PATH);

		ZeroMemory(&ofn, sizeof(ofn));
		ofn.lStructSize = sizeof(ofn);
		ofn.hwndOwner = g_hWnd;
		ofn.lpstrFilter = L"All Files (*.*)\0*.*\0\0";
		ofn.lpstrFile = szFileW;
		ofn.nMaxFile = MAX_PATH;
		ofn.Flags = OFN_EXPLORER | OFN_ENABLESIZING | OFN_HIDEREADONLY | OFN_FILEMUSTEXIST | OFN_NOCHANGEDIR;
		if (pEdit && pMonitor && GetOpenFileName(&ofn))
		{
			WideCharToMultiByte(CP_ACP, 0, szFileW, -1, szFile, MAX_PATH, NULL, NULL);
			SDL_zero(evChar);
			evChar.type = u32EditCmdEvent;
			evChar.user.code = EDIT_CMD_SET_TEXT;
			evChar.user.data1 = pEdit;
			evChar.user.data2 = StringMalloc(szFile);
			pMonitor->PushThreadMessage(&evChar);
		}
		return;
	}

	if (pEv->type == u32CanvasMenuEvent)											// The Canvas's right-click menu - the pick goes back to the process Thread
	{
		char*	pszPath = NULL;
		UINT	u32Cmd = CPanelCanvas::pInstance ? CPanelCanvas::pInstance->ShowContextMenu(g_hWnd, &pszPath) : 0;

		if (u32Cmd && CMonitor::pPrimary)
		{
			SDL_Event ev;
			SDL_zero(ev);
			ev.type = u32PanelCmdEvent;
			ev.user.code = (Sint32)u32Cmd;
			ev.user.data2 = pszPath;
			CMonitor::pPrimary->PushThreadMessage(&ev);
		}
		else
			StringFree(pszPath);
		return;
	}

	if (pEv->type == u32EditMenuEvent)
	{
		HMENU	hMenu = CreatePopupMenu();
		UINT	uSel = MF_STRING | (pEv->user.code ? MF_ENABLED : MF_GRAYED);
		UINT	uPaste = MF_STRING | (SDL_HasClipboardText() ? MF_ENABLED : MF_GRAYED);
		UINT	u32Cmd;
		POINT	pt;

		if (hMenu)
		{
			AppendMenuA(hMenu, uSel, EDIT_CMD_CUT, "Cut\tCtrl+X");
			AppendMenuA(hMenu, uSel, EDIT_CMD_COPY, "Copy\tCtrl+C");
			AppendMenuA(hMenu, uPaste, EDIT_CMD_PASTE, "Paste\tCtrl+V");
			AppendMenuA(hMenu, uSel, EDIT_CMD_DELETE, "Delete\tDel");
			AppendMenuA(hMenu, MF_SEPARATOR, 0, NULL);
			AppendMenuA(hMenu, MF_STRING, EDIT_CMD_SELECT_ALL, "Select All\tCtrl+A");

			GetCursorPos(&pt);
			SetForegroundWindow(g_hWnd);
			u32Cmd = (UINT)TrackPopupMenu(hMenu, TPM_RETURNCMD | TPM_RIGHTBUTTON | TPM_NONOTIFY, pt.x, pt.y, 0, g_hWnd, NULL);
			DestroyMenu(hMenu);

			if (u32Cmd && pMonitor)
			{
				SDL_zero(evChar);
				evChar.type = u32EditCmdEvent;
				evChar.user.code = (Sint32)u32Cmd;
				evChar.user.data1 = pEv->user.data1;
				pMonitor->PushThreadMessage(&evChar);
			}
		}
		return;
	}

	switch (pEv->type)
	{
		// Close Box / Alt+F4 / File->Exit
		//
		case SDL_EVENT_QUIT:
		case SDL_EVENT_WINDOW_CLOSE_REQUESTED:
			if (!bQuit)
				Project_SignalShutdown();
			break;

		// Typed Text - SDL frees the text on the next poll, so it is passed on a character at a time
		//
		case SDL_EVENT_TEXT_INPUT:
			if (pMonitor)
			{
				pText = pEv->text.text;
				while (pText && *pText)
				{
					u32Char = SDL_StepUTF8(&pText, NULL);
					if ((u32Char < 0x20) || (u32Char == 0x7F) || (u32Char > 0xFFFF))
						continue;					// Control characters come with SDL_EVENT_KEY_DOWN
					SDL_zero(evChar);
					evChar.type = u32CharEvent;
					evChar.user.code = (Sint32)u32Char;
					pMonitor->PushThreadMessage(&evChar);
				}
			}
			break;

		// Handled inline with Render (threadProcess)
		//
		case SDL_EVENT_KEY_DOWN:
		case SDL_EVENT_MOUSE_MOTION:
		case SDL_EVENT_MOUSE_BUTTON_DOWN:
		case SDL_EVENT_MOUSE_BUTTON_UP:
		case SDL_EVENT_MOUSE_WHEEL:
		case SDL_EVENT_WINDOW_MOUSE_LEAVE:
		case SDL_EVENT_WINDOW_RESIZED:
		case SDL_EVENT_WINDOW_MINIMIZED:
		case SDL_EVENT_WINDOW_MAXIMIZED:
		case SDL_EVENT_WINDOW_RESTORED:
			if (pMonitor)
				pMonitor->PushThreadMessage(pEv);
			break;

		default:
			break;
	}
}
// Project_HandleEvent()


// ************************************************************************************************
//
//	Function:	Project_OnMenuCommand
//
//	Usage:		Main thread - a command from the menu bar
//
//	Params:		wmId	- IDM_xxx
//
//	Returns:
//
//	Notes:
//
// ************************************************************************************************
//
void Project_OnMenuCommand(int wmId)
{
	switch (wmId)
	{
		// -- About -------------------
		//
		case IDM_ABOUT:
			DialogBox(g_hInst, MAKEINTRESOURCE(IDD_ABOUTBOX), g_hWnd, WndProcAbout);
			break;

		// -- File -------------------
		//
		case IDM_EXIT:
		case IDM_FILE_EXIT:
			SendMessage(g_hWnd, WM_CLOSE, 0, 0);	// SDL turns WM_CLOSE into SDL_EVENT_WINDOW_CLOSE_REQUESTED
			break;

		// -- File: Open Data File / Save Capture / Save Selection - the dialog here, the work on the process Thread (front window)
		//
		case IDM_FILE_OPEN_DATA:
		case IDM_FILE_SAVE_CAPTURE:
		case IDM_FILE_SAVE_SELECTION:
			if (CPanelCanvas::pInstance && CMonitor::pPrimary)
			{
				char*	pszPath = NULL;
				UINT	u32Cmd = CPanelCanvas::pInstance->FileMenu(g_hWnd, (wmId == IDM_FILE_OPEN_DATA) ? IDM_CTX_OPEN_DATA : ((wmId == IDM_FILE_SAVE_CAPTURE) ? IDM_CTX_SAVE_CAPTURE : IDM_CTX_SAVE_SEL), &pszPath);

				if (u32Cmd)
				{
					SDL_Event ev;
					SDL_zero(ev);
					ev.type = u32PanelCmdEvent;
					ev.user.code = (Sint32)u32Cmd;
					ev.user.data1 = (void*)1;													// The front window, not a right-click's
					ev.user.data2 = pszPath;
					CMonitor::pPrimary->PushThreadMessage(&ev);
				}
				else
					StringFree(pszPath);
			}
			break;
		// -- Connections / Window - the Panels live on the process Thread ----
		//
		case IDM_CONNECTIONS:
		case IDM_WINDOW_CASCADE:
		case IDM_WINDOW_TILE:
		case IDM_WINDOW_NEXT:
		case IDM_WINDOW_VIEW:
		case IDM_WINDOW_SKIN:
		case IDM_SKIN_TEAL:
		case IDM_SKIN_BLUE:
		case IDM_SKIN_ICE:
		case IDM_SKIN_MINT:
			if (CMonitor::pPrimary)
			{
				SDL_Event ev;
				SDL_zero(ev);
				ev.type = u32PanelCmdEvent;
				ev.user.code = wmId;
				CMonitor::pPrimary->PushThreadMessage(&ev);
			}
			break;

		// Recent Files changed - rebuild the menu
		//
		case MNU_RECENT_REFRESH:
			TM_UpdateRecentFilesMenu();
			break;

		default:
			break;
	}
}
// Project_OnMenuCommand()


// ************************************************************************************************
//
//	Function:	VKFromSDL
//
//	Usage:		The Windows virtual-key code for an SDL key
//
//	Params:		key		- SDL keycode (follows the keyboard layout and NumLock)
//				sc		- SDL scancode (physical key)
//				mod		- SDL modifiers (SDL_KMOD_NUM - NumLock)
//
//	Returns:	VK_xxx, 0 if there is none
//
//	Notes:		NumLock off - the Number Pad keys are the arrows, Home, End, Page Up / Down, Insert
//				and Delete printed on them (as Windows has them)
//
// ************************************************************************************************
//
WORD VKFromSDL(SDL_Keycode key, SDL_Scancode sc, SDL_Keymod mod)
{
	SHORT	s16VK;

	// Number Pad with NumLock off - its second meanings
	//
	if (!(mod & SDL_KMOD_NUM))
	{
		switch (key)
		{
			case SDLK_KP_0:			return VK_INSERT;
			case SDLK_KP_1:			return VK_END;
			case SDLK_KP_2:			return VK_DOWN;
			case SDLK_KP_3:			return VK_NEXT;
			case SDLK_KP_4:			return VK_LEFT;
			case SDLK_KP_5:			return VK_CLEAR;
			case SDLK_KP_6:			return VK_RIGHT;
			case SDLK_KP_7:			return VK_HOME;
			case SDLK_KP_8:			return VK_UP;
			case SDLK_KP_9:			return VK_PRIOR;
			case SDLK_KP_PERIOD:	return VK_DELETE;
			default:				break;
		}
	}

	switch (key)
	{
		case SDLK_RETURN:
		case SDLK_KP_ENTER:		return VK_RETURN;
		case SDLK_ESCAPE:		return VK_ESCAPE;
		case SDLK_BACKSPACE:	return VK_BACK;
		case SDLK_TAB:			return VK_TAB;
		case SDLK_SPACE:		return VK_SPACE;
		case SDLK_DELETE:		return VK_DELETE;
		case SDLK_INSERT:		return VK_INSERT;
		case SDLK_HOME:			return VK_HOME;
		case SDLK_END:			return VK_END;
		case SDLK_PAGEUP:		return VK_PRIOR;
		case SDLK_PAGEDOWN:		return VK_NEXT;
		case SDLK_LEFT:			return VK_LEFT;
		case SDLK_RIGHT:		return VK_RIGHT;
		case SDLK_UP:			return VK_UP;
		case SDLK_DOWN:			return VK_DOWN;
		case SDLK_CAPSLOCK:		return VK_CAPITAL;
		case SDLK_NUMLOCKCLEAR:	return VK_NUMLOCK;
		case SDLK_SCROLLLOCK:	return VK_SCROLL;
		case SDLK_PRINTSCREEN:	return VK_SNAPSHOT;
		case SDLK_PAUSE:		return VK_PAUSE;
		case SDLK_APPLICATION:	return VK_APPS;
		case SDLK_LSHIFT:		return VK_LSHIFT;
		case SDLK_RSHIFT:		return VK_RSHIFT;
		case SDLK_LCTRL:		return VK_LCONTROL;
		case SDLK_RCTRL:		return VK_RCONTROL;
		case SDLK_LALT:			return VK_LMENU;
		case SDLK_RALT:			return VK_RMENU;
		case SDLK_LGUI:			return VK_LWIN;
		case SDLK_RGUI:			return VK_RWIN;
		case SDLK_KP_DIVIDE:	return VK_DIVIDE;
		case SDLK_KP_MULTIPLY:	return VK_MULTIPLY;
		case SDLK_KP_MINUS:		return VK_SUBTRACT;
		case SDLK_KP_PLUS:		return VK_ADD;
		case SDLK_KP_PERIOD:	return VK_DECIMAL;
		case SDLK_KP_0:			return VK_NUMPAD0;
		default:				break;
	}

	if ((key >= SDLK_KP_1) && (key <= SDLK_KP_9))
		return (WORD)(VK_NUMPAD1 + (key - SDLK_KP_1));

	if ((sc >= SDL_SCANCODE_F1) && (sc <= SDL_SCANCODE_F12))
		return (WORD)(VK_F1 + (sc - SDL_SCANCODE_F1));

	if ((sc >= SDL_SCANCODE_F13) && (sc <= SDL_SCANCODE_F24))
		return (WORD)(VK_F13 + (sc - SDL_SCANCODE_F13));

	// Printable keys follow the keyboard layout ('a' -> 'A', '/' -> VK_OEM_2, ...)
	//
	if ((key > 0x20) && (key < 0x7F))
	{
		s16VK = VkKeyScanW((WCHAR)key);
		if (s16VK != -1)
			return LOBYTE(s16VK);
	}

	return 0;
}
// VKFromSDL()


// ************************************************************************************************
//
//	Function:	KeyFromSDL
//
//	Usage:		Fills a KeyTranslation_t (what WM_KEYDOWN used to give) from an SDL key event
//
//	Params:		pKey			- SDL_EVENT_KEY_DOWN
//				pTranslation	- Filled in
//
//	Returns:	FALSE if the key is not passed on
//
//	Notes:		Alt combinations and F10 were WM_SYSKEYDOWN (the menu bar's), so they are not passed on
//
// ************************************************************************************************
//
BOOL KeyFromSDL(const SDL_KeyboardEvent* pKey, KeyTranslation_t* pTranslation)
{
	WORD	vk;
	UINT	u32Scan;

	ASSERT(pKey && pTranslation);

	if ((pKey->mod & SDL_KMOD_ALT) || (pKey->key == SDLK_LALT) || (pKey->key == SDLK_RALT) || (pKey->key == SDLK_F10))
		return FALSE;

	vk = VKFromSDL(pKey->key, pKey->scancode, pKey->mod);
	if (vk == 0)
		return FALSE;

	u32Scan = MapVirtualKeyW(vk, MAPVK_VK_TO_VSC_EX);

	ZeroMemory(pTranslation, sizeof(KeyTranslation_t));
	pTranslation->vkCode = vk;
	pTranslation->wScanCode = LOBYTE(u32Scan);
	pTranslation->bExtendedKey = (HIBYTE(u32Scan) == 0xE0) || (pKey->key == SDLK_KP_ENTER);
	pTranslation->bWasKeyDown = pKey->repeat ? TRUE : FALSE;
	pTranslation->wRepeatCount = 1;
	pTranslation->wRepeats = 1;
	pTranslation->bKeyReleased = FALSE;
	pTranslation->wKeyFlags = (WORD)(pTranslation->wScanCode | (pTranslation->bExtendedKey ? KF_EXTENDED : 0) | (pTranslation->bWasKeyDown ? KF_REPEAT : 0));

	if (pTranslation->bExtendedKey)
		pTranslation->wScanCode = MAKEWORD(pTranslation->wScanCode, 0xE0);

	return TRUE;
}
// KeyFromSDL()


// ************************************************************************************************
//
//	Function:	ControlCharFromSDL
//
//	Usage:		The control character WM_CHAR used to send for a key (SDL_EVENT_TEXT_INPUT carries only printable text)
//
//	Params:		pKey	- SDL_EVENT_KEY_DOWN
//
//	Returns:	Backspace 8, Tab 9, Enter 13, Escape 27, Ctrl+A..Z 1..26, otherwise 0
//
//	Notes:
//
// ************************************************************************************************
//
WORD ControlCharFromSDL(const SDL_KeyboardEvent* pKey)
{
	ASSERT(pKey);

	switch (pKey->key)
	{
		case SDLK_BACKSPACE:	return 8;
		case SDLK_TAB:			return 9;
		case SDLK_RETURN:
		case SDLK_KP_ENTER:		return 13;
		case SDLK_ESCAPE:		return 27;
		default:				break;
	}

	if ((pKey->mod & SDL_KMOD_CTRL) && (pKey->key >= SDLK_A) && (pKey->key <= SDLK_Z))
		return (WORD)(pKey->key - SDLK_A + 1);

	return 0;
}
// ControlCharFromSDL()


// ************************************************************************************************
//
//	Function:	PointFromSDL
//
//	Usage:		SDL window coordinates -> Monitor (client pixel) coordinates
//
//	Params:
//
//	Returns:
//
//	Notes:
//
// ************************************************************************************************
//
POINT PointFromSDL(CMonitor* pMonitor, float x, float y)
{
	POINT	pt;
	float	fDensity = 1.0f;

	if (pMonitor && pMonitor->sdlWindow)
		fDensity = SDL_GetWindowPixelDensity(pMonitor->sdlWindow);
	if (fDensity <= 0.0f)
		fDensity = 1.0f;

	pt.x = (LONG)SDL_floorf(x * fDensity);
	pt.y = (LONG)SDL_floorf(y * fDensity);

	return pt;
}
// PointFromSDL()


// ************************************************************************************************
//
//	Function:	Project_ProcessFrame
//
//	Usage:		One frame: Render the Monitor, then handle the SDL events queued for it
//
//	Params:		pMonitor	- The Monitor
//
//	Returns:	TRUE
//
//	Notes:		USE_SDL3 - called from the main event loop (the Main Thread renders and presents)
//				GDI      - called from threadProcess, as before
//
// ************************************************************************************************
//
BOOL Project_ProcessFrame(CMonitor* pMonitor)
{
	MonitorMsg_t	msg;
	SDL_Event*		pEv;
	KeyTranslation_t tsKey;
	WORD			wChar;
	POINT			pt = { 0 };
	int16_t			s16Delta;

	// Render
	//
	if (pMonitor && u64Render_us && (Now_us() > u64Render_us) && (IsIconic(g_hWnd) == FALSE))
	{
		pMonitor->Render();								// Render each Panel onto Monitor Surface (Composite)
		#ifdef USE_SDL3
		pMonitor->PresentSDL();							// Monitor Surface -> SDL_Renderer -> window (vsync)
		#else
		pMonitor->PostRender();							// Monitor Surface -> window DC (GDI)
		#endif
	}

	// SDL Event Processing (pushed by Project_HandleEvent)
	//
	while (pMonitor->GetThreadMessage(&msg))
	{
		pEv = &msg.ev;

		// Connections / Window menu commands (from the Main Thread)
		//
		if (pEv->type == u32PanelCmdEvent)
		{
			switch (pEv->user.code)
			{
				case IDM_CONNECTIONS:
					if (g_pDialogConnections && !g_pDialogConnections->IsVisible())
						g_pDialogConnections->Open();
					break;
				case IDM_WINDOW_CASCADE:	if (g_pPanelCanvas) g_pPanelCanvas->Cascade();		break;
				case IDM_WINDOW_TILE:		if (g_pPanelCanvas) g_pPanelCanvas->Tile();			break;
				case IDM_WINDOW_NEXT:		if (g_pPanelCanvas) g_pPanelCanvas->NextWindow();	break;
				case IDM_WINDOW_VIEW:		if (g_pPanelCanvas) g_pPanelCanvas->ToggleView();	break;
				case IDM_WINDOW_SKIN:		if (g_pPanelCanvas) g_pPanelCanvas->SetSkin((g_pPanelCanvas->s32Skin + 1) % (int32_t)CANVAS_SKINS);	break;
				case IDM_SKIN_TEAL:
				case IDM_SKIN_BLUE:
				case IDM_SKIN_ICE:
				case IDM_SKIN_MINT:			if (g_pPanelCanvas) g_pPanelCanvas->SetSkin(pEv->user.code - IDM_SKIN_TEAL);	break;

				default:																// The Canvas's right-click menu (data2 = a file, or NULL)
					if ((pEv->user.code >= IDM_CTX_FIRST) && (pEv->user.code <= IDM_CTX_LAST))
					{
						if (g_pPanelCanvas && pEv->user.data1)											// The File menu - the front window
							g_pPanelCanvas->FrontCommand((uint32_t)pEv->user.code, (const char*)pEv->user.data2);
						else if (g_pPanelCanvas)
							g_pPanelCanvas->ContextCommand((uint32_t)pEv->user.code, (const char*)pEv->user.data2);
						pEv->user.data2 = StringFree((char*)pEv->user.data2);
					}
					break;
			}
			continue;
		}

		// Edit / Spinner Menu command (from the Main Thread)
		//
		if (pEv->type == u32EditCmdEvent)
		{
			CCtrl* pCtrl = (CCtrl*)pEv->user.data1;
			if (pEv->user.code == EDIT_CMD_SET_TEXT)
			{
				if (pCtrl && (pCtrl->u8Type == CTRL_TYPE_EDIT))
					((CCtrlEdit*)pCtrl)->SetText((char*)pEv->user.data2);
				pEv->user.data2 = StringFree((char*)pEv->user.data2);
			}
			else if (pCtrl && (pCtrl->u8Type == CTRL_TYPE_EDIT))
				((CCtrlEdit*)pCtrl)->EditCommand((uint32_t)pEv->user.code);
			else if (pCtrl && (pCtrl->u8Type == CTRL_TYPE_SPINNER))
				((CCtrlSpinner*)pCtrl)->EditCommand((uint32_t)pEv->user.code);
			continue;
		}

		// Typed Character (from SDL_EVENT_TEXT_INPUT, one at a time)
		//
		if (pEv->type == u32CharEvent)
		{
			ZeroMemory(&tsKey, sizeof(tsKey));
			tsKey.wScanCode = (WORD)pEv->user.code;
			tsKey.wRepeatCount = 1;
			HandleChar(pMonitor, tsKey);
			continue;
		}

		switch (pEv->type)
		{
			// Window Size
			//
			case SDL_EVENT_WINDOW_MAXIMIZED:
				OnMaximized(pMonitor);
				break;

			case SDL_EVENT_WINDOW_MINIMIZED:
				OnMinimized(pMonitor);
				break;

			case SDL_EVENT_WINDOW_RESIZED:
			case SDL_EVENT_WINDOW_RESTORED:
				OnSizeChanged(pMonitor);
				break;

			// Keyboard (+ the control character WM_CHAR used to send after it)
			//
			case SDL_EVENT_KEY_DOWN:
				if (KeyFromSDL(&pEv->key, &tsKey))
				{
					HandleKeyDown(pMonitor, tsKey);

					wChar = ControlCharFromSDL(&pEv->key);
					if (wChar)
					{
						tsKey.wScanCode = wChar;
						tsKey.wRepeatCount = 1;
						HandleChar(pMonitor, tsKey);
					}
				}
				break;

			// Mouse Buttons
			//
			case SDL_EVENT_MOUSE_BUTTON_DOWN:
				pt = PointFromSDL(pMonitor, pEv->button.x, pEv->button.y);
				if (pEv->button.button == SDL_BUTTON_LEFT)
				{
					if ((pEv->button.clicks >= 2) && ((pEv->button.clicks % 2) == 0))
						HandleLDoubleClick(pMonitor, pt);
					else
						HandleMouseLDown(pMonitor, pt);
				}
				else if (pEv->button.button == SDL_BUTTON_RIGHT)
				{
					HandleMouseRDown(pMonitor, pt);
				}
				break;

			case SDL_EVENT_MOUSE_BUTTON_UP:
				pt = PointFromSDL(pMonitor, pEv->button.x, pEv->button.y);
				if (pEv->button.button == SDL_BUTTON_LEFT)
					HandleMouseLUp(pMonitor, pt);
				else if (pEv->button.button == SDL_BUTTON_RIGHT)
					HandleMouseRUp(pMonitor, pt);
				break;

			// Mouse Move
			//
			case SDL_EVENT_MOUSE_MOTION:
				pt = PointFromSDL(pMonitor, pEv->motion.x, pEv->motion.y);
				HandleMouseMove(pMonitor, pt);
				break;

			// Mouse Wheel (+1 = one notch towards the user, as with WM_MOUSEWHEEL before)
			//
			case SDL_EVENT_MOUSE_WHEEL:
				pt = PointFromSDL(pMonitor, pEv->wheel.mouse_x, pEv->wheel.mouse_y);
				s16Delta = (int16_t)-pEv->wheel.integer_y;
				if (pEv->wheel.direction == SDL_MOUSEWHEEL_FLIPPED)
					s16Delta = -s16Delta;
				if (s16Delta)
					HandleMouseWheel(pMonitor, pt, s16Delta);
				break;

			// Mouse Leave
			//
			case SDL_EVENT_WINDOW_MOUSE_LEAVE:
				OnMouseLeave(pMonitor);
				break;

			default:
				LogPrintf(LOG_INFO, "Unknown Process Event (0x%X)", pEv->type);
				break;
		}

	} // while (GetThreadMessage(

	// Transition to Shutdown
	//
	if (APP_SHUTDOWN())
	{
		LogPrintf(LOG_INFO, "Application Shutdown Requested.");
		App_SetFlags(0, APP_FLAG_ENABLED | APP_FLAG_SHUTDOWN);
	}

	return TRUE;
}
// Project_ProcessFrame()


// ************************************************************************************************
//
//	Function:	threadProcess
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
uint32_t threadProcess(void* vpThread)
{
	#define			FPS_TARGET_HZ	40

	Thread_t*		pThread;
	CMonitor*		pMonitor;
	uint32_t		u32Sleep_ms = 20;
	uint64_t		u64Elapsed_us;
	uint64_t		u64Now_us;
	uint64_t		_u64RenderFrame = 0;
	uint64_t		u64FrameLastFPS_us = 0;
	float			fFrameRate;
	
	pThread = (Thread_t*)vpThread;
	if (pThread == NULL)
		return 0;

	// Could be Primary or Secondary
	//
	pMonitor = (CMonitor*)pThread->vpParameter1;
	if (pMonitor == NULL)
	{
		LogPrintf(LOG_FAIL, "threadProcess::pMonitor == NULL");
		return Thread_Exit(pThread, THREAD_EXIT_ERROR);
	}

	// Initialize COM (for this Thread)
	//
	if (CoInitialize(NULL) == S_FALSE)
	{
		LogPrintf(LOG_FAIL, "threadProcess::CoInitialize()::Failed.");
		return Thread_Exit(pThread, THREAD_EXIT_ERROR);
	}

	Thread_SetRunning(pThread, TRUE);

	while (THREAD_ENABLED(pThread))
	{
		Project_ProcessFrame(pMonitor);

		// Calculate FPS
		//
		++g_u64RenderFrame;
		u64Now_us = Now_us();
		if (g_u64RenderFrame && (u64Now_us > (u64FrameLastFPS_us + (5ULL * 60ULL * 10000ULL))))		// Average over 3 Seconds
		{
			u64Elapsed_us = u64Now_us - u64FrameLastFPS_us;
			fFrameRate = (float)(g_u64RenderFrame - _u64RenderFrame) / (float)u64Elapsed_us;
			fFrameRate = 1000000.0f * fFrameRate;
			g_fRenderFPS = (g_fRenderFPS + fFrameRate) / 2.0f;
			_u64RenderFrame = g_u64RenderFrame;
			u64FrameLastFPS_us = u64Now_us;

			u64Elapsed_us = u64Now_us - u64FrameLastFPS_us;
			if (g_fRenderFPS > FPS_TARGET_HZ)
				++u32Sleep_ms;
			else if (g_fRenderFPS < FPS_TARGET_HZ)
				--u32Sleep_ms;
			u32Sleep_ms = LIMIT(u32Sleep_ms, 10, 50);
		}
				
		//Thread_Sleep(pThread, u32Sleep_ms);
		Thread_Sleep(pThread, 10);

	} // while (THREAD_ENABLED

	// Close Thread
	//
	Thread_SetRunning(pThread, FALSE);

	// GDI+ Shutdown
	//
	//GdiplusShutdown(gdiplusToken);

	CoUninitialize();
	
	return Thread_Exit(pThread, 0);
}
// threadProcess()


// ************************************************************************************************
//
//	Function:	TM_UpdateRecentFilesMenu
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
BOOL TM_UpdateRecentFilesMenu(void)
{
	HMENU		hMenu;
	HMENU		hMenuFile;
	HMENU		hMenuRecents;
	int			n;

	hMenu = GetMenu(g_hWnd);
	hMenuFile = GetSubMenu(hMenu, 0);
	hMenuRecents = NULL;
	for (n = 0; hMenuFile && (n < GetMenuItemCount(hMenuFile)) && (hMenuRecents == NULL); ++n)	// The File menu's sub menu (Recent Files), wherever it sits
		hMenuRecents = GetSubMenu(hMenuFile, n);
	if (hMenuRecents == NULL)
		return FALSE;

	n = GetMenuItemCount(hMenuRecents);
	while (n > 0)
	{
		DeleteMenu(hMenuRecents, 0, MF_BYPOSITION);
		n = GetMenuItemCount(hMenuRecents);
	}

	for (n = 0; n < MAX_RECENT; ++n)
	{
		if (g_tsRecentFiles[n].szFileSpec[0])
			AppendMenuA(hMenuRecents, MF_STRING, MNU_RECENT_BASE + n, g_tsRecentFiles[n].szFileSpec);
	}
	if (GetMenuItemCount(hMenuRecents) == 0)
		AppendMenuA(hMenuRecents, MF_STRING | MF_GRAYED, 0, "(none)");

	return TRUE;
}
// TM_UpdateRecentFilesMenu()


// ************************************************************************************************
//
//	Function:	TM_AddRecentFile
//
//	Usage:		Puts a file at the top of the Recent Files (the one loaded at startup)
//
//	Params:		szSpec		- The file
//
//	Returns:	TRUE
//
//	Notes:		Already in the list - it moves to the top. Saved to the Registry by Reg_Save().
//				Call TM_RequestRecentMenu() after, to rebuild the menu on the Main Thread.
//
// ************************************************************************************************
//
BOOL TM_AddRecentFile(const char* szSpec)
{
	int32_t	n;
	int32_t	s32Found = MAX_RECENT - 1;

	if ((szSpec == NULL) || (szSpec[0] == 0))
		return FALSE;

	// Already there?
	//
	for (n = 0; n < MAX_RECENT; ++n)
	{
		if (_stricmp(g_tsRecentFiles[n].szFileSpec, szSpec) == 0)
		{
			s32Found = n;
			break;
		}
	}

	// Slide the ones above it down, it goes on top
	//
	for (n = s32Found; n > 0; --n)
		g_tsRecentFiles[n] = g_tsRecentFiles[n - 1];
	ZeroMemory(&g_tsRecentFiles[0], sizeof(RecentFile_t));
	StringCopy(g_tsRecentFiles[0].szFileSpec, (char*)szSpec);

	return TRUE;
}
// TM_AddRecentFile()


// ************************************************************************************************
//
//	Function:	TM_RemoveRecentFile
//
//	Usage:		Takes a file out of the Recent Files (ie. it is gone)
//
//	Params:		szSpec		- The file
//
//	Returns:	TRUE if it was there
//
//	Notes:
//
// ************************************************************************************************
//
BOOL TM_RemoveRecentFile(const char* szSpec)
{
	int32_t	n;
	int32_t	m;

	if (szSpec == NULL)
		return FALSE;

	for (n = 0; n < MAX_RECENT; ++n)
	{
		if (_stricmp(g_tsRecentFiles[n].szFileSpec, szSpec) == 0)
		{
			for (m = n; m < (MAX_RECENT - 1); ++m)
				g_tsRecentFiles[m] = g_tsRecentFiles[m + 1];
			ZeroMemory(&g_tsRecentFiles[MAX_RECENT - 1], sizeof(RecentFile_t));
			return TRUE;
		}
	}

	return FALSE;
}
// TM_RemoveRecentFile()


// ************************************************************************************************
//
//	Function:	TM_RequestRecentMenu
//
//	Usage:		Any Thread - asks the Main Thread to rebuild the Recent Files menu
//
//	Params:
//
//	Returns:	TRUE if the request was queued
//
//	Notes:
//
// ************************************************************************************************
//
BOOL TM_RequestRecentMenu(void)
{
	SDL_Event	ev;

	SDL_zero(ev);
	ev.type = u32MenuEvent;
	ev.user.code = MNU_RECENT_REFRESH;

	return SDL_PushEvent(&ev) ? TRUE : FALSE;
}
// TM_RequestRecentMenu()


// ************************************************************************************************
//
//	Function:	TM_FindMyResource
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
BOOL TM_FindMyResource(char* szDest, char* szResource)
{
	// Absolute Path
	//
	StringCopy(szDest, szResource);
	if (FILE_FileExists(szDest))
		return TRUE;

	// Root Folder
	//
	StringCopy(szDest, App_GetRootFolder());
	StringAppendSlash(szDest);
	StringCat(szDest, szResource);
	if (FILE_FileExists(szDest))
		return TRUE;

	// Resources Folder
	//
	StringCopy(szDest, App_GetResourcesFolder());
	StringAppendSlash(szDest);
	StringCat(szDest, szResource);
	if (FILE_FileExists(szDest))
		return TRUE;

	// Renderings Folder
	//
	StringCopy(szDest, App_GetRootFolder());
	StringAppendSlash(szDest);
	StringCat(szDest, "#Renderings");
	StringAppendSlash(szDest);
	StringCat(szDest, szResource);
	if (FILE_FileExists(szDest))
		return TRUE;

	return FALSE;
}
// TM_FindMyResource()


// ************************************************************************************************
//
//	Function:	Project_EditContextMenu
//
//	Usage:		Process Thread - right click in an Edit or Spinner being typed in: asks the Main
//				Thread for the Cut / Copy / Paste / Delete / Select All Menu
//
//	Params:		pCtrl		- The CCtrlEdit or CCtrlSpinner
//				ptMonitor	- Mouse point (the Menu goes at the cursor)
//				bSelection	- Text is Selected (Cut, Copy, Delete enabled)
//
//	Returns:	TRUE (the right click is handled)
//
//	Notes:		The pick comes back to the Ctrl's EditCommand()
//				on the process Thread.
//
// ************************************************************************************************
//
BOOL Project_CanvasContextMenu(void)
{
	SDL_Event	ev;

	SDL_zero(ev);
	ev.type = u32CanvasMenuEvent;
	return SDL_PushEvent(&ev) ? TRUE : FALSE;
}


BOOL Project_EditContextMenu(CCtrl* pCtrl, POINT ptMonitor, BOOL bSelection)
{
	SDL_Event	ev;

	UNUSED(ptMonitor);

	SDL_zero(ev);
	ev.type = u32EditMenuEvent;
	ev.user.code = bSelection ? 1 : 0;
	ev.user.data1 = pCtrl;

	return SDL_PushEvent(&ev) ? TRUE : FALSE;
}
// Project_EditContextMenu()


// ************************************************************************************************
//
//	Function:	Project_TitleDocumentW
//
//	Usage:		The Window Title's last part (CMonitor::SetTitle) - the open document
//
//	Params:		szDestW		- [OUT] The text
//				stMaxW		- TCHARs in szDestW
//
//	Returns:
//
//	Notes:		Empty until Terminus opens a Session (then its name, * when changed)
//
// ************************************************************************************************
//
void Project_TitleDocumentW(TCHAR* szDestW, size_t stMaxW)
{
	if ((szDestW == NULL) || (stMaxW == 0))
		return;

	szDestW[0] = 0;												// Nothing open yet
}
// Project_TitleDocumentW()


// ************************************************************************************************
//
//	Function:	TM_RequestFileBrowse
//
//	Usage:		Process Thread - asks the Main Thread for an Open File dialog, the file chosen is
//				put in pEdit (EDIT_CMD_SET_TEXT)
//
//	Params:		pEdit		- The Edit to fill
//
//	Returns:	TRUE if the request was queued
//
//	Notes:		Starts at the file already in the Edit
//
// ************************************************************************************************
//
BOOL TM_RequestFileBrowse(CCtrlEdit* pEdit)
{
	SDL_Event	ev;

	SDL_zero(ev);
	ev.type = u32EditMenuEvent;
	ev.user.code = EDIT_MENU_BROWSE;
	ev.user.data1 = pEdit;

	return SDL_PushEvent(&ev) ? TRUE : FALSE;
}
// TM_RequestFileBrowse()


// ************************************************************************************************
//
//	Function:	TM_RequestFolderBrowse
//
//	Usage:		Process Thread - asks the Main Thread for a Folder picker, the folder chosen is
//				put in pEdit (EDIT_CMD_SET_TEXT)
//
//	Params:		pEdit		- The Edit to fill
//
//	Returns:	TRUE if the request was queued
//
//	Notes:		Starts at the folder already in the Edit
//
// ************************************************************************************************
//
BOOL TM_RequestFolderBrowse(CCtrlEdit* pEdit)
{
	SDL_Event	ev;

	SDL_zero(ev);
	ev.type = u32EditMenuEvent;
	ev.user.code = EDIT_MENU_BROWSE_FOLDER;
	ev.user.data1 = pEdit;

	return SDL_PushEvent(&ev) ? TRUE : FALSE;
}
// TM_RequestFolderBrowse()



// Project.cpp




















