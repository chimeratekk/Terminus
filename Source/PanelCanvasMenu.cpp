// ************************************************************************************************
//
//	Copyright (C) 2026 - Syntactics
//
//	File:		PanelCanvasMenu.cpp
//
//	Author:		A. Jones
//
//	Date:		30 November, 2026
//
//	Brief:		The Canvas's right-click menus, and what they do
//
//	Notes:		Three menus, by what's under the mouse:
//
//					Data	(a window's TERM / HEX)	- copy as, inspect, find, marks, capture, save, resend
//					Session	(a window's title / strips)	- connect, settings, rename, duplicate, log, columns, skin
//					Canvas	(between windows)		- new / open / recent, layout, skin
//
//				The right-click is on the process Thread: BuildContext() snapshots what's under the
//				mouse into tsCtx and Project_CanvasContextMenu() asks the main Thread for the menu.
//				ShowContextMenu() shows it there (and any file dialog the pick needs), and the pick
//				comes back as a u32PanelCmdEvent to ContextCommand() on the process Thread.
//
// ************************************************************************************************


// *** I N C L U D E S ****************************************************************************

#include "Project.hpp"
#include "PanelCanvas.hpp"
#include "Monitor.hpp"
#include "Session.hpp"
#include "Connection.hpp"
#include "DialogConnections.hpp"
#include "Import.hpp"
#include "Checksum.hpp"
#include <commdlg.h>
#include <stdarg.h>


// *** L O C A L S ********************************************************************************

static void			WindowName(SessionWin_t* pWin, char* szDest, size_t stDest);	// Title, else Connection, else port
static void			FileSafe(char* szText);											// For a default file name
static uint32_t		ParsePattern(const char* szFind, BOOL bHexView, uint8_t* pu8Dest, uint32_t u32Max);


// ************************************************************************************************
//
//	Function:	HandleMouseRDown / HandleMouseRUp
//
//	Usage:		Right-click: the window under the mouse comes to the front; on release, its menu
//
// ************************************************************************************************
//
BOOL CPanelCanvas::HandleMouseRDown(POINT ptMonitor)
{
	POINT	pt;
	int32_t	n;

	CCtrl::HandleMouseRDown(ptMonitor);
	pt = MonitorToCtrl(ptMonitor);
	if (!IsVisible() || (pt.x < 0) || (pt.y < 0) || (pt.x >= WIDTH(rSurface)) || (pt.y >= HEIGHT(rSurface)))
		return FALSE;
	if (g_pDialogConnections && g_pDialogConnections->IsVisible())
		return FALSE;

	n = WindowAt(pt);
	if (n >= 0)
		BringToFront(n);
	return TRUE;
}

BOOL CPanelCanvas::HandleMouseRUp(POINT ptMonitor)
{
	POINT pt;

	CCtrl::HandleMouseRUp(ptMonitor);
	pt = MonitorToCtrl(ptMonitor);
	if (!IsVisible() || (pt.x < 0) || (pt.y < 0) || (pt.x >= WIDTH(rSurface)) || (pt.y >= HEIGHT(rSurface)))
		return FALSE;
	if (g_pDialogConnections && g_pDialogConnections->IsVisible())
		return FALSE;

	BuildContext(pt);
	return Project_CanvasContextMenu();
}
// HandleMouseRDown() / HandleMouseRUp()


// ************************************************************************************************
//
//	Function:	BuildContext
//
//	Usage:		What the menu needs to know about what's under pt (Ctrl co-ordinates), in tsCtx
//
// ************************************************************************************************
//
void CPanelCanvas::BuildContext(POINT pt)
{
	SessionWin_t*	pWin;
	CPort*			pPort;
	int32_t			n;
	int32_t			s32Conns;

	ZeroMemory(&tsCtx, sizeof(tsCtx));
	tsCtx.u8Area = CTX_AREA_CANVAS;
	tsCtx.s32Skin = s32Skin;

	for (n = 0; n < (int32_t)u8Wins; ++n)
		tsCtx.bAnyMin |= tsWin[n].bMin;

	s32Conns = MIN(CConnection::Count(), (int32_t)CTX_CONNECTIONS_MAX);
	for (n = 0; n < s32Conns; ++n)
	{
		CConnection* pC = CConnection::At(n);
		if (pC)
			strncpy_s(tsCtx.szConns[tsCtx.u8Conns++], sizeof(tsCtx.szConns[0]), pC->szName, _TRUNCATE);
	}

	n = WindowAt(pt);
	if (n < 0)
		return;

	pWin = &tsWin[n];
	pPort = pWin->pSession ? pWin->pSession->pPort : NULL;
	tsCtx.u8Area = CTX_AREA_SESSION;
	tsCtx.u16Win = pWin->u16Number;
	if (!pWin->bMin && UI_PtInRect(DataRect(pWin), pt))
	{
		tsCtx.u8Area = CTX_AREA_DATA;
		tsCtx.bHit = HitByte(pWin, pt, &tsCtx.u64At);
	}

	tsCtx.bSel = pWin->bSel;
	tsCtx.u8View = pWin->u8View;
	tsCtx.bInspect = pWin->bInspect;
	tsCtx.bBigEndian = pWin->bBigEndian;
	tsCtx.bFind = (pWin->szFind[0] != 0);
	tsCtx.u8Marks = pWin->u8Marks;
	memcpy(tsCtx.u64Marks, pWin->u64Marks, sizeof(tsCtx.u64Marks));
	tsCtx.bHold = pWin->bHold;
	tsCtx.bTimes = !pWin->bNoTimes;
	tsCtx.bMin = pWin->bMin;
	tsCtx.bMax = pWin->bMax;
	tsCtx.s8CkPick = pWin->s8CkPick;
	if (pPort)
	{
		tsCtx.bPaused = pPort->bPaused;
		tsCtx.bOpen = (pPort->u32Flags & PORT_FLAG_OPEN) ? TRUE : FALSE;
		tsCtx.bLogging = (pPort->pLog != NULL);
		tsCtx.bCaptureTx = pPort->bCaptureTx;
	}
	WindowName(pWin, tsCtx.szName, sizeof(tsCtx.szName));
}
// BuildContext()


// ************************************************************************************************
//
//	Function:	ShowContextMenu
//
//	Usage:		Main Thread - the menu for tsCtx at the mouse; a pick that needs a file gets its
//				dialog here too
//
//	Params:		hWnd		- Owner
//				ppszPath	- The file picked (StringMalloc, freed on the process Thread), else NULL
//
//	Returns:	The IDM_CTX_xxx picked, 0 for none (or a file dialog cancelled)
//
// ************************************************************************************************
//
#define CTX_EN(b)			(MF_STRING | ((b) ? MF_ENABLED : MF_GRAYED))
#define CTX_CHK(b)			((b) ? MF_CHECKED : MF_UNCHECKED)

