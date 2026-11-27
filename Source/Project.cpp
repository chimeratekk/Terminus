// ************************************************************************************************
//
//	Copyright @ 2023 - ChimeraTekk (Syntactics)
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
	#include "DataItems.h"
	#include "UART.h"
	#include "SOK.h"
	#include "M_SYS_Types.h"
	#include "CRC.h"
	#include "Port.h"
};

#include "Registry.hpp"
#include "UI.hpp"
#include "TTF.hpp"
#include "Monitor.hpp"
#include "Ctrl.hpp"
#include "Panel.hpp"
#include "PanelView.hpp"
#include "Process.hpp"
#include "Session.hpp"


// *** G L O B A L S ******************************************************************************

HINSTANCE							g_hInst = NULL;
HWND								g_hWnd = NULL;
HICON								g_hIcon = NULL;
HICON								g_hIconSmall = NULL;
WINDOWPLACEMENT						g_wp = { 0 };
float								g_fRenderFPS = 40.0f;
uint64_t							g_u64RenderFrame = 0;
HWND								g_hWndToolBar = NULL;

POINT								g_ptMouse = { -1, -1 };
POINT								g_ptMouseDown = { -1, -1 };
BOOL								g_bLMouseDown = FALSE;
BOOL								g_bRMouseDown = FALSE;

uint8_t								g_u8Device = DEVICE_NONE;

CPanelView*							g_pPanelView = NULL;
CSession*							g_pSession = NULL;


// *** C O N S T S ********************************************************************************

IResource_t							g_IResources[RES_COUNT] = {
	{ RES_NONE,						"",									RES_FLAG_NONE },		// 0		// Semi const (back half gets calculated at runtime)
};


// *** L O C A L S ********************************************************************************

static uint64_t						u64Render_us = 0;
static uint32_t						u32Displays = 0;

static GdiplusStartupInput			gdiPlusStartupInput;
static GdiplusStartupOutput			gdiPlusStartupOutput;
static ULONG_PTR					gdiPlusToken;
static Gdiplus::Status				gdiPlusStatus;

static CUI*							pUI = NULL;


// *** S T A T I C - F U N C T I O N S ************************************************************

static BOOL							InitInstance(HINSTANCE hInstance, TCHAR* szExeW, TCHAR* szCmdLineW, int nCmdShow);
static INT_PTR CALLBACK				WndProcAbout(HWND hDlg, UINT message, WPARAM wParam, LPARAM lParam);
static LRESULT CALLBACK				WndProcMain(HWND hWnd, UINT message, WPARAM wParam, LPARAM lParam);

static BOOL							HandleMouseLDown(CMonitor* pMonitor, POINT ptMouseMonitor);
static BOOL							HandleMouseLUp(CMonitor* pMonitor, POINT ptMouseMonitor);
static BOOL							HandleLDoubleClick(CMonitor* pMonitor, POINT ptMouseMonitor);
static BOOL							HandleMouseRDown(CMonitor* pMonitor, POINT ptMouseMonitor);
static BOOL							HandleMouseRUp(CMonitor* pMonitor, POINT ptMouseMonitor);
static BOOL							HandleMouseMove(CMonitor* pMonitor, POINT ptMouseMonitor);
static BOOL							HandleMouseWheel(CMonitor* pMonitor, POINT ptMouseMonitor, int16_t s16Delta);
static BOOL							HandleChar(CMonitor* pMonitor, WPARAM wParam, LPARAM lParam);
static BOOL							HandleKeyDown(CMonitor* pMonitor, WPARAM wParam, LPARAM lParam);