UINT CPanelCanvas::ShowContextMenu(HWND hWnd, char** ppszPath)
{
	static const char*	szSkins[] = { "Teal", "Blue", "Ice", "Mint" };
	CanvasContext_t		tsC = tsCtx;												// It's the process Thread's - work on a copy
	HMENU				hMenu = CreatePopupMenu();
	HMENU				hSub;
	POINT				pt;
	UINT				u32Cmd;
	char				szItem[128];
	int32_t				n;

	*ppszPath = NULL;
	if (hMenu == NULL)
		return 0;

	switch (tsC.u8Area)
	{
		// TERM / HEX data
		//
		case CTX_AREA_DATA:
			AppendMenuA(hMenu, CTX_EN(tsC.bSel), IDM_CTX_COPY_TEXT, "Copy as Text\tCtrl+C");
			AppendMenuA(hMenu, CTX_EN(tsC.bSel), IDM_CTX_COPY_HEX, "Copy as Hex");
			AppendMenuA(hMenu, CTX_EN(tsC.bSel), IDM_CTX_COPY_C, "Copy as C Array");
			AppendMenuA(hMenu, CTX_EN(tsC.bSel), IDM_CTX_COPY_BASE64, "Copy as Base64");
			AppendMenuA(hMenu, MF_STRING, IDM_CTX_SELECT_ALL, "Select All\tCtrl+A");
			AppendMenuA(hMenu, MF_SEPARATOR, 0, NULL);
			AppendMenuA(hMenu, CTX_EN(tsC.bSel), IDM_CTX_BREAKOUT, "Promote");								// The selection becomes a Session of its own
			AppendMenuA(hMenu, MF_SEPARATOR, 0, NULL);
			AppendMenuA(hMenu, MF_STRING | CTX_CHK(tsC.bBigEndian), IDM_CTX_BIG_ENDIAN, "Big Endian First");		// The inspector shows whenever something's selected

			// Checksum > (the pick shows in the inspector, for whatever's selected)
			//
			hSub = CreatePopupMenu();
			AppendMenuA(hSub, CTX_EN(tsC.bSel), IDM_CTX_CHECKSUM_ALL, "Copy All Checksums");
			AppendMenuA(hSub, CTX_EN(tsC.bSel && tsC.s8CkPick), IDM_CTX_CHECKSUM_COPY, "Copy Result");
			AppendMenuA(hSub, MF_STRING | CTX_CHK(tsC.s8CkPick == 0), IDM_CTX_CHECKSUM_OFF, "Off");
			for (n = 0; (n < s32Checksums) && (n < 0x40); ++n)
			{
				if ((n == 0) || (tsChecksums[n].u8Group != tsChecksums[n - 1].u8Group))
					AppendMenuA(hSub, MF_SEPARATOR, 0, NULL);
				AppendMenuA(hSub, MF_STRING | CTX_CHK(tsC.s8CkPick == n + 1), IDM_CTX_CHECKSUM + n, tsChecksums[n].szName);
			}
			AppendMenuA(hMenu, MF_POPUP, (UINT_PTR)hSub, "Checksum");
			AppendMenuA(hMenu, MF_SEPARATOR, 0, NULL);
			AppendMenuA(hMenu, MF_STRING, IDM_CTX_FIND, "Find...\tCtrl+F");
			AppendMenuA(hMenu, CTX_EN(tsC.bFind), IDM_CTX_FIND_NEXT, "Find Next\tF3");
			AppendMenuA(hMenu, MF_SEPARATOR, 0, NULL);
			AppendMenuA(hMenu, CTX_EN(tsC.bHit || tsC.bSel), IDM_CTX_MARK, "Mark This Offset");
			hSub = CreatePopupMenu();
			for (n = 0; n < (int32_t)tsC.u8Marks; ++n)
			{
				sprintf_s(szItem, sizeof(szItem), "Mark %d\t@ %08llX", (int)n + 1, (unsigned long long)tsC.u64Marks[n]);
				AppendMenuA(hSub, MF_STRING, IDM_CTX_MARK_JUMP + n, szItem);
			}
			AppendMenuA(hMenu, MF_POPUP | (tsC.u8Marks ? MF_ENABLED : MF_GRAYED), (UINT_PTR)hSub, "Jump to Mark");
			AppendMenuA(hMenu, CTX_EN(tsC.u8Marks), IDM_CTX_MARKS_CLEAR, "Clear Marks");
			AppendMenuA(hMenu, MF_SEPARATOR, 0, NULL);
			AppendMenuA(hMenu, MF_STRING | CTX_CHK(tsC.bHold), IDM_CTX_HOLD, "Hold Scroll");
			AppendMenuA(hMenu, MF_STRING | CTX_CHK(tsC.bPaused), IDM_CTX_PAUSE, "Pause Capture");
			AppendMenuA(hMenu, MF_STRING, IDM_CTX_CLEAR, "Clear Capture");
			AppendMenuA(hMenu, MF_SEPARATOR, 0, NULL);
			AppendMenuA(hMenu, CTX_EN(tsC.bSel), IDM_CTX_SAVE_SEL, "Save Selection...");
			AppendMenuA(hMenu, MF_STRING, IDM_CTX_SAVE_CAPTURE, "Save Capture...");
			AppendMenuA(hMenu, MF_STRING, IDM_CTX_OPEN_DATA, "Open Data File...");
			AppendMenuA(hMenu, MF_SEPARATOR, 0, NULL);
			AppendMenuA(hMenu, MF_STRING | CTX_CHK(tsC.u8View == SESSION_VIEW_TERM), IDM_CTX_VIEW_TERM, "TERM View");
			AppendMenuA(hMenu, MF_STRING | CTX_CHK(tsC.u8View == SESSION_VIEW_HEX), IDM_CTX_VIEW_HEX, "HEX View");
			AppendMenuA(hMenu, MF_SEPARATOR, 0, NULL);
			AppendMenuA(hMenu, CTX_EN(tsC.bSel && tsC.bOpen), IDM_CTX_RESEND, "Resend Selection");
			break;

		// The window itself
		//
		case CTX_AREA_SESSION:
			AppendMenuA(hMenu, MF_STRING, IDM_CTX_CONNECT, tsC.bOpen ? "Disconnect" : "Connect");
			AppendMenuA(hMenu, MF_STRING, IDM_CTX_RECONNECT, "Reconnect");
			AppendMenuA(hMenu, MF_STRING, IDM_CTX_SETTINGS, "Connection Settings...");
			AppendMenuA(hMenu, MF_SEPARATOR, 0, NULL);
			AppendMenuA(hMenu, MF_STRING, IDM_CTX_RENAME, "Rename Session...");
			AppendMenuA(hMenu, MF_STRING, IDM_CTX_DUPLICATE, "Duplicate Session (new window)");
			AppendMenuA(hMenu, MF_SEPARATOR, 0, NULL);
			AppendMenuA(hMenu, MF_STRING | CTX_CHK(tsC.bLogging), IDM_CTX_LOG, tsC.bLogging ? "Logging to File (stop)" : "Log to File...");
			AppendMenuA(hMenu, MF_STRING | CTX_CHK(tsC.bTimes), IDM_CTX_TIMES, "Show Timestamps");
			AppendMenuA(hMenu, MF_STRING | CTX_CHK(tsC.bCaptureTx), IDM_CTX_CAPTURE_TX, "Show RX / TX (capture what's sent)");
			AppendMenuA(hMenu, MF_SEPARATOR, 0, NULL);
			hSub = CreatePopupMenu();
			for (n = 0; n < (int32_t)CANVAS_SKINS; ++n)
				AppendMenuA(hSub, MF_STRING | CTX_CHK(n == tsC.s32Skin), IDM_CTX_SKIN + n, (n < 4) ? szSkins[n] : tsCanvasSkins[n].szName);
			AppendMenuA(hMenu, MF_POPUP, (UINT_PTR)hSub, "Skin");
			AppendMenuA(hMenu, MF_STRING, IDM_CTX_MINIMIZE, tsC.bMin ? "Restore" : "Minimize");
			AppendMenuA(hMenu, CTX_EN(!tsC.bMin), IDM_CTX_MAXIMIZE, tsC.bMax ? "Restore Size" : "Maximize");
			AppendMenuA(hMenu, MF_STRING, IDM_CTX_CLOSE, "Close Session");
			break;

		// Between windows
		//
		default:
			AppendMenuA(hMenu, MF_STRING, IDM_CTX_NEW_SESSION, "New Session...");
			AppendMenuA(hMenu, MF_STRING, IDM_CTX_OPEN_DATA, "Open Data File...");
			AppendMenuA(hMenu, MF_STRING, IDM_CTX_OPEN_FILE, "Open .terminus...");
			hSub = CreatePopupMenu();
			for (n = 0; n < (int32_t)tsC.u8Conns; ++n)
				AppendMenuA(hSub, MF_STRING, IDM_CTX_RECENT + n, tsC.szConns[n]);
			AppendMenuA(hMenu, MF_POPUP | (tsC.u8Conns ? MF_ENABLED : MF_GRAYED), (UINT_PTR)hSub, "Recent Connections");
			AppendMenuA(hMenu, MF_SEPARATOR, 0, NULL);
			AppendMenuA(hMenu, MF_STRING, IDM_CTX_CASCADE, "Cascade\tCtrl+Shift+C");
			AppendMenuA(hMenu, MF_STRING, IDM_CTX_TILE, "Tile\tCtrl+Shift+T");
			AppendMenuA(hMenu, MF_STRING, IDM_CTX_MIN_ALL, "Minimize All");
			AppendMenuA(hMenu, CTX_EN(tsC.bAnyMin), IDM_CTX_RESTORE_ALL, "Restore All");
			AppendMenuA(hMenu, MF_SEPARATOR, 0, NULL);
			hSub = CreatePopupMenu();
			for (n = 0; n < (int32_t)CANVAS_SKINS; ++n)
				AppendMenuA(hSub, MF_STRING | CTX_CHK(n == tsC.s32Skin), IDM_CTX_SKIN + n, (n < 4) ? szSkins[n] : tsCanvasSkins[n].szName);
			AppendMenuA(hMenu, MF_POPUP, (UINT_PTR)hSub, "Skin");
			break;
	}

	GetCursorPos(&pt);
	SetForegroundWindow(hWnd);
	u32Cmd = (UINT)TrackPopupMenu(hMenu, TPM_RETURNCMD | TPM_RIGHTBUTTON | TPM_NONOTIFY, pt.x, pt.y, 0, hWnd, NULL);
	DestroyMenu(hMenu);																// And its sub menus

	// The picks that need a file
	//
	if (u32Cmd)
		u32Cmd = AskFile(hWnd, u32Cmd, tsC.szName, tsC.bLogging, ppszPath);

	return u32Cmd;
}
// ShowContextMenu()

// ************************************************************************************************
//
//	Function:	AskFile / FileMenu
//
//	Usage:		Main Thread - the file dialog a pick needs (Save Selection / Capture, Log to File,
//				Open .terminus, Open Data File); FileMenu() does it for the File menu's items on
//				the front window
//
//	Returns:	The command to run (Open Data File: IDM_CTX_OPEN_DATA + the IMPORT_xxx picked in
//				the dialog's file types), 0 - cancelled; *ppszPath the file (StringMalloc)
//
// ************************************************************************************************
//
UINT CPanelCanvas::AskFile(HWND hWnd, UINT u32Cmd, const char* szWinName, BOOL bLogging, char** ppszPath)
{
	OPENFILENAMEA	ofn;
	BOOL			bOK;
	SYSTEMTIME		st;
	char			szBase[96];
	char			szFile[MAX_PATH];

	*ppszPath = NULL;
	if ((u32Cmd != IDM_CTX_SAVE_SEL) && (u32Cmd != IDM_CTX_SAVE_CAPTURE) && (u32Cmd != IDM_CTX_OPEN_FILE) && (u32Cmd != IDM_CTX_OPEN_DATA) && ((u32Cmd != IDM_CTX_LOG) || bLogging))
		return u32Cmd;																// Needs no file

	GetLocalTime(&st);
	StringCopy(szBase, (szWinName && szWinName[0]) ? szWinName : "Session");
	FileSafe(szBase);
	szFile[0] = 0;
	if (u32Cmd == IDM_CTX_SAVE_SEL)
		sprintf_s(szFile, sizeof(szFile), "%s-selection.bin", szBase);
	else if (u32Cmd == IDM_CTX_SAVE_CAPTURE)
		sprintf_s(szFile, sizeof(szFile), "%s-%04u%02u%02u-%02u%02u%02u.bin", szBase, st.wYear, st.wMonth, st.wDay, st.wHour, st.wMinute, st.wSecond);
	else if (u32Cmd == IDM_CTX_LOG)
		sprintf_s(szFile, sizeof(szFile), "%s-%04u%02u%02u.log", szBase, st.wYear, st.wMonth, st.wDay);

	ZeroMemory(&ofn, sizeof(ofn));
	ofn.lStructSize = sizeof(ofn);
	ofn.hwndOwner = hWnd;
	ofn.lpstrFile = szFile;
	ofn.nMaxFile = sizeof(szFile);
	if (u32Cmd == IDM_CTX_OPEN_FILE)
	{
		ofn.lpstrFilter = "Terminus Files (*.terminus)\0*.terminus\0All Files (*.*)\0*.*\0\0";
		ofn.Flags = OFN_EXPLORER | OFN_ENABLESIZING | OFN_HIDEREADONLY | OFN_FILEMUSTEXIST | OFN_NOCHANGEDIR;
		bOK = GetOpenFileNameA(&ofn);
	}
	else if (u32Cmd == IDM_CTX_OPEN_DATA)											// The file type picked = how it's read (in IMPORT_xxx order)
	{
		ofn.lpstrFilter =	"Any data file - work out the format (*.*)\0*.*\0"
							"Binary - the bytes as they are (*.*)\0*.*\0"
							"Hex text / hex dumps (*.hex;*.txt;*.dump)\0*.hex;*.txt;*.dump;*.*\0"
							"Intel HEX (*.hex;*.ihex;*.ihx)\0*.hex;*.ihex;*.ihx\0"
							"C array (*.c;*.h;*.cpp;*.hpp)\0*.c;*.h;*.cpp;*.hpp\0"
							"CSV - a byte a field (*.csv)\0*.csv;*.txt\0"
							"Base64 (*.b64;*.txt)\0*.b64;*.base64;*.txt\0\0";
		ofn.nFilterIndex = 1;
		ofn.Flags = OFN_EXPLORER | OFN_ENABLESIZING | OFN_HIDEREADONLY | OFN_FILEMUSTEXIST | OFN_NOCHANGEDIR;
		bOK = GetOpenFileNameA(&ofn);
		if (bOK)
			u32Cmd = IDM_CTX_OPEN_DATA + (UINT)LIMIT((int)ofn.nFilterIndex - 1, 0, IMPORT_FORMATS - 1);
	}
	else
	{
		ofn.lpstrFilter = (u32Cmd == IDM_CTX_LOG) ? "Log Files (*.log)\0*.log\0All Files (*.*)\0*.*\0\0" : "Binary (*.bin)\0*.bin\0All Files (*.*)\0*.*\0\0";
		ofn.lpstrDefExt = (u32Cmd == IDM_CTX_LOG) ? "log" : "bin";
		ofn.Flags = OFN_EXPLORER | OFN_ENABLESIZING | OFN_HIDEREADONLY | OFN_NOCHANGEDIR | ((u32Cmd == IDM_CTX_LOG) ? 0 : OFN_OVERWRITEPROMPT);
		bOK = GetSaveFileNameA(&ofn);
	}
	if (!bOK)
		return 0;
	*ppszPath = StringMalloc(szFile);
	return u32Cmd;
}

UINT CPanelCanvas::FileMenu(HWND hWnd, UINT u32Item, char** ppszPath)
{
	char szFront[96] = "";

	*ppszPath = NULL;
	if (u8Wins)																		// The front window names the file (read from the main Thread - just a name)
		WindowName(&tsWin[u8Wins - 1], szFront, sizeof(szFront));
	return AskFile(hWnd, u32Item, szFront, FALSE, ppszPath);
}


// ************************************************************************************************
//
//	Function:	FrontCommand
//
//	Usage:		Process Thread - a File menu command, on the front window
//
// ************************************************************************************************
//
void CPanelCanvas::FrontCommand(uint32_t u32Cmd, const char* szPath)
{
	SessionWin_t* pWin = u8Wins ? &tsWin[u8Wins - 1] : NULL;

	if ((pWin == NULL) && ((u32Cmd == IDM_CTX_SAVE_SEL) || (u32Cmd == IDM_CTX_SAVE_CAPTURE)))
	{
		LogPrintf(LOG_WARN, "Canvas: nothing to save - no Sessions");
		return;
	}
	if (pWin && (u32Cmd == IDM_CTX_SAVE_SEL) && !pWin->bSel)
	{
		Note(pWin, "SELECT SOME BYTES TO SAVE");
		return;
	}
	ZeroMemory(&tsCtx, sizeof(tsCtx));													// Nothing under a mouse
	DoCommand(pWin, u32Cmd, szPath);
}


// ************************************************************************************************
//
//	Function:	OpenDataFile
//
//	Usage:		Open Data File - the file read (Import.cpp) into a snapshot port, as a Session of
//				its own in a new window (HEX unless it's text)
//
// ************************************************************************************************
//
SessionWin_t* CPanelCanvas::OpenDataFile(const char* szSpec, uint8_t u8Format)
{
	const char*		pName = strrchr(szSpec, '\\');
	char			szProblem[96];
	char			szDescribe[MAX_NAME];
	uint8_t			u8Used = u8Format;
	uint64_t		u64Bytes;
	CPort*			pPort;
	CSession*		pSession;
	SessionWin_t*	pNew;

	pName = pName ? pName + 1 : szSpec;
	if (u8Wins >= CANVAS_WIN_MAX)
	{
		LogPrintf(LOG_WARN, "Canvas: can't open '%s' - the Canvas is full", szSpec);
		return NULL;
	}

	sprintf_s(szDescribe, sizeof(szDescribe), "FILE %s", pName);
	pPort = CPort::CreateSnapshotPort(szDescribe);
	u64Bytes = Import_File(szSpec, u8Format, pPort, &u8Used, szProblem, sizeof(szProblem));

	pSession = new CSession();
	pSession->pPort = pPort;
	pNew = AddWindow(pSession, SESSION_VIEW_HEX);
	if (pNew == NULL)
	{
		CloseSession(pSession);
		return NULL;
	}
	strncpy_s(pNew->szTitle, sizeof(pNew->szTitle), pName, _TRUNCATE);
	sprintf_s(szDescribe, sizeof(szDescribe), "%s FILE %s", Import_FormatName(u8Used), pName);
	strncpy_s(pPort->szPhysicalName, sizeof(pPort->szPhysicalName), szDescribe, _TRUNCATE);

	// TERM for text that came in as it is, HEX for the rest
	//
	if ((u8Used == IMPORT_BINARY) && u64Bytes)
	{
		uint32_t	u32Len = Fetch(pNew, 0, (uint32_t)MIN(u64Bytes, (uint64_t)4096));
		uint32_t	u32Odd = 0;

		for (uint32_t i = 0; i < u32Len; ++i)
			if (((pu8Scratch[i] < 32) && !strchr("\r\n\t", pu8Scratch[i])) || (pu8Scratch[i] > 126))
				++u32Odd;
		if (u32Len && (u32Odd * 50 <= u32Len))
			pNew->u8View = SESSION_VIEW_TERM;
	}

	pNew->bFollow = FALSE;																// From the top
	pNew->s64Top = 0;
	bTiled = FALSE;
	if (u64Bytes)
		Note(pNew, szProblem[0] ? "LOADED %llu BYTES AS %s - %s" : "LOADED %llu BYTES AS %s%s", (unsigned long long)u64Bytes, Import_FormatName(u8Used), szProblem);
	else
		Note(pNew, "NOTHING LOADED - %s", szProblem);
	LogPrintf(LOG_INFO, "Canvas: opened '%s' as %s - %llu bytes%s%s", szSpec, Import_FormatName(u8Used), (unsigned long long)u64Bytes, szProblem[0] ? ", " : "", szProblem);
	return pNew;
}
// OpenDataFile()

// ************************************************************************************************
//
//	Function:	SelChecksum
//
//	Usage:		A checksum (tsChecksums[s32Alg]) over the whole selection, a scratch-full at a time;
//				the inspector's pick is kept, so it's worked out again only when the selection moves
//
// ************************************************************************************************
//
BOOL CPanelCanvas::SelChecksum(SessionWin_t* pWin, int32_t s32Alg, uint64_t* pu64Value)
{
	ChecksumRun_t	tsRun;
	uint64_t		u64Lo;
	uint64_t		u64Hi;
	uint64_t		u64At;
	uint32_t		u32Got;

	if ((s32Alg < 0) || (s32Alg >= s32Checksums) || !SelRange(pWin, &u64Lo, &u64Hi))
		return FALSE;
	if ((pWin->s8CkFor == s32Alg + 1) && (pWin->u64CkLo == u64Lo) && (pWin->u64CkHi == u64Hi))
	{
		*pu64Value = pWin->u64CkValue;
		return TRUE;
	}

	Checksum_Start(&tsRun, s32Alg);
	for (u64At = u64Lo; u64At <= u64Hi; u64At += u32Got)
	{
		u32Got = Fetch(pWin, u64At, (uint32_t)MIN(u64Hi - u64At + 1, (uint64_t)SCRATCH_SIZE));
		if (u32Got == 0)
			return FALSE;																// Not all there (cleared?)
		Checksum_Add(&tsRun, pu8Scratch, u32Got);
	}
	*pu64Value = Checksum_End(&tsRun);

	if (s32Alg + 1 == pWin->s8CkPick)													// Keep the inspector's
	{
		pWin->s8CkFor = (int8_t)(s32Alg + 1);
		pWin->u64CkLo = u64Lo;
		pWin->u64CkHi = u64Hi;
		pWin->u64CkValue = *pu64Value;
	}
	return TRUE;
}
// SelChecksum()


// ************************************************************************************************
//
//	Function:	ContextCommand
//
//	Usage:		Process Thread - the pick from ShowContextMenu(), on the window it was made on
//
// ************************************************************************************************
//
void CPanelCanvas::ContextCommand(uint32_t u32Cmd, const char* szPath)
{
	SessionWin_t* pWin = NULL;

	if (tsCtx.u8Area != CTX_AREA_CANVAS)
	{
		pWin = WinByNumber(tsCtx.u16Win);
		if (pWin == NULL)																// Closed since
			return;
	}
	DoCommand(pWin, u32Cmd, szPath);
}
// ContextCommand()