static BOOL							OnMouseLeave(CMonitor* pMonitor);
static BOOL							OnSizeChanged(CMonitor* pMonitor);
static BOOL							OnMinimized(CMonitor* pMonitor);
static BOOL							OnMaximized(CMonitor* pMonitor);
static BOOL							OnMinimized(CMonitor* pMonitor);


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
	MSG		msg = { 0 };
	TCHAR	szExeW[MAX_PATH];
	TCHAR	szCmdLineW[MAX_PATH];
	HACCEL	hAccelTable;

	UNUSED(hPrevInstance);

	PrimaryRegisterWndClass(hInstance);
	
	// Perform Application Initialization
	//
	wcscpy(szExeW, __wargv[0]);
	wcscpy(szCmdLineW, lpCmdLine);
	if (InitInstance(hInstance, szExeW, szCmdLineW, nCmdShow) == FALSE)
		return 0;

	// Accelerators
	//
	hAccelTable = LoadAccelerators(hInstance, MAKEINTRESOURCE(IDC_SIM));

	// Main Message Loop
	//
	while (GetMessage(&msg, NULL, 0, 0) && APP_ENABLED())
	{
		TranslateMessage(&msg);
		DispatchMessage(&msg);
	}

	// Cleanup
	//
	Project_Destroy();

	return (int)msg.wParam;
}
// _tWinMain()


// ************************************************************************************************
//
//	Function:	PrimaryRegisterWndClass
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
ATOM PrimaryRegisterWndClass(HINSTANCE hInstance)
{
	WNDCLASSEX			wcex = { 0 };
	wcex.cbSize			= sizeof(WNDCLASSEX);
	wcex.style			= CS_HREDRAW | CS_VREDRAW | CS_DBLCLKS;
	wcex.lpfnWndProc	= WndProcMain;
	wcex.cbClsExtra		= 0;
	wcex.cbWndExtra		= 0;
	wcex.hInstance		= hInstance;
	wcex.hIcon			= LoadIcon(NULL, MAKEINTRESOURCE(IDI_SIM));
	wcex.hCursor		= LoadCursor(NULL, IDC_ARROW);
	wcex.hbrBackground	= CreateSolidBrush( COLOR_BLACK );
	wcex.lpszMenuName	= NULL;	// MAKEINTRESOURCE(IDR_MENU);
	wcex.lpszClassName	= TEXT(SZ_WND_CLASS_PRIMARY);
	wcex.hIconSm		= LoadIcon(NULL, MAKEINTRESOURCE(IDI_SMALL));
	return				RegisterClassEx(&wcex);
}
// PrimaryRegisterWndClass()


// ************************************************************************************************
// ***                                       Registry                                           ***
// ************************************************************************************************

// Reg_Load/Reg_Save are Defined here instead of Registry.hpp because they are highly 
// application specific.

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
BOOL Reg_Load(void)
{
	char			szFullKey[MAX_PATH];
	HKEY			hKey = NULL;
	DWORD			dwType;
	DWORD			dwLen;
	DWORD			dwValue = 0;
	LONG			lRet;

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

	// Device
	//
	dwType = 0;
	dwLen = sizeof(DWORD);
	lRet = RegQueryValueExA(hKey, "Device", 0, &dwType, (BYTE*)&dwValue, &dwLen);
	g_u8Device = dwValue;

	RegCloseKey(hKey);

	return TRUE;
}
// Reg_Load()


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
	HKEY			hKey = NULL;
	DWORD			dwType;
	DWORD			dwLen;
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
	WINDOWPLACEMENT	wp;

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

	// Displays
	//
	dwValue = u32Displays;
	RegSetValueExA(hKey, "Displays", 0, REG_DWORD, (BYTE*)&dwValue, sizeof(DWORD));

	// Device
	//
	dwValue = g_u8Device;
	RegSetValueExA(hKey, "Device", 0, REG_DWORD, (BYTE*)&dwValue, sizeof(DWORD));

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
	char		szCmdLine[MAX_PATH] = "";
	char		szSwitch[MAX_PATH] = "";
	char		szArg[MAX_PATH] = "";
	char		szValue[MAX_PATH] = "";
	char		szName[MAX_PATH] = "";
	char		szSpec[MAX_PATH] = "";
	char		szLogicalName[MAX_NAME];