// ************************************************************************************************
//
//	Function:	DoCommand
//
//	Usage:		One menu pick (or its key) on a window (NULL - the Canvas)
//
// ************************************************************************************************
//
void CPanelCanvas::DoCommand(SessionWin_t* pWin, uint32_t u32Cmd, const char* szPath)
{
	CPort*		pPort = (pWin && pWin->pSession) ? pWin->pSession->pPort : NULL;
	uint64_t	u64Lo = 0;
	uint64_t	u64Hi = 0;
	BOOL		bSel = pWin ? SelRange(pWin, &u64Lo, &u64Hi) : FALSE;
	int64_t		s64Total;
	int64_t		s64Visible;
	int64_t		s64Top;

	// The Canvas
	//
	if ((u32Cmd >= IDM_CTX_SKIN) && (u32Cmd < IDM_CTX_SKIN + CANVAS_SKINS))
	{
		SetSkin((int32_t)(u32Cmd - IDM_CTX_SKIN));
		return;
	}
	if ((u32Cmd >= IDM_CTX_OPEN_DATA) && (u32Cmd < IDM_CTX_OPEN_DATA + IMPORT_FORMATS))
	{
		if (szPath)
			OpenDataFile(szPath, (uint8_t)(u32Cmd - IDM_CTX_OPEN_DATA));
		return;
	}
	if (pWin && (u32Cmd >= IDM_CTX_CHECKSUM) && (u32Cmd < IDM_CTX_CHECKSUM + (uint32_t)s32Checksums))	// Checksum > an algorithm
	{
		char		szVal[40];
		uint64_t	u64Val;

		pWin->s8CkPick = (int8_t)(u32Cmd - IDM_CTX_CHECKSUM + 1);
		pWin->s8CkFor = 0;																// Work it out again
		if (bSel && SelChecksum(pWin, (int32_t)(u32Cmd - IDM_CTX_CHECKSUM), &u64Val))
			Note(pWin, "%s = %s", tsChecksums[u32Cmd - IDM_CTX_CHECKSUM].szName, Checksum_Format(szVal, sizeof(szVal), (int32_t)(u32Cmd - IDM_CTX_CHECKSUM), u64Val));
		return;
	}
	if (pWin && (u32Cmd == IDM_CTX_CHECKSUM_OFF))
	{
		pWin->s8CkPick = 0;
		return;
	}
	if (pWin && (u32Cmd == IDM_CTX_CHECKSUM_COPY) && bSel && pWin->s8CkPick)
	{
		char		szVal[40];
		uint64_t	u64Val;

		if (SelChecksum(pWin, pWin->s8CkPick - 1, &u64Val))
		{
			Checksum_Format(szVal, sizeof(szVal), pWin->s8CkPick - 1, u64Val);
			SetClipboardText(szVal, strlen(szVal));
			Note(pWin, "COPIED %s %s", tsChecksums[pWin->s8CkPick - 1].szName, szVal);
		}
		return;
	}
	if (pWin && (u32Cmd == IDM_CTX_CHECKSUM_ALL) && bSel)							// Every one, as a table
	{
		size_t		stMax = (size_t)s32Checksums * 64 + 128;
		char*		pszOut = (char*)malloc(stMax);
		size_t		stOut = 0;
		char		szVal[40];
		uint64_t	u64Val;

		if (pszOut == NULL)
			return;
		stOut += sprintf_s(pszOut, stMax, "Checksums of %llu bytes (%08llX-%08llX)\r\n", (unsigned long long)(u64Hi - u64Lo + 1), (unsigned long long)u64Lo, (unsigned long long)u64Hi);
		for (int32_t a = 0; a < s32Checksums; ++a)
			if (SelChecksum(pWin, a, &u64Val))
				stOut += sprintf_s(&pszOut[stOut], stMax - stOut, "%-26s %s\r\n", tsChecksums[a].szName, Checksum_Format(szVal, sizeof(szVal), a, u64Val));
		SetClipboardText(pszOut, stOut);
		free(pszOut);
		Note(pWin, "COPIED %d CHECKSUMS OF %llu BYTES", (int)s32Checksums, (unsigned long long)(u64Hi - u64Lo + 1));
		return;
	}	if ((u32Cmd >= IDM_CTX_RECENT) && (u32Cmd < IDM_CTX_RECENT + CTX_CONNECTIONS_MAX))
	{
		CConnection* pC = CConnection::Find(tsCtx.szConns[u32Cmd - IDM_CTX_RECENT]);
		if (pC && g_pDialogConnections)
			g_pDialogConnections->OpenConnection(pC);
		return;
	}
	switch (u32Cmd)
	{
		case IDM_CTX_NEW_SESSION:
			if (g_pDialogConnections && !g_pDialogConnections->IsVisible())
				g_pDialogConnections->Open();
			return;

		case IDM_CTX_OPEN_FILE:														// Its Connections join the list, its Sessions open
		{
			CConnection*	pMine = CConnection::pConnections;
			CConnection*	pC;
			CConnection*	pNextC;
			CConnection*	pLast;
			char			szUnique[CONNECTION_NAME_MAX];
			int32_t			s32Back;

			if (szPath == NULL)
				return;
			CConnection::pConnections = NULL;											// Load() replaces the list - keep ours aside
			CConnection::Load(szPath);
			for (pC = pMine; pC; pC = pNextC)											// ... and put them back after the file's
			{
				pNextC = pC->pNext;
				pC->pNext = NULL;
				CConnection::UniqueName(szUnique, pC->szName, pC);
				StringCopy(pC->szName, szUnique);
				if (CConnection::pConnections == NULL)
					CConnection::pConnections = pC;
				else
				{
					for (pLast = CConnection::pConnections; pLast->pNext; pLast = pLast->pNext)
						;
					pLast->pNext = pC;
				}
			}
			s32Back = RestoreSessions();
			LogPrintf(LOG_INFO, "Canvas: opened '%s' (%d Connections, %d Sessions)", szPath, (int)CConnection::Count(), (int)s32Back);
			return;
		}

		case IDM_CTX_CASCADE:		MinimizeAll(FALSE);	Cascade();	return;
		case IDM_CTX_TILE:			MinimizeAll(FALSE);	Tile();		return;
		case IDM_CTX_MIN_ALL:		MinimizeAll(TRUE);				return;
		case IDM_CTX_RESTORE_ALL:	MinimizeAll(FALSE);				return;
	}

	if (pWin == NULL)
		return;

	// Marks
	//
	if ((u32Cmd >= IDM_CTX_MARK_JUMP) && (u32Cmd < IDM_CTX_MARK_JUMP + SESSION_MARKS_MAX))
	{
		uint32_t m = u32Cmd - IDM_CTX_MARK_JUMP;
		if (m < pWin->u8Marks)
		{
			pWin->bSel = TRUE;
			pWin->u64SelA = pWin->u64SelB = pWin->u64Marks[m];
			ScrollToOffset(pWin, pWin->u64Marks[m]);
			Note(pWin, "MARK %u @ %08llX", (unsigned)m + 1, (unsigned long long)pWin->u64Marks[m]);
		}
		return;
	}

	switch (u32Cmd)
	{
		// -- Data -------------------------------------------------------------------------------
		//
		case IDM_CTX_COPY_TEXT:
		case IDM_CTX_COPY_HEX:
		case IDM_CTX_COPY_C:
		case IDM_CTX_COPY_BASE64:
			CopyAs(pWin, u32Cmd);
			break;

		case IDM_CTX_SELECT_ALL:
		{
			uint64_t u64All = TotalBytes(pWin);
			if (u64All)
			{
				pWin->bSel = TRUE;
				pWin->u64SelA = 0;
				pWin->u64SelB = u64All - 1;
			}
			break;
		}

		case IDM_CTX_BREAKOUT:
			BreakOutSelection(pWin);
			break;

		case IDM_CTX_BIG_ENDIAN:
			pWin->bBigEndian = !pWin->bBigEndian;
			break;

		case IDM_CTX_FIND:
		case IDM_CTX_RENAME:
			if (pWin->u8InputMode == INPUT_MODE_TX)
				StringCopy(pWin->szDraft, pWin->szInput);								// Esc / Enter puts it back
			pWin->u8InputMode = (u32Cmd == IDM_CTX_FIND) ? INPUT_MODE_FIND : INPUT_MODE_NAME;
			strncpy_s(pWin->szInput, sizeof(pWin->szInput), (u32Cmd == IDM_CTX_FIND) ? pWin->szFind : pWin->szTitle, _TRUNCATE);
			pWin->u32InputLen = (uint32_t)strlen(pWin->szInput);
			break;

		case IDM_CTX_FIND_NEXT:
			if (pWin->szFind[0])
				FindNext(pWin);
			else
				DoCommand(pWin, IDM_CTX_FIND, NULL);
			break;

		case IDM_CTX_MARK:
		{
			uint64_t u64At;

			if (tsCtx.bHit && (tsCtx.u16Win == pWin->u16Number))
				u64At = tsCtx.u64At;
			else if (bSel)
				u64At = u64Lo;
			else
				break;
			if (pWin->u8Marks >= SESSION_MARKS_MAX)										// Full - the oldest goes
			{
				memmove(&pWin->u64Marks[0], &pWin->u64Marks[1], (SESSION_MARKS_MAX - 1) * sizeof(uint64_t));
				--pWin->u8Marks;
			}
			pWin->u64Marks[pWin->u8Marks++] = u64At;
			Note(pWin, "MARK %u @ %08llX", (unsigned)pWin->u8Marks, (unsigned long long)u64At);
			break;
		}

		case IDM_CTX_MARKS_CLEAR:
			pWin->u8Marks = 0;
			break;

		case IDM_CTX_HOLD:
			if (pWin->bHold)
			{
				pWin->bHold = FALSE;
				ScrollMetrics(pWin, &s64Total, &s64Visible, &s64Top);
				ScrollTo(pWin, s64Total);												// Back to the newest
			}
			else
			{
				ScrollMetrics(pWin, &s64Total, &s64Visible, &s64Top);
				pWin->bHold = TRUE;
				pWin->s64Top = s64Top;
				pWin->bFollow = FALSE;
			}
			break;

		case IDM_CTX_PAUSE:
			if (pPort)
			{
				if (!pPort->bPaused)
					pPort->u64Dropped = 0;
				pPort->bPaused = !pPort->bPaused;
			}
			break;

		case IDM_CTX_CLEAR:
			ClearCapture(pWin);
			break;

		case IDM_CTX_SAVE_SEL:
			if (szPath && bSel)
				SaveBytes(pWin, szPath, u64Lo, u64Hi - u64Lo + 1);
			break;

		case IDM_CTX_SAVE_CAPTURE:
			if (szPath)
				SaveBytes(pWin, szPath, 0, TotalBytes(pWin));
			break;

		case IDM_CTX_VIEW_TERM:		SetView(pWin, SESSION_VIEW_TERM);	break;
		case IDM_CTX_VIEW_HEX:		SetView(pWin, SESSION_VIEW_HEX);	break;

		case IDM_CTX_RESEND:
			if (pPort && bSel)
			{
				uint32_t u32Len = Fetch(pWin, u64Lo, (uint32_t)MIN(u64Hi - u64Lo + 1, (uint64_t)SCRATCH_SIZE));
				uint8_t* pu8Copy = (uint8_t*)malloc(MAX(1U, u32Len));					// The capture may grow (and Fetch() reuse the scratch) as it's sent

				if (pu8Copy && u32Len)
				{
					memcpy(pu8Copy, pu8Scratch, u32Len);
					Note(pWin, (pPort->Write(pu8Copy, u32Len) == u32Len) ? "RESENT %u BYTES" : "RESEND FAILED (%u BYTES) - PORT CLOSED?", (unsigned)u32Len);
				}
				free(pu8Copy);
			}
			break;

		// -- Session ----------------------------------------------------------------------------
		//
		case IDM_CTX_CONNECT:
			if (pPort == NULL)
				break;
			if (pPort->u32Flags & PORT_FLAG_OPEN)
			{
				pPort->Close();
				Note(pWin, "DISCONNECTED");
			}
			else
				Note(pWin, pPort->Open() ? "CONNECTED" : "WOULDN'T OPEN - IN USE, OR NOT THERE?");
			break;

		case IDM_CTX_RECONNECT:
			if (pPort)
			{
				if (pPort->u32Flags & PORT_FLAG_OPEN)
					pPort->Close();
				Note(pWin, pPort->Open() ? "RECONNECTED" : "WOULDN'T OPEN - IN USE, OR NOT THERE?");
			}
			break;

		case IDM_CTX_SETTINGS:
			if (g_pDialogConnections && !g_pDialogConnections->IsVisible())
				g_pDialogConnections->OpenFor(pWin->pSession);
			break;

		case IDM_CTX_DUPLICATE:
		{
			SessionWin_t	tsFrom = *pWin;													// AddWindow() may move tsWin about
			SessionWin_t*	pNew = AddWindow(tsFrom.pSession, (tsFrom.u8View == SESSION_VIEW_HEX) ? SESSION_VIEW_TERM : SESSION_VIEW_HEX);

			if (pNew)
			{
				pNew->r = UI_RectOffset(tsFrom.bMin ? tsFrom.rRestore : tsFrom.r, 30, 30);
				pNew->bNoTimes = tsFrom.bNoTimes;
				pNew->bBigEndian = tsFrom.bBigEndian;
				strncpy_s(pNew->szTitle, sizeof(pNew->szTitle), tsFrom.szTitle, _TRUNCATE);
				bTiled = FALSE;
			}
			break;
		}

		case IDM_CTX_LOG:
			if (pPort == NULL)
				break;
			if (pPort->pLog)
			{
				pPort->StopLog();
				Note(pWin, "LOG CLOSED");
			}
			else if (szPath)
				Note(pWin, pPort->StartLog(szPath) ? "LOGGING TO %s" : "COULDN'T OPEN %s", szPath);
			break;

		case IDM_CTX_TIMES:
			pWin->bNoTimes = !pWin->bNoTimes;
			break;

		case IDM_CTX_CAPTURE_TX:
			if (pPort)
				pPort->bCaptureTx = !pPort->bCaptureTx;
			break;

		case IDM_CTX_MINIMIZE:
			SetMinimized(pWin, !pWin->bMin);
			break;

		case IDM_CTX_MAXIMIZE:
			SetMaximized(pWin, !pWin->bMax);
			break;

		case IDM_CTX_CLOSE:
			CloseWindow(pWin);
			break;
	}
}
// DoCommand()


// ************************************************************************************************
//
//	Function:	BreakOutSelection
//
//	Usage:		Promote - the selected bytes become a Session of their
//				own (a snapshot port with no driver), in a new window beside this one
//
//	Returns:	The new window (NULL - nothing selected, or the Canvas is full)
//
//	Notes:		The bytes are copied CBuffer by CBuffer, so each piece keeps when it arrived, RX /
//				TX and the sender; the shading and time column line up with the original's.
//				Offsets start at 0 again - the title says where they came from. Snapshots aren't
//				saved with the open Sessions.
//
// ************************************************************************************************
//
SessionWin_t* CPanelCanvas::BreakOutSelection(SessionWin_t* pWin)
{
	CPort*			pSrc = pWin->pSession ? pWin->pSession->pPort : NULL;
	CPort*			pSnap;
	CBuffer*		pB;
	CSession*		pSession;
	SessionWin_t	tsFrom = *pWin;													// AddWindow() adds to tsWin
	SessionWin_t*	pNew;
	uint64_t		u64Lo;
	uint64_t		u64Hi;
	char			szSrcName[96];
	char			szDescribe[MAX_NAME];

	if ((pSrc == NULL) || !SelRange(pWin, &u64Lo, &u64Hi))
	{
		Note(pWin, "SELECT SOME BYTES TO PROMOTE");
		return NULL;
	}
	if (u8Wins >= CANVAS_WIN_MAX)
	{
		Note(pWin, "THE CANVAS IS FULL (%u WINDOWS)", (unsigned)CANVAS_WIN_MAX);
		return NULL;
	}

	WindowName(pWin, szSrcName, sizeof(szSrcName));
	sprintf_s(szDescribe, sizeof(szDescribe), "%08llX-%08llX OF %s", (unsigned long long)u64Lo, (unsigned long long)u64Hi, pSrc->szLogicalName);
	pSnap = CPort::CreateSnapshotPort(szDescribe);

	// The bytes, a CBuffer (or the part of one in the selection) at a time
	//
	pSrc->LockRX();
	for (pB = pSrc->pRXHead; pB; pB = pB->pNext)
	{
		uint64_t u64B0 = pB->u64Offset;
		uint64_t u64B1 = pB->u64Offset + pB->u64Bytes;									// One past its last byte
		uint64_t u64S;
		uint64_t u64E;

		if (u64B1 <= u64Lo)
			continue;
		if (u64B0 > u64Hi)
			break;
		u64S = MAX(u64B0, u64Lo);
		u64E = MIN(u64B1, u64Hi + 1);
		if (pB->pu8Buffer && (u64E > u64S))
			pSnap->Inject(pB->pu8Buffer + (u64S - u64B0), (uint32_t)(u64E - u64S), pB->u64Timestamp_us, pB->u8Dir, &pB->tsRemote);
	}
	pSrc->UnlockRX();

	// Its Session and window, stepped down from this one
	//
	pSession = new CSession();
	pSession->pPort = pSnap;
	pNew = AddWindow(pSession, tsFrom.u8View);
	if (pNew == NULL)
	{
		CloseSession(pSession);
		return NULL;
	}
	pNew->r = UI_RectOffset(tsFrom.bMin ? tsFrom.rRestore : tsFrom.r, 40, 40);
	pNew->bNoTimes = tsFrom.bNoTimes;
	pNew->bBigEndian = tsFrom.bBigEndian;
	sprintf_s(pNew->szTitle, sizeof(pNew->szTitle), "%s @ %08llX", szSrcName, (unsigned long long)u64Lo);
	bTiled = FALSE;

	Note(WinByNumber(tsFrom.u16Number), "PROMOTED %llu BYTES TO SESSION %02u", (unsigned long long)(u64Hi - u64Lo + 1), (unsigned)pNew->u16Number);
	Note(pNew, "%llu BYTES FROM %s %08llX-%08llX", (unsigned long long)(u64Hi - u64Lo + 1), szSrcName, (unsigned long long)u64Lo, (unsigned long long)u64Hi);
	LogPrintf(LOG_INFO, "Canvas: promoted %llu bytes of '%s' (%s) to Session %02u", (unsigned long long)(u64Hi - u64Lo + 1), szSrcName, szDescribe, (unsigned)pNew->u16Number);
	return pNew;
}
// BreakOutSelection()


// ************************************************************************************************
//
//	Function:	EnterInput
//
//	Usage:		Enter on the input line: TX sends it (+ SESSION_INPUT_EOL), FIND finds it, NAME
//				renames the window
//
// ************************************************************************************************
//
void CPanelCanvas::EnterInput(SessionWin_t* pWin)
{
	CPort* pPort = pWin->pSession ? pWin->pSession->pPort : NULL;

	if (pWin->u8InputMode != INPUT_MODE_TX)
	{
		uint8_t u8Mode = pWin->u8InputMode;

		if (u8Mode == INPUT_MODE_FIND)
			StringCopy(pWin->szFind, pWin->szInput);
		else
			strncpy_s(pWin->szTitle, sizeof(pWin->szTitle), pWin->szInput, _TRUNCATE);

		pWin->u8InputMode = INPUT_MODE_TX;												// The TX line comes back
		StringCopy(pWin->szInput, pWin->szDraft);
		pWin->u32InputLen = (uint32_t)strlen(pWin->szInput);
		pWin->szDraft[0] = 0;

		if ((u8Mode == INPUT_MODE_FIND) && pWin->szFind[0])
			FindNext(pWin);
		return;
	}

	// TX - an empty line sends just the EOL
	//
	uint8_t		u8Out[SESSION_INPUT_MAX + sizeof(SESSION_INPUT_EOL)];
	uint32_t	u32Out = pWin->u32InputLen;

	memcpy(u8Out, pWin->szInput, u32Out);
	memcpy(&u8Out[u32Out], SESSION_INPUT_EOL, sizeof(SESSION_INPUT_EOL) - 1);
	u32Out += sizeof(SESSION_INPUT_EOL) - 1;
	if (pPort && pPort->Write(u8Out, u32Out))
	{
		pWin->u32InputLen = 0;
		pWin->szInput[0] = 0;
		pWin->u64SentAt_ms = GetTickCount64();
		if (!pWin->bFollow && !pWin->bHold)
		{
			int64_t s64Total, s64Visible, s64Top;
			ScrollMetrics(pWin, &s64Total, &s64Visible, &s64Top);
			ScrollTo(pWin, s64Total);													// Back to the newest, to see the reply
		}
	}
}
// EnterInput()


// ************************************************************************************************
//
//	Function:	CopySelection / CopyAs / SetClipboardText
//
//	Usage:		The selection to the clipboard -
//
//					IDM_CTX_COPY_TEXT	as the Terminal shows it (escape sequences / Telnet left out)
//					IDM_CTX_COPY_HEX	"D0 0F 49 40", sixteen to a line
//					IDM_CTX_COPY_C		"{ 0xD0, 0x0F, .. }", sixteen to a line
//					IDM_CTX_COPY_BASE64	the bytes, Base64
//
//				Ctrl+C copies as the view shows it (TERM text, HEX hex)
//
//	Notes:		Up to SCRATCH_SIZE bytes
//
// ************************************************************************************************
//
void CPanelCanvas::CopySelection(SessionWin_t* pWin)
{
	CopyAs(pWin, (pWin->u8View == SESSION_VIEW_HEX) ? IDM_CTX_COPY_HEX : IDM_CTX_COPY_TEXT);
}