//	char		szPhysicalName[MAX_NAME];
	char*		pT;
	char*		pD;
	char*		pS;
	CMonitor*	pMonitor;
	Port_t*		pPort;

	g_hInst = hInstance;

	// Icons
	//
	g_hIcon = LoadIcon(g_hInst, MAKEINTRESOURCE(IDI_SIM));
	g_hIconSmall = LoadIcon(g_hInst, MAKEINTRESOURCE(IDI_SMALL));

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
	gdiPlusStatus = GdiplusStartup(&gdiPlusToken, &gdiPlusStartupInput, &gdiPlusStartupOutput);
	if (gdiPlusStatus == Ok)
		LogPrintf(LOG_INFO, "GDI+ v%d (Main)", gdiPlusStartupInput.GdiplusVersion);
	else
		LogPrintf(LOG_FAIL, "GdiplusStartup()::Failed", cGdiplusStatus[gdiPlusStatus]);

	// Registry
	//
	Reg_Init(SZ_REG_KEY);

	// Install LOG (benign)
	//
	LogInstall();

	// Copyright
	//
	LogPrintf(LOG_INFO, "%s - v%s - %s %s", SZ_BUILD_NAME, SZ_VERSION, SZ_COPYRIGHT, SZ_WEBSITE);
	LogPrintf(LOG_INFO, "GIT: %s", VERSION_COMMIT_HASH);
	LogPrintf(LOG_INFO, "     %s", VERSION_COMMIT_AUTHOR);
	LogPrintf(LOG_INFO, "     '%s", VERSION_COMMIT_COMMENT);

	/*
	// Verify Footer size
	//
	n = sizeof(VideoFooter_t);
	if (n != VFOOTER_SIZE)
		LogPrintf(LOG_FAIL, "sizeof(VideoFooter_t:%d) != %d", n, VFOOTER_SIZE);
	*/

	// --- szRegRootFolder - Root Folder (via exe) ----------------------------
	//
	TCHAR2CHAR(szRegRootFolder, szExeW);									// 'C:\...\Sim.exe'
	StringToLinux(szRegRootFolder);											// '<Root>/_Bin/Sim.exe'
//	StringGetFilePath(szRegRootFolder, szRegRootFolder);					// '<Root>/_Bin' (Commented out for standalone App)
	StringGetFilePath(szRegRootFolder, szRegRootFolder);					// '<Root>'

	// Command Line (any order)
	//
	//	Terminus.exe </Switch>=<Value> /#="Define"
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

		else																// Arguments
		{
		}

		pS = StringNextDelimited(szArg, pS, ' ');
	}

	// --- Standalone exe NO support Folders ---------

	// _Bin Folder
	//
//	StringCopy(szRegBinFolder, szRegRootFolder);							// '<Root>'
//	StringAppendSlash(szRegBinFolder);										// '<Root>/'
//	StringCat(szRegBinFolder, SZ_BIN_FOLDER);								// '<Root>/_Bin'

	// _Config Folder
	//
//	StringCopy(szRegConfigFolder, szRegRootFolder);							// '<Root>'
//	StringAppendSlash(szRegConfigFolder);									// '<Root>/'
//	StringCat(szRegConfigFolder, SZ_CONFIG_FOLDER);							// '<Root>/_Config'

	// _Resources Folder
	//
//	StringCopy(szRegResourcesFolder, szRegRootFolder);						// '<Root>'
//	StringAppendSlash(szRegResourcesFolder);								// '<Root>/'
//	StringCat(szRegResourcesFolder, SZ_RESOURCE_FOLDER);					// '<Root>/_Resources'

	// _Output Folder
	//
//	StringCopy(szRegOutputFolder, szRegRootFolder);							// '<Root>'
//	StringAppendSlash(szRegOutputFolder);									// '<Root>/'
//	StringCat(szRegOutputFolder, SZ_OUTPUT_FOLDER);							// '<Root>/~Output'

	// Create Kernel
	//
	App_Create();

	// Config Device Specifics / Shell
	//
	App_Install(App_GetConfigSpec());

	// Create a Shell Port SOK[0] (No Config File)
	//
	StringCopy(szLogicalName, "SOK1:");
	pPort = PORT_CreateSOK(szLogicalName, SOK_CreateSOK());					// Create SOK on Demand
	if (pPort)
		SOK_Configure(pPort->pSOK, szLogicalName, SOK_FLAG_UDP, 64, "127.0.0.1", 2000, NULL, 0);
	else
		LogPrintf(LOG_WARN, "Failed to Create Shell Port (SOK1:)");

	// Create a SOK Port (SOK[1])
	//
	StringCopy(szLogicalName, "SOK2:");
	pPort = PORT_CreateSOK(szLogicalName, SOK_CreateSOK());					// Create SOK on Demand

	// Create a COM Port using first Available Port
	//
	StringCopy(szLogicalName, "COM1:");
//	if (UART_GetAvailablePort(szPhysicalName, 0))							// Find an unused Port FIXME
//		pPort = PORT_CreateCOM(szLogicalName, szPhysicalName, UART_Create());
	
	// Create Session
	//
	g_pSession = new CSession();

	// Load from Registry
	//
	Reg_Load();

	// --- Modules Exist ---------------------------------------------------------

	// Instance Modules
	//
	App_Instance();

	// --- Modules and Data now Live ---------------------------------------------

	// Display PNGs (hBMs)
	//
	CResource::ClassInit();

	// We can now have Log Files (we have an output folder)
	//
	LogRoll(FALSE);

	// Load NV Variables
	//
	DATA_Load();

	// --- NV Data and Log now Live ----------------------------------------------

	// Init App
	//
	App_Init();

	// --- Tasks and Handlers now Live -------------------------------------------

	// Enumerate Monitors/Displays (Instance CMonitor)
	//
	CMonitor::ClassInit();

	// Instance UI
	//
	pMonitor = CMonitor::pPrimary;
	pUI = new CUI(pMonitor);
	g_pPanelView = (CPanelView*)pMonitor->AddPanel(new CPanelView(NULL));
	OnSizeChanged(CMonitor::pPrimary);

	// --- GUI now Live ----------------------------------------------------------

	// Start Scheduler
	//
	App_Startup();

	// Open Session
	//
	g_pSession->Open();

	// App is Up and Running
	//
	LogPrintf(LOG_INFO, "--- App Startup Complete ---");

	// Start Rendering
	//
	u64Render_us = Sched_GetTime_us();	// now

	ShowWindow(g_hWnd, nCmdShow);
	UpdateWindow(g_hWnd);

	return TRUE;
}
// InitInstance()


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
	LogPrintf(LOG_INFO, "Project_SignalShutdown");

	u64Render_us = 0;
	Sleep(100);

	App_SignalShutdown();

	Reg_Save(CMonitor::pPrimary);
	
	CMonitor::Shutdown();
	
	LogShutdown();

	// GDI+ Shutdown
	//
	GdiplusShutdown(gdiPlusToken);

	PostQuitMessage(0);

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
	LogPrintf(LOG_INFO, "Project Destroy");

	App_SetFlags(APP_FLAG_SHUTDOWN_COMPLETE, 0);

	Mutex_Shutdown();

	return TRUE;
}
// Project_Destroy()


// ************************************************************************************************
//
//	Function:	Project_Save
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
BOOL Project_Save(char* szXMLSpec)
{
	CXML* pXML = new CXML();
	
	if (pXML->OpenFileWrite(szXMLSpec) == FALSE)
	{
		LogPrintf(LOG_FAIL, "Failed to open Project (%s) for save.", szXMLSpec);
		return FALSE;
	}

/*
	// <Sim>
	//
	pXML->WriteOpenTag("Sim");

	// Header
	//
	pXML->WriteTag("Version", "0x%04X", PROJECT_VERSION_LATEST);

	// FIXME	
	
	// </Sim>
	//
	pXML->WriteCloseTag();
	pXML->Close();
*/

	return TRUE;
}
// Project_Save()