void CPanelCanvas::CopyAs(SessionWin_t* pWin, uint32_t u32Format)
{
	static const char	cHex[] = "0123456789ABCDEF";
	static const char	cB64[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
	uint64_t			u64Lo;
	uint64_t			u64Hi;
	uint32_t			u32Len;
	uint32_t			i;
	size_t				stOut = 0;
	char*				pszOut;

	if (!SelRange(pWin, &u64Lo, &u64Hi))
		return;
	u32Len = Fetch(pWin, u64Lo, (uint32_t)MIN(u64Hi - u64Lo + 1, (uint64_t)SCRATCH_SIZE));
	if (u32Len == 0)
		return;

	pszOut = (char*)malloc((size_t)u32Len * 8 + 64);
	if (pszOut == NULL)
		return;

	switch (u32Format)
	{
		case IDM_CTX_COPY_HEX:
			for (i = 0; i < u32Len; ++i)
			{
				pszOut[stOut++] = cHex[pu8Scratch[i] >> 4];
				pszOut[stOut++] = cHex[pu8Scratch[i] & 0x0F];
				if (i + 1 < u32Len)
				{
					if (((i + 1) % HEX_PER_ROW) == 0)
					{
						pszOut[stOut++] = '\r';
						pszOut[stOut++] = '\n';
					}
					else
						pszOut[stOut++] = ' ';
				}
			}
			break;

		case IDM_CTX_COPY_C:
			stOut += sprintf_s(&pszOut[stOut], 32, "{");
			for (i = 0; i < u32Len; ++i)
			{
				if ((i % HEX_PER_ROW) == 0)
					stOut += sprintf_s(&pszOut[stOut], 8, "\r\n\t");
				stOut += sprintf_s(&pszOut[stOut], 8, "0x%c%c%s", cHex[pu8Scratch[i] >> 4], cHex[pu8Scratch[i] & 0x0F], (i + 1 < u32Len) ? ", " : "");
			}
			stOut += sprintf_s(&pszOut[stOut], 32, "\r\n};");
			break;

		case IDM_CTX_COPY_BASE64:
			for (i = 0; i < u32Len; i += 3)
			{
				uint32_t	u32Rest = u32Len - i;
				uint32_t	u32 = ((uint32_t)pu8Scratch[i] << 16) | ((u32Rest > 1) ? ((uint32_t)pu8Scratch[i + 1] << 8) : 0) | ((u32Rest > 2) ? pu8Scratch[i + 2] : 0);

				pszOut[stOut++] = cB64[(u32 >> 18) & 0x3F];
				pszOut[stOut++] = cB64[(u32 >> 12) & 0x3F];
				pszOut[stOut++] = (u32Rest > 1) ? cB64[(u32 >> 6) & 0x3F] : '=';
				pszOut[stOut++] = (u32Rest > 2) ? cB64[u32 & 0x3F] : '=';
			}
			break;

		default:																		// Text, as the Terminal shows it
		{
			VTState_t	tsVT;
			BOOL		bTelnet = IsTelnet(pWin);
			int32_t		s32Show;
			uint8_t		c;

			VT_Reset(&tsVT, VT_ATTR_DEFAULT);
			for (i = 0; i < u32Len; ++i)
			{
				s32Show = VT_Feed(&tsVT, pu8Scratch[i], bTelnet);
				if (s32Show == VT_SHOW_NOTHING)
					continue;
				c = (uint8_t)s32Show;
				if (c == '\r')
					continue;
				if (c == '\n')
				{
					pszOut[stOut++] = '\r';														// CF_TEXT lines end CR LF
					pszOut[stOut++] = '\n';
				}
				else
					pszOut[stOut++] = ((c == '\t') || ((c >= 32) && (c < 127))) ? (char)c : '.';
			}
			break;
		}
	}
	pszOut[stOut] = 0;

	if (SetClipboardText(pszOut, stOut))
		Note(pWin, "COPIED %u BYTES AS %s", (unsigned)u32Len, (u32Format == IDM_CTX_COPY_HEX) ? "HEX" : ((u32Format == IDM_CTX_COPY_C) ? "C ARRAY" : ((u32Format == IDM_CTX_COPY_BASE64) ? "BASE64" : "TEXT")));
	free(pszOut);
}

BOOL CPanelCanvas::SetClipboardText(const char* szText, size_t stLen)
{
	HGLOBAL	hMem = GlobalAlloc(GMEM_MOVEABLE, stLen + 1);
	BOOL	bOK = FALSE;
	char*	psz;

	if (hMem == NULL)
		return FALSE;
	psz = (char*)GlobalLock(hMem);
	memcpy(psz, szText, stLen);
	psz[stLen] = 0;
	GlobalUnlock(hMem);

	if (OpenClipboard(NULL))
	{
		EmptyClipboard();
		if (SetClipboardData(CF_TEXT, hMem))
		{
			hMem = NULL;																// The clipboard owns it now
			bOK = TRUE;
		}
		CloseClipboard();
	}
	if (hMem)
		GlobalFree(hMem);
	return bOK;
}
// CopySelection() / CopyAs() / SetClipboardText()


// ************************************************************************************************
//
//	Function:	FindNext
//
//	Usage:		The next szFind after the selection (from the start without one), wrapping round
//				once; found - it's selected and scrolled to
//
//	Notes:		szFind is text, or bytes after "0x" ("0x D0 0F", "0xD00F", "0xD0,0x0F"); in the HEX
//				view, plain hex pairs ("D0 0F") are bytes too. Text takes \r \n \t \\ \xHH.
//
// ************************************************************************************************
//
BOOL CPanelCanvas::FindNext(SessionWin_t* pWin)
{
	uint8_t		u8Pat[SESSION_INPUT_MAX];
	uint32_t	u32Pat = ParsePattern(pWin->szFind, (pWin->u8View == SESSION_VIEW_HEX), u8Pat, sizeof(u8Pat));
	uint64_t	u64Total = TotalBytes(pWin);
	uint64_t	u64Lo;
	uint64_t	u64Hi;
	uint64_t	u64Start = SelRange(pWin, &u64Lo, &u64Hi) ? (u64Lo + 1) : 0;
	uint64_t	u64Pos;
	uint64_t	u64End;
	uint32_t	u32Got;
	uint32_t	i;
	int			nPass;

	if (u32Pat == 0)
	{
		Note(pWin, "NOTHING TO FIND");
		return FALSE;
	}

	for (nPass = 0; nPass < 2; ++nPass)												// From the selection on, then from the start
	{
		u64Pos = (nPass == 0) ? u64Start : 0;
		u64End = (nPass == 0) ? u64Total : MIN(u64Start + u32Pat - 1, u64Total);
		while (u64Pos + u32Pat <= u64End)
		{
			u32Got = Fetch(pWin, u64Pos, (uint32_t)MIN(u64End - u64Pos, (uint64_t)SCRATCH_SIZE));
			if (u32Got < u32Pat)
				break;
			for (i = 0; i + u32Pat <= u32Got; ++i)
			{
				if ((pu8Scratch[i] == u8Pat[0]) && (memcmp(&pu8Scratch[i], u8Pat, u32Pat) == 0))
				{
					uint64_t u64At = u64Pos + i;

					pWin->bSel = TRUE;
					pWin->u64SelA = u64At;
					pWin->u64SelB = u64At + u32Pat - 1;
					ScrollToOffset(pWin, u64At);
					Note(pWin, (nPass == 0) ? "FOUND @ %08llX" : "FOUND @ %08llX (WRAPPED)", (unsigned long long)u64At);
					return TRUE;
				}
			}
			u64Pos += u32Got - u32Pat + 1;
		}
	}

	Note(pWin, "NOT FOUND: %s", pWin->szFind);
	return FALSE;
}
// FindNext()


// ************************************************************************************************
//
//	Function:	ScrollToOffset
//
//	Usage:		Show a capture offset, a third of the way down the window
//
// ************************************************************************************************
//
void CPanelCanvas::ScrollToOffset(SessionWin_t* pWin, uint64_t u64Offset)
{
	int64_t	s64Total;
	int64_t	s64Visible;
	int64_t	s64Top;
	int64_t	s64Row;

	ScrollMetrics(pWin, &s64Total, &s64Visible, &s64Top);
	if (pWin->u8View == SESSION_VIEW_HEX)
		s64Row = (int64_t)(u64Offset / HEX_PER_ROW);
	else
	{
		IndexLines(pWin);
		s64Row = (int64_t)LineAt(pWin, u64Offset);
	}
	ScrollTo(pWin, s64Row - s64Visible / 3);
}
// ScrollToOffset()


// ************************************************************************************************
//
//	Function:	ClearCapture
//
//	Usage:		Clear Capture - every window on the port lets go of its CBuffers, then they go
//
// ************************************************************************************************
//
void CPanelCanvas::ClearCapture(SessionWin_t* pWin)
{
	CPort*	pPort = pWin->pSession ? pWin->pSession->pPort : NULL;
	uint8_t	n;

	if (pPort == NULL)
		return;

	for (n = 0; n < u8Wins; ++n)
	{
		SessionWin_t* pW = &tsWin[n];
		if ((pW->pSession == NULL) || (pW->pSession->pPort != pPort))
			continue;
		FreeWindow(pW);
		pW->u64ScanNext = 0;
		pW->s64Top = 0;
		pW->bFollow = !pW->bHold;
		pW->u8Marks = 0;
	}
	pPort->ClearCapture();
	Note(pWin, "CAPTURE CLEARED");
}
// ClearCapture()


// ************************************************************************************************
//
//	Function:	SaveBytes
//
//	Usage:		Save Selection / Save Capture - the raw bytes to a file
//
// ************************************************************************************************
//
BOOL CPanelCanvas::SaveBytes(SessionWin_t* pWin, const char* szSpec, uint64_t u64Lo, uint64_t u64Count)
{
	FILE*		pFile = NULL;
	uint64_t	u64Done = 0;
	uint32_t	u32Got;
	const char*	pName;

	if ((fopen_s(&pFile, szSpec, "wb") != 0) || (pFile == NULL))
	{
		Note(pWin, "COULDN'T WRITE %s", szSpec);
		return FALSE;
	}
	while (u64Done < u64Count)
	{
		u32Got = Fetch(pWin, u64Lo + u64Done, (uint32_t)MIN(u64Count - u64Done, (uint64_t)SCRATCH_SIZE));
		if (u32Got == 0)
			break;
		fwrite(pu8Scratch, 1, u32Got, pFile);
		u64Done += u32Got;
	}
	fclose(pFile);

	pName = strrchr(szSpec, '\\');
	Note(pWin, "SAVED %llu BYTES TO %s", (unsigned long long)u64Done, pName ? pName + 1 : szSpec);
	LogPrintf(LOG_INFO, "Canvas: saved %llu bytes to '%s'", (unsigned long long)u64Done, szSpec);
	return TRUE;
}
// SaveBytes()


// ************************************************************************************************
//
//	Function:	Note
//
//	Usage:		A moment's message in the window's input line ("COPIED 12 BYTES")
//
// ************************************************************************************************
//
void CPanelCanvas::Note(SessionWin_t* pWin, const char* szFormat, ...)
{
	va_list	args;

	va_start(args, szFormat);
	vsnprintf_s(pWin->szNote, sizeof(pWin->szNote), _TRUNCATE, szFormat, args);
	va_end(args);
	pWin->u64NoteAt_ms = GetTickCount64();
}
// Note()


// ************************************************************************************************
//
//	Function:	WinByNumber / IsDuplicate / CloseWindow
//
// ************************************************************************************************
//
SessionWin_t* CPanelCanvas::WinByNumber(uint16_t u16Number)
{
	for (uint8_t n = 0; n < u8Wins; ++n)
		if (tsWin[n].u16Number == u16Number)
			return &tsWin[n];
	return NULL;
}

BOOL CPanelCanvas::IsDuplicate(SessionWin_t* pWin)
{
	for (SessionWin_t* p = &tsWin[0]; p < pWin; ++p)
		if (p->pSession == pWin->pSession)
			return TRUE;
	return FALSE;
}

void CPanelCanvas::CloseWindow(SessionWin_t* pWin)
{
	int32_t	s32Index = (int32_t)(pWin - &tsWin[0]);
	int32_t	s32Others = 0;
	uint8_t	n;

	for (n = 0; n < u8Wins; ++n)
		if ((n != s32Index) && (tsWin[n].pSession == pWin->pSession))
			++s32Others;

	if (s32Others == 0)
	{
		CloseSession(pWin->pSession);													// The last window on it - the Session goes too
		return;
	}

	FreeWindow(pWin);																	// Just this view
	memmove(&tsWin[s32Index], &tsWin[s32Index + 1], (u8Wins - s32Index - 1) * sizeof(SessionWin_t));
	--u8Wins;
	s32Drag = -1;
	s32SelDrag = -1;
	LayoutMinimized();
}
// WinByNumber() / IsDuplicate() / CloseWindow()


// ************************************************************************************************
//
//	Function:	MinimizeAll / LayoutMinimized / RenderMinimized
//
//	Usage:		Minimized windows are their title bar, in a row along the bottom of the Canvas;
//				a click on one brings it back
//
// ************************************************************************************************
//
void CPanelCanvas::MinimizeAll(BOOL bMin)
{
	for (uint8_t n = 0; n < u8Wins; ++n)
	{
		SessionWin_t* pWin = &tsWin[n];
		if (bMin && !pWin->bMin)
		{
			pWin->rRestore = pWin->r;
			pWin->bMin = TRUE;
		}
		else if (!bMin && pWin->bMin)
		{
			pWin->r = pWin->rRestore;
			pWin->bMin = FALSE;
		}
	}
	LayoutMinimized();
}

void CPanelCanvas::SetMinimized(SessionWin_t* pWin, BOOL bMin)
{
	if (bMin == pWin->bMin)
		return;
	if (bMin)
	{
		pWin->rRestore = pWin->r;
		pWin->bMin = TRUE;
		pWin->u64RxAt_ms = 0;
	}
	else
	{
		pWin->bMin = FALSE;
		pWin->r = pWin->rRestore;
	}
	LayoutMinimized();
}

void CPanelCanvas::SetMaximized(SessionWin_t* pWin, BOOL bMax)
{
	if (bMax == pWin->bMax)
		return;
	if (bMax)
	{
		pWin->rMaxRestore = pWin->r;
		pWin->bMax = TRUE;
		pWin->r = MaxRect();
	}
	else
	{
		pWin->bMax = FALSE;
		pWin->r = pWin->rMaxRestore;
	}
	bTiled = FALSE;
}

// Where a maximized window goes: the Canvas, less a margin and the rows of minimized bars
//
Rect_t CPanelCanvas::MaxRect(void)
{
	Rect_t	rWS = Workspace();
	int32_t	s32Bottom = rWS.bottom - 6;

	for (uint8_t n = 0; n < u8Wins; ++n)
		if (tsWin[n].bMin)
			s32Bottom = MIN(s32Bottom, tsWin[n].r.top - 8);
	return UI_RectSet(rWS.left + 6, rWS.top + 6, rWS.right - 6, MAX(rWS.top + 6 + SESSION_MIN_H, s32Bottom));
}

// The minimized bars along the bottom (left to right, then a row up), then maximized windows refit above them
//
void CPanelCanvas::LayoutMinimized(void)
{
	Rect_t	rWS = Workspace();
	int32_t	s32W = MIN((int32_t)SESSION_MIN_W_BAR, WIDTH(rWS) - 20);
	int32_t	x = rWS.left + 10;
	int32_t	y = rWS.bottom - 10 - SESSION_TITLE_H;
	uint8_t	n;

	for (n = 0; n < u8Wins; ++n)
	{
		if (!tsWin[n].bMin)
			continue;
		if ((x + s32W > rWS.right - 10) && (x > rWS.left + 10))						// Next row up
		{
			x = rWS.left + 10;
			y -= SESSION_TITLE_H + 6;
		}
		tsWin[n].r = UI_RectSet(x, y, x + s32W, y + SESSION_TITLE_H);
		x += s32W + 8;
	}

	for (n = 0; n < u8Wins; ++n)
	{
		if (tsWin[n].bMax && !tsWin[n].bMin)
			tsWin[n].r = MaxRect();
		else if (tsWin[n].bMax && tsWin[n].bMin)
			tsWin[n].rRestore = MaxRect();												// Comes back maximized, at today's size
	}
}

// A minimized window: lamp, number :: name, RX count, state, Restore and Close
//
void CPanelCanvas::RenderMinimized(CSurface* pDS, SessionWin_t* pWin, BOOL bFront)
{
	Rect_t		r = UI_RectOffset(pWin->r, rSurface.left, rSurface.top);
	Rect_t		rClose = UI_RectSet(CLOSE_LEFT(r), r.top + 4, CLOSE_LEFT(r) + CLOSE_W, r.bottom - 4);
	Rect_t		rRest = UI_RectSet(MAX_LEFT(r), r.top + 4, MAX_LEFT(r) + CLOSE_W, r.bottom - 4);
	BOOL		bHot = UI_PtInRect(pWin->r, ptMouseCtrl) && (s32Drag < 0);
	BOOL		bHotClose = UI_PtInRect(UI_RectOffset(rClose, -rSurface.left, -rSurface.top), ptMouseCtrl) && (s32Drag < 0);
	BOOL		bHotRest = UI_PtInRect(UI_RectOffset(rRest, -rSurface.left, -rSurface.top), ptMouseCtrl) && (s32Drag < 0);
	CPort*		pPort = pWin->pSession ? pWin->pSession->pPort : NULL;
	BOOL		bOpen = pPort && (pPort->u32Flags & PORT_FLAG_OPEN);
	BOOL		bSnap = pPort && pPort->IsSnapshot();
	BOOL		bLive;
	BOOL		bFlash;
	uint64_t	u64Rx = 0;
	uint64_t	u64Last_us = 0;
	uint64_t	u64Now_ms = GetTickCount64();
	const char*	szState;
	COLORREF	cState;
	CPen*		pPen;
	char		szWinName[96];
	char		szText[128];
	int32_t		s32Saved;
	int32_t		y = r.top + HALF(SESSION_TITLE_H);
	int32_t		xRx = r.left + 26 + 20 * s32CharW;										// Columns, as the mock-up: name, RX, state, buttons
	int32_t		xState = MAX_LEFT(r) - 8 - 6 * s32CharW;
	int32_t		cx;
	int32_t		cy;

	// What to say: the RX count (bytes received, or held by a snapshot) and the state
	//
	if (pPort)
	{
		if (pPort->pSerial)
			u64Rx = pPort->pSerial->u64RxBytes;
		else if (pPort->pSocket)
			u64Rx = pPort->pSocket->u64RxBytes;
		else
			u64Rx = pPort->CapturedBytes();
		pPort->LockRX();
		if (pPort->pRXTail)
			u64Last_us = pPort->pRXTail->u64Timestamp_us;
		pPort->UnlockRX();
	}
	if (u64Rx != pWin->u64RxSeen)															// It brightens for a moment as data comes in
	{
		if (pWin->u64RxSeen)
			pWin->u64RxAt_ms = u64Now_ms;
		pWin->u64RxSeen = u64Rx;
	}
	bFlash = pWin->u64RxAt_ms && (u64Now_ms - pWin->u64RxAt_ms < 300);
	bLive = bOpen && u64Last_us && (GetUNIX_us() - u64Last_us < 1500000);
	szState = bSnap ? "SNAP" : (bLive ? "LIVE" : (bOpen ? "IDLE" : "CLOSED"));
	cState = bLive ? cLineBright : ((bOpen || bSnap) ? cTextDim : cAlert);

	UI_FillRect(pDS, r, (bHot || bFront) ? pBrushTitleFront : pBrushTitle);
	UI_DrawRect(pDS, r, bHot ? pPenLineBright : pPenLine);

	// Lamp, number :: name (clipped short of the count)
	//
	UI_FillRect(pDS, r.left + 10, y - 4, 8, 8, bLive ? pBrushTab : ((bOpen || bSnap) ? pBrushTitleFront : pBrushAlert));
	UI_DrawRect(pDS, r.left + 9, y - 5, 10, 10, bLive ? pPenLineBright : pPenLineDim);
	WindowName(pWin, szWinName, sizeof(szWinName));
	sprintf_s(szText, sizeof(szText), "%02u :: %s", (unsigned)pWin->u16Number, szWinName);
	s32Saved = UI_SetClip(pDS, UI_RectSet(r.left, r.top, xRx - s32CharW, r.bottom));
	UI_DrawText(pDS, szText, r.left + 26, y, DT_LEFT | DT_VCENTER | DT_NOPREFIX, bHot ? cLineBright : cText, CFont::pFontMonoNormal);
	UI_RestoreClip(pDS, s32Saved);

	// RX count and state
	//
	sprintf_s(szText, sizeof(szText), "RX %llu", (unsigned long long)u64Rx);
	s32Saved = UI_SetClip(pDS, UI_RectSet(xRx, r.top, xState - s32CharW, r.bottom));
	UI_DrawText(pDS, szText, xRx, y, DT_LEFT | DT_VCENTER | DT_NOPREFIX, bFlash ? cLineBright : (bLive ? cText : cTextDim), CFont::pFontMonoNormal);
	UI_RestoreClip(pDS, s32Saved);
	UI_DrawText(pDS, szState, xState, y, DT_LEFT | DT_VCENTER | DT_NOPREFIX, cState, CFont::pFontMonoNormal);

	// Restore (two windows)
	//
	pPen = bHotRest ? pPenLineBright : pPenLineDim;
	if (bHotRest)
		UI_FillRect(pDS, rRest, pBrushTab);
	UI_DrawRect(pDS, rRest, pPen);
	{
		Rect_t rBack = UI_RectSet(rRest.left + 10, rRest.top + 4, rRest.left + 20, rRest.top + 12);
		Rect_t rFrontW = UI_RectSet(rRest.left + 6, rRest.top + 8, rRest.left + 16, rRest.top + 16);
		UI_DrawRect(pDS, rBack, pPen);
		UI_FillRect(pDS, rFrontW, bHotRest ? pBrushTab : ((bHot || bFront) ? pBrushTitleFront : pBrushTitle));
		UI_DrawRect(pDS, rFrontW, pPen);
	}

	// Close box
	//
	cx = HALF(rClose.left + rClose.right);
	cy = HALF(rClose.top + rClose.bottom);
	pPen = bHotClose ? pPenLineBright : pPenLineDim;
	if (bHotClose)
		UI_FillRect(pDS, rClose, pBrushAlert);
	UI_DrawRect(pDS, rClose, pPen);
	UI_DrawLine(pDS, cx - 5, cy - 5, cx + 6, cy + 6, pPen);
	UI_DrawLine(pDS, cx + 5, cy - 5, cx - 6, cy + 6, pPen);
}// MinimizeAll() / LayoutMinimized() / RenderMinimized()


// ************************************************************************************************
//
//	Function:	TimeCols / RenderTime
//
//	Usage:		The time column: "12:00:00.000" (14 characters with its gap), "RX 12:00.." when the
//				port captures what's sent (17), hidden (0); TX lines in the Terminus orange
//
// ************************************************************************************************
//
int32_t CPanelCanvas::TimeCols(SessionWin_t* pWin)
{
	CPort* pPort = pWin->pSession ? pWin->pSession->pPort : NULL;

	if (pWin->bNoTimes)
		return 0;
	return (pPort && pPort->bCaptureTx) ? 17 : 14;
}

void CPanelCanvas::RenderTime(CSurface* pDS, SessionWin_t* pWin, int32_t x, int32_t y, uint16_t u16Blk, uint64_t* pu64PrevSeq)
{
	TailBlock_t*	pB = &ptsBlock[u16Blk];
	BOOL			bNew = (pB->u64Sequence != *pu64PrevSeq);
	char			szTime[32];
	int32_t			s32Cols = TimeCols(pWin);

	*pu64PrevSeq = pB->u64Sequence;
	if (s32Cols == 0)
		return;

	if (s32Cols > 14)																	// RX / TX
	{
		StringCopy(szTime, (pB->u8Dir == BUFFER_DIR_TX) ? "TX " : "RX ");
		FormatTime(&szTime[3], pB->u64Timestamp_us);
	}
	else
		FormatTime(szTime, pB->u64Timestamp_us);

	UI_DrawText(pDS, szTime, x, y, DT_LEFT | DT_TOP | DT_NOPREFIX, (pB->u8Dir == BUFFER_DIR_TX) ? (COLORREF)VT_COLOUR_ACCENT : (bNew ? cTextDim : cLineDim), CFont::pFontMonoNormal);
}
// TimeCols() / RenderTime()


// ************************************************************************************************
//
//	Function:	CellRect / RenderMarks
//
//	Usage:		Where the last frame drew a byte (TERM: its character, HEX: its hex pair); each
//				mark gets an orange bar under its byte (and its ASCII, in HEX)
//
// ************************************************************************************************
//
BOOL CPanelCanvas::CellRect(SessionWin_t* pWin, uint64_t u64Offset, Rect_t* pr)
{
	if (pWin->s32HitRows <= 0)
		return FALSE;

	if (pWin->u8HitView == SESSION_VIEW_HEX)
	{
		uint64_t	u64Row;
		uint32_t	j;
		int32_t		x;

		if ((u64Offset < pWin->u64HitFirst) || (u64Offset >= pWin->u64HitEnd))
			return FALSE;
		u64Row = (u64Offset - pWin->u64HitFirst) / HEX_PER_ROW;
		if (u64Row >= (uint64_t)pWin->s32HitRows)
			return FALSE;
		j = (uint32_t)(u64Offset % HEX_PER_ROW);
		x = pWin->s32HitX0 + (int32_t)((float)(j * 3 + ((j >= 8) ? 1 : 0)) * pWin->fHitPitch);
		*pr = UI_RectSet(x, pWin->s32HitY0 + (int32_t)u64Row * s32CharH, x + (int32_t)(2.0f * pWin->fHitPitch), pWin->s32HitY0 + ((int32_t)u64Row + 1) * s32CharH);
		return TRUE;
	}

	if (pWin->pu64Hit == NULL)
		return FALSE;
	for (int32_t r = 0; r < pWin->s32HitRows; ++r)
	{
		const uint64_t* pRow = &pWin->pu64Hit[r * pWin->s32HitCols];
		for (int32_t c = 0; c < pWin->s32HitCols; ++c)
			if (pRow[c] == u64Offset)
			{
				int32_t x = pWin->s32HitX0 + (int32_t)((float)c * pWin->fHitPitch);
				*pr = UI_RectSet(x, pWin->s32HitY0 + r * s32CharH, x + (int32_t)(pWin->fHitPitch + 0.99f), pWin->s32HitY0 + (r + 1) * s32CharH);
				return TRUE;
			}
	}
	return FALSE;
}

void CPanelCanvas::RenderMarks(CSurface* pDS, SessionWin_t* pWin)
{
	Rect_t r;

	for (uint8_t m = 0; m < pWin->u8Marks; ++m)
	{
		if (!CellRect(pWin, pWin->u64Marks[m], &r))
			continue;
		r = UI_RectOffset(r, rSurface.left, rSurface.top);
		UI_DrawLine(pDS, r.left, r.bottom - 2, r.right, r.bottom - 2, pPenMark);
		UI_DrawLine(pDS, r.left, r.top + 1, r.left, r.bottom - 2, pPenMark);			// A little L, so it reads as a mark

		if (pWin->u8HitView == SESSION_VIEW_HEX)										// ... and its ASCII
		{
			int32_t x = rSurface.left + pWin->s32HitXAsc + (int32_t)((float)(pWin->u64Marks[m] % HEX_PER_ROW) * fCharW);
			UI_DrawLine(pDS, x, r.bottom - 2, x + (int32_t)(fCharW + 0.99f), r.bottom - 2, pPenMark);
		}
	}
}
// CellRect() / RenderMarks()


// ************************************************************************************************
//
//	Function:	WindowName / FileSafe / ParsePattern
//
// ************************************************************************************************
//
void WindowName(SessionWin_t* pWin, char* szDest, size_t stDest)
{
	CPort* pPort = pWin->pSession ? pWin->pSession->pPort : NULL;

	if (pWin->szTitle[0])
		strncpy_s(szDest, stDest, pWin->szTitle, _TRUNCATE);
	else if (pWin->pSession && pWin->pSession->szConnection[0])
		strncpy_s(szDest, stDest, pWin->pSession->szConnection, _TRUNCATE);
	else
		strncpy_s(szDest, stDest, pPort ? pPort->szPhysicalName : "Session", _TRUNCATE);
}

void FileSafe(char* szText)
{
	for (char* p = szText; *p; ++p)
		if (strchr("\\/:*?\"<>| ", *p))
			*p = '_';
}

static int HexDigit(char c)
{
	if ((c >= '0') && (c <= '9'))	return c - '0';
	if ((c >= 'a') && (c <= 'f'))	return c - 'a' + 10;
	if ((c >= 'A') && (c <= 'F'))	return c - 'A' + 10;
	return -1;
}

static uint32_t ParseHex(const char* p, uint8_t* pu8Dest, uint32_t u32Max)				// "D0 0F" "D00F" "0xD0,0x0F" - 0 if not hex pairs
{
	uint32_t u32Len = 0;

	while (*p)
	{
		if ((*p == ' ') || (*p == ',') || (*p == ':') || (*p == '-') || (*p == '\t'))
		{
			++p;
			continue;
		}
		if ((p[0] == '0') && ((p[1] == 'x') || (p[1] == 'X')))
		{
			p += 2;
			continue;
		}
		if ((HexDigit(p[0]) < 0) || (HexDigit(p[1]) < 0) || (u32Len >= u32Max))
			return 0;
		pu8Dest[u32Len++] = (uint8_t)((HexDigit(p[0]) << 4) | HexDigit(p[1]));
		p += 2;
	}
	return u32Len;
}

uint32_t ParsePattern(const char* szFind, BOOL bHexView, uint8_t* pu8Dest, uint32_t u32Max)
{
	const char*	p = szFind;
	uint32_t	u32Len = 0;

	if (((p[0] == '0') && ((p[1] == 'x') || (p[1] == 'X'))) || bHexView)
	{
		u32Len = ParseHex(p, pu8Dest, u32Max);
		if (u32Len || (p[0] == '0'))													// "0x.." is always bytes
			return u32Len;
	}

	while (*p && (u32Len < u32Max))													// Text, with \r \n \t \\ \xHH
	{
		if ((p[0] == '\\') && p[1])
		{
			switch (p[1])
			{
				case 'r':	pu8Dest[u32Len++] = '\r';	p += 2;	continue;
				case 'n':	pu8Dest[u32Len++] = '\n';	p += 2;	continue;
				case 't':	pu8Dest[u32Len++] = '\t';	p += 2;	continue;
				case '\\':	pu8Dest[u32Len++] = '\\';	p += 2;	continue;
				case 'x':
					if ((HexDigit(p[2]) >= 0) && (HexDigit(p[3]) >= 0))
					{
						pu8Dest[u32Len++] = (uint8_t)((HexDigit(p[2]) << 4) | HexDigit(p[3]));
						p += 4;
						continue;
					}
					break;
			}
		}
		pu8Dest[u32Len++] = (uint8_t)*p++;
	}
	return u32Len;
}
// WindowName() / FileSafe() / ParsePattern()

// PanelCanvasMenu.cpp