// ************************************************************************************************
//
//	Function:	Project_Load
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
BOOL Project_Load(char* szXMLSpec)
{
	BOOL bHandled = FALSE;

	UNUSED(szXMLSpec);

	return bHandled;
}
// Project_Load()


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
	BOOL bHandled = FALSE;

	ASSERT(pMonitor);

	g_ptMouse = _ptMouseMonitor;
	g_ptMouseDown = _ptMouseMonitor;
	g_bLMouseDown = TRUE;
	g_bRMouseDown = FALSE;

	if (pMonitor->pZOrder == NULL)
		return FALSE;						// Nothing to do

	// Children
	//
	CPanel*	pPanel = pMonitor->pZOrder;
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

	if (pMonitor->pZOrder == NULL)
		return FALSE;						// Nothing to do

	// Give Capture first Shot
	//
	if (pMonitor->pCtrlCapture && pMonitor->pCtrlCapture->HandleMouseLUp(_ptMouseMonitor))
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


	if (pMonitor->pZOrder == NULL)
		return FALSE;						// Nothing to do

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

	if (pMonitor->pZOrder == NULL)
		return FALSE;						// Nothing to do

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

	if (pMonitor->pZOrder == NULL)
		return FALSE;						// Nothing to do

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

	if (pMonitor->pZOrder == NULL)
		return FALSE;						// Nothing to do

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
BOOL HandleKeyDown(CMonitor* pMonitor, WPARAM wParam, LPARAM lParam)
{
	BOOL				bHandled = FALSE;
	KeyTranslation_t	tsKey;

	ASSERT(pMonitor);

	if (pMonitor->pZOrder == NULL)
		return FALSE;						// Nothing to do

	if (TranslateKeyDown(&tsKey, wParam, lParam) == FALSE)
		return FALSE;

	if (tsKey.bExtendedKey)
		tsKey.wScanCode = MAKEWORD(tsKey.wScanCode, 0xE0);
	
	// Modifiers
	//
	switch (tsKey.vkCode)
	{
		case VK_SHIFT:			// converts to VK_LSHIFT or VK_RSHIFT
		case VK_CONTROL:		// converts to VK_LCONTROL or VK_RCONTROL
		case VK_MENU:			// converts to VK_LMENU or VK_RMENU
			tsKey.vkCode = LOWORD(MapVirtualKeyW(tsKey.wScanCode, MAPVK_VSC_TO_VK_EX));
			break;
	}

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
		
	// Global Keys
	//
	if (!bHandled)
	{
		switch (tsKey.vkCode)
		{
			case VK_ESCAPE:
				bHandled = TRUE;
				break;

			case VK_RETURN:
				bHandled = TRUE;
				break;

			case VK_F5:
				// FIXME
				break;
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
BOOL HandleChar(CMonitor* pMonitor, WPARAM wParam, LPARAM lParam)
{
	BOOL				bHandled = FALSE;
	KeyTranslation_t	tsKey;

	ASSERT(pMonitor);

	if (pMonitor->pZOrder == NULL)
		return FALSE;						// Nothing to do

	if (TranslateKeyDown(&tsKey, wParam, lParam) == FALSE)
		return FALSE;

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

	// --- Accelerators ------------------------------

	// Backspace?
	//
	if (!bHandled && (tsKey.vkCode == 9))
	{
		// FIXME
		bHandled = TRUE;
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

	g_ptMouse = { -1, -1 };
	g_ptMouseDown = { -1, -1 };

	if (pMonitor->pZOrder == NULL)
		return FALSE;						// Nothing to do

	// Hover / Potential Hover
	//
	pMonitor->pCtrlNewHover = NULL;
	pMonitor->pCtrlHover = NULL;

	// Children
	//
	CPanel* pPanel = pMonitor->pZOrder;
	while (pPanel)
	{
		pPanel->HandleMouseLeave();
		pPanel = (CPanel*)pPanel->pNext;
	}

	g_pPanelView->OnMouseLeave();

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

	// do something and set bHandled = TRUE;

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
	int32_t		W;
	int32_t		H;

	ASSERT(pMonitor);

	u64Render_us = Sched_GetTime_us() + 50;			// Delay Rendering while Sizing

	//TRACE("%s::OnSizeChanged(%dx%d)\n", pMonitor->szMonitorName, w, h);

	/*
	w = GetSystemMetrics(SM_CXBORDER);			// 1
	w = GetSystemMetrics(SM_CXSIZEFRAME);		// 4
	w = GetSystemMetrics(SM_CYBORDER);			// 1
	w = GetSystemMetrics(SM_CYSIZEFRAME);		// 4
	w = GetSystemMetrics(SM_CYCAPTION);			// 31
	w = GetSystemMetrics(SM_CYMENU);			// 27
	*/	

	// Set Monitor Bounds
	//	
	GetClientRect(g_hWnd, &rect);
	W = WIDTH(rect);
	H = HEIGHT(rect);
	rect.left = GetSystemMetrics(SM_CXBORDER) + GetSystemMetrics(SM_CXSIZEFRAME) + 4;
	rect.top = GetSystemMetrics(SM_CYBORDER) + GetSystemMetrics(SM_CYSIZEFRAME) + GetSystemMetrics(SM_CYCAPTION) /* + GetSystemMetrics(SM_CYMENU) */ + 4;
	rect.right = rect.left + W;
	rect.bottom = rect.top + H;
	pMonitor->SetBounds(&rect);
	pMonitor->Prep();


	// **********************************************************************
	// ***                           Primary                              ***
	// **********************************************************************

	// View
	//
	if (g_pPanelView)
	{
		rect.left = 0;
		rect.top = 0;
		rect.right = rect.left + W;
		rect.bottom = rect.top + H;
		g_pPanelView->SetBounds(&rect);
	}
	
	return TRUE;
}
// OnSizeChanged()


// ************************************************************************************************
//
//	Function:	WndProcMain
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
LRESULT CALLBACK WndProcMain(HWND hWnd, UINT message, WPARAM wParam, LPARAM lParam)
{
	int				wmId;
	int				wmEvent;
	CMonitor*		pMonitor;
	PAINTSTRUCT		ps;
	HDC				hDC;
	LPMINMAXINFO	pMinMaxInfo;

	// LPARAM Pointer to pMonitor
	//
	pMonitor = (CMonitor*)GetWindowLongPtrA(hWnd, GWLP_USERDATA);
			
	switch (message)
	{
		// WM_COMMAND
		//
		case WM_COMMAND:
			wmId    = LOWORD(wParam);
			wmEvent = HIWORD(wParam);
			switch (wmId)
			{
				case IDM_ABOUT:
					DialogBox(g_hInst, MAKEINTRESOURCE(IDD_ABOUTBOX), hWnd, WndProcAbout);
					break;

				case IDM_EXIT:
					DestroyWindow(hWnd);
					break;

				default:
					return DefWindowProc(hWnd, message, wParam, lParam);
					break;
			}
			break;

		case MM_JOY1BUTTONDOWN:
			TRACE(",");
			break;

		case MM_JOY1MOVE:
			TRACE(",");
			break;

		// WM_ERASEBKGND
		//
		case WM_ERASEBKGND:
			// Do NOT Erase - Render() Handles in CMonitor
			break;

		// WM_DESTROY
		//
		case WM_DESTROY:
			Project_SignalShutdown();
			break;

		// WM_PAINT
		//
		case WM_PAINT:
			hDC = BeginPaint(hWnd, &ps);
			// TODO: Add any drawing code here...
			EndPaint(hWnd, &ps);
			break;

		// WM_GETMINMAXINFO
		//
		case WM_GETMINMAXINFO:
			pMinMaxInfo = (LPMINMAXINFO)lParam;
			pMinMaxInfo->ptMinTrackSize.x = 640;
			pMinMaxInfo->ptMinTrackSize.y = 480;
			return TRUE;

		// Messages handled inline with Render Thread
		//
		case WM_SIZE:
		case WM_LBUTTONDOWN:
		case WM_LBUTTONUP:
		case WM_LBUTTONDBLCLK:
		case WM_RBUTTONDOWN:
		case WM_RBUTTONUP:
		case WM_MOUSEMOVE:
		case WM_MOUSEWHEEL:
		case WM_KEYDOWN:
		case WM_MOUSELEAVE:
		case WM_KEYUP:
		case WM_KILLFOCUS:
			if (CMonitor::pPrimary)
			{
				CMonitor::pPrimary->PushThreadMessage(message, wParam, lParam);
				return TRUE;
			}
			// DefWindowProc()
			break;

		default:
			return DefWindowProc(hWnd, message, wParam, lParam);
	}

	return 0;
}
// WndProcMain()


// ************************************************************************************************
//
//	Function:	PrimaryThreadProcess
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
uint32_t PrimaryThreadProcess(void* vpThread)
{
	Thread_t*		pThread;
	CMonitor*		pMonitor;
	MonitorMsg_t	msg;
	HWND			hWnd;
	WPARAM			wParam;
	LPARAM			lParam;
	uint32_t		message;
	POINT			pt = { 0 };
	int16_t			s16Delta;
	uint64_t		u64Start_us;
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
		LogPrintf(LOG_FAIL, "PrimaryThreadProcess::pMonitor == NULL");
		return Thread_Exit(pThread, THREAD_EXIT_ERROR);
	}

	hWnd = pMonitor->hWnd;
	
	// Initialize COM (for this Thread)
	//
	if (CoInitialize(NULL) == S_FALSE)
	{
		LogPrintf(LOG_FAIL, "PrimaryThreadProcess::CoInitialize()::Failed.");
		return Thread_Exit(pThread, THREAD_EXIT_ERROR);
	}

	// Initialize GDI+ (Per Thread)
	//
	gdiPlusStatus = GdiplusStartup(&gdiPlusToken, &gdiPlusStartupInput, &gdiPlusStartupOutput);
	if (gdiPlusStatus == Ok)
		LogPrintf(LOG_INFO, "GDI+ v%d (ThreadProcess)", gdiPlusStartupInput.GdiplusVersion);
	else
		LogPrintf(LOG_FAIL, "GdiplusStartup()::Failed", cGdiplusStatus[gdiPlusStatus]);

	Thread_SetRunning(pThread, TRUE);

	while (THREAD_ENABLED(pThread))
	{
		// Start of Rendering + Processing
		//
		u64Start_us = Sched_GetTime_us();

		// Process Events
		//
//		if (PopEvent(&event))
//			ProcessEvent(event);

		// Render
		//
		if (pMonitor && u64Render_us /*&& (u64Start_us > u64Render_us)*/ && (IsIconic(g_hWnd) == FALSE))
		{
			pMonitor->Render();								// Render each Panel onto Monitor Surface (Composite)
		}

		// WM_XXX Processing
		//
		while (pMonitor->GetThreadMessage(&msg))
		{
			wParam = msg.wParam;
			lParam = msg.lParam;
			message = msg.u32Msg;

			switch (message)
			{
				// WM_APP_SHUTDOWN
				//
				case WM_APP_SHUTDOWN:
					TRACE("WM_APP_SHUTDOWN\n");
					break;

				// WM_SOK_EVENT
				//
				case WM_SOK_EVENT:
					switch ((uint32_t)wParam)
					{
						case SOK_EVENT_LOCAL_BOUND:
							break;

						case SOK_EVENT_REMOTE_BOUND:
							break;

						case SOK_EVENT_INIT:
							break;

						case SOK_EVENT_OPEN:
							break;

						case SOK_EVENT_CLOSED:
							break;
					}
					break;

				// WM_SIZE
				//
				case WM_SIZE:
					switch (wParam)
					{
						case SIZE_MAXHIDE:			// Message is sent to all pop-up windows when some other window is maximized.
							TRACE("SIZE_MAXHIDE\n");
							break;

						case SIZE_MAXIMIZED:		// The window has been maximized.
							TRACE("SIZE_MAXIMIZED\n");
							OnMaximized(pMonitor);
							break;

						case SIZE_MAXSHOW:			// Message is sent to all pop-up windows when some other window has been restored to its former size.
							TRACE("SIZE_MAXSHOW\n");
							break;

						case SIZE_MINIMIZED:		// The window has been minimized.
							TRACE("SIZE_MINIMIZED\n");
							OnMinimized(pMonitor);
							break;

						case SIZE_RESTORED:			// The window has been resized, but neither the SIZE_MINIMIZED nor SIZE_MAXIMIZED value applies
							//TRACE("SIZE_RESTORED\n");
							OnSizeChanged(pMonitor);
							break;

						default:
							TRACE("WM_SIZE::default\n");
							break;
					}
					break;

				// WM_KEYDOWN
				//
				case WM_KEYDOWN:
					HandleKeyDown(pMonitor, msg.wParam, msg.lParam);
					break;

				// WM_KEYUP
				//
				case WM_KEYUP:
					break;

				// WM_CHAR
				//
				case WM_CHAR:
					HandleChar(pMonitor, msg.wParam, msg.lParam);
					break;

				// WM_LBUTTONDOWN
				//
				case WM_LBUTTONDOWN:
					pt.x = GET_X_LPARAM(lParam);
					pt.y = GET_Y_LPARAM(lParam);
					HandleMouseLDown(pMonitor, pt);
					break;

				// WM_LBUTTONUP
				//
				case WM_LBUTTONUP:
					pt.x = GET_X_LPARAM(lParam);
					pt.y = GET_Y_LPARAM(lParam);
					HandleMouseLUp(pMonitor, pt);
					break;

				// WM_LBUTTONDBLCLK
				//
				case WM_LBUTTONDBLCLK:
					pt.x = GET_X_LPARAM(lParam);
					pt.y = GET_Y_LPARAM(lParam);
					HandleLDoubleClick(pMonitor, pt);
					break;

				// WM_RBUTTONDOWN
				//
				case WM_RBUTTONDOWN:
					pt.x = GET_X_LPARAM(lParam);
					pt.y = GET_Y_LPARAM(lParam);
					HandleMouseRDown(pMonitor, pt);
					break;

				// WM_RBUTTONUP
				//
				case WM_RBUTTONUP:
					pt.x = GET_X_LPARAM(lParam);
					pt.y = GET_Y_LPARAM(lParam);
					HandleMouseRUp(pMonitor, pt);
					break;

				// WM_MOUSEMOVE
				//
				case WM_MOUSEMOVE:
					pt.x = GET_X_LPARAM(lParam);
					pt.y = GET_Y_LPARAM(lParam);
					HandleMouseMove(pMonitor, pt);
					break;
					
				// WM_MOUSEWHEEL
				//
				case WM_MOUSEWHEEL:
					pt.x = GET_X_LPARAM(lParam);
					pt.y = GET_Y_LPARAM(lParam);
					s16Delta = (short)HIWORD(wParam);
					s16Delta = -s16Delta / 120;
					HandleMouseWheel(pMonitor, pt, s16Delta);
					break;

				// WM_MOUSEHOVER

				// WM_MOUSELEAVE
				//
				case WM_MOUSELEAVE:
					OnMouseLeave(pMonitor);
					break;

				// WM_KILLFOCUS
				//
				case WM_KILLFOCUS:
					#ifndef _DEBUG
					g_pPanelView->Close();
					#endif
					break;

				default:
					LogPrintf(LOG_INFO, "Unknown Process Msg (%d)", msg.u32Msg);
					break;
			}

		} // while (GetProcMessage(

		// Transition to Shutdown
		//
		if (APP_SHUTDOWN())
		{
			LogPrintf(LOG_INFO, "Application Shutdown Requested.");
			App_SetFlags(0, APP_FLAG_ENABLED | APP_FLAG_SHUTDOWN);
		}
		
		// Calculate FPS
		//
		++g_u64RenderFrame;
		u64Now_us = Sched_GetTime_us();
		if (g_u64RenderFrame && (u64Now_us > (u64FrameLastFPS_us + (5ULL * 60ULL * 10000ULL))))		// Average over 3 Seconds
		{
			u64Elapsed_us = u64Now_us - u64FrameLastFPS_us;
			fFrameRate = (float)(g_u64RenderFrame - _u64RenderFrame) / (float)u64Elapsed_us;
			fFrameRate = 1000000.0f * fFrameRate;
			g_fRenderFPS = (g_fRenderFPS + fFrameRate) / 2.0f;
			_u64RenderFrame = g_u64RenderFrame;
			u64FrameLastFPS_us = u64Now_us;
		}
				
		Thread_Sleep(pThread, 10);

	} // while (THREAD_ENABLED

	// Close Thread
	//
	Thread_SetRunning(pThread, FALSE);

	// GDI+ Shutdown
	//
	GdiplusShutdown(gdiPlusToken);

	CoUninitialize();
	
	return Thread_Exit(pThread, 0);
}
// PrimaryThreadProcess()

// Project.cpp

