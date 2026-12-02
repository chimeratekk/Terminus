// ************************************************************************************************
//
//	Copyright (C) 2026 - Syntactics
//
//	File:		PanelCanvas.hpp
//
//	Author:		A. Jones
//
//	Date:		19 November, 2026
//
//	Brief:		The main area - fills the window. Session windows live on it.
//
//	Notes:		Each Session window shows one CSession's captured data, in one of two modes:
//
//					TERM	- Terminal (ASCII), the latest lines
//					HEX		- Binary, offset / 16 hex bytes / ASCII, the latest rows
//
//				Windows move (drag the title), resize (drag an edge or corner), come to the
//				front when clicked, and Cascade / Tile from the bar along the top.
//
//				Keys:	Tab				- Flip the front window TERM <-> HEX
//						Ctrl+Shift+C	- Cascade
//						Ctrl+Shift+T	- Tile
//						Ctrl+Shift+K	- Next skin (see S K I N S below)
//						Ctrl+Tab		- Next window
//
// ************************************************************************************************

#pragma once


// *** I N C L U D E S ****************************************************************************

extern "C" {
	#include "Base.h"
};

#include "Panel.hpp"
#include "UI.hpp"
#include "VT100.hpp"


// *** S K I N S **********************************************************************************
//
//	Every colour the Canvas and its Session windows use. Add a row to make a skin, change a value
//	to tweak one. CANVAS_SKIN picks the one Terminus starts with; Ctrl+Shift+K steps through them.
//
//	(The title bar along the top is Andrew's RES_TITLEBAR art, so its greys aren't here.)
//
typedef struct CanvasSkin_t
{
	const char*				szName;
	COLORREF				cBack;								// The Canvas behind the windows
	COLORREF				cGrid;								// Its graph paper lines
	COLORREF				cWindow;							// A window's data area
	COLORREF				cTitle;								// Title bar and strips of a window that isn't in front
	COLORREF				cTitleFront;						// Title bar of the front window
	COLORREF				cLine;								// Line work: window frames, the separators
	COLORREF				cLineDim;							// Quiet line work: dividers, the + marks on the grid
	COLORREF				cLineBright;						// Corner brackets, the selected tab's edge, the ASCII column
	COLORREF				cText;								// The data
	COLORREF				cTextDim;							// Labels, timestamps, offsets, status line
	COLORREF				cTab;								// The selected tab, the cursor, the LIVE lamp
	COLORREF				cTabText;							// Text on the selected tab
	COLORREF				cBlock;								// Shading behind every other received buffer
	COLORREF				cAlert;								// CLOSED lamp
} CanvasSkin_t;

static const CanvasSkin_t		tsCanvasSkins[] = {
	// Name		Back				Grid					Window					Title					TitleFront				Line					LineDim					LineBright				Text					TextDim					Tab						TabText				Block					Alert
	{ "Teal",	COLOR_RGB(4,10,13),	COLOR_RGB(0,30,33),		COLOR_RGB(5,16,19),		COLOR_RGB(6,30,33),		COLOR_RGB(0,52,54),		COLOR_RGB(0,190,180),	COLOR_RGB(0,84,84),		COLOR_RGB(110,255,238),	COLOR_RGB(0,214,196),	COLOR_RGB(0,118,112),	COLOR_RGB(0,120,114),	COLOR_RGB(0,12,14),	COLOR_RGB(9,30,34),		COLOR_RGB(255,176,0) },
	{ "Blue",	COLOR_RGB(3,7,16),	COLOR_RGB(10,22,44),	COLOR_RGB(5,11,24),		COLOR_RGB(8,20,42),		COLOR_RGB(14,40,84),	COLOR_RGB(60,145,255),	COLOR_RGB(30,62,120),	COLOR_RGB(150,205,255),	COLOR_RGB(105,175,255),	COLOR_RGB(62,102,160),	COLOR_RGB(40,105,210),	COLOR_RGB(3,8,20),	COLOR_RGB(12,24,48),	COLOR_RGB(255,176,0) },
	{ "Ice",	COLOR_RGB(9,12,17),	COLOR_RGB(24,32,44),	COLOR_RGB(12,16,23),	COLOR_RGB(20,28,40),	COLOR_RGB(36,52,74),	COLOR_RGB(150,190,230),	COLOR_RGB(70,92,120),	COLOR_RGB(210,232,255),	COLOR_RGB(178,210,240),	COLOR_RGB(108,132,162),	COLOR_RGB(120,165,215),	COLOR_RGB(9,13,20),	COLOR_RGB(24,32,46),	COLOR_RGB(255,170,110) },
	{ "Mint",	COLOR_RGB(7,12,10),	COLOR_RGB(18,32,25),	COLOR_RGB(9,17,13),		COLOR_RGB(15,31,23),	COLOR_RGB(28,58,42),	COLOR_RGB(130,225,165),	COLOR_RGB(58,108,80),	COLOR_RGB(200,255,215),	COLOR_RGB(160,232,182),	COLOR_RGB(92,150,112),	COLOR_RGB(98,186,128),	COLOR_RGB(7,15,10),	COLOR_RGB(19,36,28),	COLOR_RGB(255,176,0) },
};

// The 16 colours a far end can pick with <Esc>[..m (VT100.hpp) - 30-37 / 40-47 are the first 8,
// 90-97 / 100-107 (and bright 30-37) the second. A character that picks none gets the skin's cText.
//
// Cyan is drawn in the Terminus orange (TERMINUS in the title bar art) - Rival's signon asks for
// cyan for its highlights (R I V A L). Put COLOR_RGB(17,168,205) / (41,184,219) back for true cyan.
//
#define VT_COLOUR_ACCENT				COLOR_RGB(255,180,34)

static const COLORREF			tsVTColours[16] = {
	COLOR_RGB(12,12,12),	COLOR_RGB(205,49,49),	COLOR_RGB(13,188,121),	COLOR_RGB(229,229,16),		// Black, Red, Green, Yellow
	COLOR_RGB(36,114,200),	COLOR_RGB(188,63,188),	VT_COLOUR_ACCENT,		COLOR_RGB(204,204,204),		// Blue, Magenta, Cyan (orange), White
	COLOR_RGB(118,118,118),	COLOR_RGB(241,76,76),	COLOR_RGB(35,209,139),	COLOR_RGB(245,245,67),		// Bright ..
	COLOR_RGB(59,142,234),	COLOR_RGB(214,112,214),	VT_COLOUR_ACCENT,		COLOR_RGB(242,242,242),
};

#define CANVAS_SKINS					(sizeof(tsCanvasSkins) / sizeof(tsCanvasSkins[0]))
#define CANVAS_SKIN						0					// The one Terminus starts with until one is picked (index into tsCanvasSkins)
#define REG_CANVAS_SKIN					"CanvasSkin"		// Registry: the skin picked last (+ 1)
																// Skin menu: IDM_SKIN_TEAL + n is tsCanvasSkins[n] - keep the menu in the table's order


// *** D E F I N E S ******************************************************************************

#define CANVAS_WIN_MAX					16					// Session windows on the Canvas

#define SESSION_VIEW_TERM				0					// Terminal (ASCII)
#define SESSION_VIEW_HEX				1					// Binary (Hex)

#define CANVAS_BAR_H					(BarH())			// The bar along the top - RES_TITLEBAR's height (read from the art)
#define TITLEBAR_TEXT_X					204					// Right of the art's logo / TERMINUS box (its divider is at 190)
#define SESSION_TITLE_H					28					// Session window: title bar
#define SESSION_INFO_H					24					// Session window: port settings strip
#define SESSION_STATUS_H				22					// Session window: status line
#define SESSION_INPUT_H					24					// Session window: input line, above the status line
#define SESSION_INPUT_MAX				512					// Longest line that can be typed
#define SESSION_INPUT_EOL				"\r\n"				// Enter sends the line followed by this
#define SESSION_EDGE					6					// Grab width for a resize
#define SESSION_MIN_W					340
#define SESSION_MIN_H					200
#define SETUP_W							30					// Session window: the Setup button, left of the tabs
#define SESSION_SCROLL_W				12					// Session window: vertical scroll bar, right of the data
#define SESSION_WHEEL_ROWS				3					// Lines (TERM) / rows (HEX) per wheel notch
#define TAB_W							50					// TERM / HEX tabs in the title bar
#define CLOSE_W							26					// The close box, far right of the title bar
#define CLOSE_MARGIN					8					// Right of the close box
#define BTN_GAP							4					// Between Minimize, Maximize and Close
#define CLOSE_LEFT(R)					((R).right - CLOSE_MARGIN - CLOSE_W)			// Title bar buttons, right to left: Close ...
#define MAX_LEFT(R)						(CLOSE_LEFT(R) - BTN_GAP - CLOSE_W)				// ... Maximize / Restore ...
#define MIN_LEFT(R)						(MAX_LEFT(R) - BTN_GAP - CLOSE_W)				// ... Minimize
#define TABS_MARGIN						(CLOSE_MARGIN + 3 * CLOSE_W + 2 * BTN_GAP + 6)	// Right of the tabs
#define SCRATCH_SIZE					(32 * 1024)			// Most bytes one window shows
#define TERM_MAX_ROWS					200
#define TERM_MAX_COLS					400
#define HEX_PER_ROW						16
#define SESSION_TITLE_MAX				64					// Rename Session
#define SESSION_MARKS_MAX				16					// Marks per window
#define SESSION_MIN_W_BAR				500					// A minimized window's bar


// *** F O R E C A S T ****************************************************************************

class CSession;
class CBuffer;


// *** T Y P E D E F S ****************************************************************************

typedef struct SessionWin_t
{
	CSession*				pSession;							// What it shows
	Rect_t					r;									// Where (Canvas co-ordinates)
	uint8_t					u8View;								// SESSION_VIEW_xxx
	uint16_t				u16Number;							// "SESSION 01"

	// Scrolling - bFollow keeps the newest data in view; scrolled up it holds still
	//
	BOOL					bFollow;
	int64_t					s64Top;								// First line (TERM) / row (HEX) showing, when not following

	// Where each line starts (TERM) - built as data arrives, so any past line can be shown
	//
	uint64_t*				pu64Lines;							// Capture offset of each line's first byte (pu64Lines[0] = 0)
	uint32_t*				pu32LineAttr;						// ... and the colours (VT_ATTR_xxx) it starts in
	VTState_t				tsScanVT;							// Escape sequences, as far as the line index has looked
	uint32_t				u32Lines;
	uint32_t				u32LinesMax;						// Allocated
	CBuffer*				pScan;								// Last CBuffer looked at for line starts ...
	uint64_t				u64ScanNext;						// ... and the capture offset of the next byte to look at
	CBuffer*				pHint;								// Fetch() starts looking here (the view moves a little at a time)

	// The input line at the bottom - typed into while the window is in front, Enter sends it
	//
	char					szInput[SESSION_INPUT_MAX + 1];
	uint32_t				u32InputLen;
	uint64_t				u64SentAt_ms;						// GetTickCount64() of the last send (the prompt flashes)

	// Selection - capture offsets, so it stays on the same bytes as the view scrolls or follows
	//
	BOOL					bSel;
	uint64_t				u64SelA;							// Where the drag started
	uint64_t				u64SelB;							// ... and where it is now (either way round)

	// Where the last frame drew each byte (Ctrl co-ordinates) - mouse -> capture offset
	//
	uint8_t					u8HitView;							// SESSION_VIEW_xxx drawn
	int32_t					s32HitX0;							// TERM: the text column / HEX: the hex column
	int32_t					s32HitY0;							// Top of the first data row
	int32_t					s32HitRows;
	int32_t					s32HitCols;							// TERM: cells per row in pu64Hit
	float					fHitPitch;							// TERM: a character / HEX: a character of the hex column
	int32_t					s32HitXAsc;							// HEX: the ASCII column
	uint64_t				u64HitFirst;						// HEX: offset of the first row drawn
	uint64_t				u64HitEnd;							// HEX: one past the last byte drawn
	uint64_t*				pu64Hit;							// TERM: offset of each cell, rows x s32HitCols (HIT_NONE = empty)
	uint32_t				u32HitMax;							// Allocated cells

	// Right-click menu options
	//
	char					szTitle[SESSION_TITLE_MAX];			// Rename Session ("" - the Connection's name)
	BOOL					bHold;								// Hold Scroll - new data doesn't move the view
	BOOL					bNoTimes;							// The time column is hidden
	BOOL					bInspect;							// The inspector shows with a selection
	BOOL					bBigEndian;							// ... reading big endian first
	uint64_t				u64Marks[SESSION_MARKS_MAX];		// Marked offsets, in the order they were marked
	uint8_t					u8Marks;
	uint8_t					u8InputMode;						// INPUT_MODE_xxx - what the input line is for
	char					szFind[SESSION_INPUT_MAX + 1];		// Last Find (as typed)
	char					szDraft[SESSION_INPUT_MAX + 1];		// The TX line, kept while Find / Name use the input line
	char					szNote[96];							// Shown in the input line for a moment ("COPIED 12 BYTES")
	uint64_t				u64NoteAt_ms;
	BOOL					bMin;								// Minimized to its title bar ...
	Rect_t					rRestore;							// ... and where it goes back to
	BOOL					bMax;								// Maximized - fills the Canvas above the minimized bars ...
	Rect_t					rMaxRestore;						// ... and where it goes back to
	uint64_t				u64RxSeen;							// Minimized bar: the RX count last drawn ...
	uint64_t				u64RxAt_ms;							// ... and when it last changed (it brightens)
	int8_t					s8CkPick;							// Checksum shown in the inspector (0 - none, else tsChecksums[n - 1])
	int8_t					s8CkFor;							// ... the one cached:
	uint64_t				u64CkLo;
	uint64_t				u64CkHi;
	uint64_t				u64CkValue;
} SessionWin_t;

#define INPUT_MODE_TX					0					// Enter sends the line
#define INPUT_MODE_FIND					1					// Enter finds it
#define INPUT_MODE_NAME					2					// Enter renames the window

// Right-click: what was under the mouse (filled on the process Thread, the menu shows on the main Thread)
//
#define CTX_AREA_CANVAS					0
#define CTX_AREA_SESSION				1					// A window's title bar / strips
#define CTX_AREA_DATA					2					// A window's TERM / HEX data

#define CTX_CONNECTIONS_MAX				16

typedef struct CanvasContext_t
{
	uint8_t					u8Area;								// CTX_AREA_xxx
	uint16_t				u16Win;								// The window's u16Number (it may move in the z order before the pick comes back)
	BOOL					bHit;								// u64At is a byte under the mouse
	uint64_t				u64At;
	BOOL					bSel;
	uint8_t					u8View;
	BOOL					bInspect;
	BOOL					bBigEndian;
	BOOL					bFind;								// There's a last Find
	uint8_t					u8Marks;
	uint64_t				u64Marks[SESSION_MARKS_MAX];
	BOOL					bPaused;
	BOOL					bHold;
	BOOL					bOpen;
	BOOL					bLogging;
	BOOL					bTimes;
	BOOL					bCaptureTx;
	BOOL					bMin;
	BOOL					bAnyMin;							// Some window is minimized
	BOOL					bMax;
	int8_t					s8CkPick;							// The window's checksum (0 - none)
	int32_t					s32Skin;
	uint8_t					u8Conns;
	char					szConns[CTX_CONNECTIONS_MAX][64];	// Recent Connections
	char					szName[96];							// The window, for the file dialogs
} CanvasContext_t;

// Right-click menu commands (u32PanelCmdEvent codes - main Thread -> process Thread, data2 = a path or NULL)
//
#define IDM_CTX_FIRST					0x7000
#define IDM_CTX_COPY_TEXT				0x7000
#define IDM_CTX_COPY_HEX				0x7001
#define IDM_CTX_COPY_C					0x7002
#define IDM_CTX_COPY_BASE64				0x7003
#define IDM_CTX_BREAKOUT				0x7004				// Promote (the selection as a new Session)
#define IDM_CTX_BIG_ENDIAN				0x7005
#define IDM_CTX_FIND					0x7006
#define IDM_CTX_FIND_NEXT				0x7007
#define IDM_CTX_MARK					0x7008
#define IDM_CTX_MARKS_CLEAR				0x7009
#define IDM_CTX_CLEAR					0x700A
#define IDM_CTX_PAUSE					0x700B
#define IDM_CTX_HOLD					0x700C
#define IDM_CTX_SAVE_SEL				0x700D				// data2 = path
#define IDM_CTX_SAVE_CAPTURE			0x700E				// data2 = path
#define IDM_CTX_VIEW_TERM				0x700F
#define IDM_CTX_VIEW_HEX				0x7010
#define IDM_CTX_RESEND					0x7011
#define IDM_CTX_SELECT_ALL				0x7012
#define IDM_CTX_CONNECT					0x7020				// Connect / Disconnect
#define IDM_CTX_RECONNECT				0x7021
#define IDM_CTX_SETTINGS				0x7022
#define IDM_CTX_RENAME					0x7023
#define IDM_CTX_DUPLICATE				0x7024
#define IDM_CTX_LOG						0x7025				// data2 = path (start) / NULL (stop)
#define IDM_CTX_TIMES					0x7026
#define IDM_CTX_CAPTURE_TX				0x7027
#define IDM_CTX_MINIMIZE				0x7028				// Minimize / Restore
#define IDM_CTX_CLOSE					0x7029
#define IDM_CTX_MAXIMIZE				0x702A				// Maximize / Restore Size
#define IDM_CTX_NEW_SESSION				0x7030
#define IDM_CTX_OPEN_FILE				0x7031				// data2 = path
#define IDM_CTX_CASCADE					0x7032
#define IDM_CTX_TILE					0x7033
#define IDM_CTX_MIN_ALL					0x7034
#define IDM_CTX_RESTORE_ALL				0x7035
#define IDM_CTX_MARK_JUMP				0x7040				// + mark index
#define IDM_CTX_RECENT					0x7060				// + connection index
#define IDM_CTX_SKIN					0x7080				// + skin index
#define IDM_CTX_OPEN_DATA				0x70A0				// Open Data File (+ IMPORT_xxx), data2 = path
#define IDM_CTX_CHECKSUM				0x70B0				// + the algorithm (tsChecksums[n], Checksum.hpp) - up to 0x70EF
#define IDM_CTX_CHECKSUM_ALL			0x70F0				// Copy every checksum of the selection
#define IDM_CTX_CHECKSUM_OFF			0x70F1
#define IDM_CTX_CHECKSUM_COPY			0x70F2				// Copy the one picked
#define IDM_CTX_LAST					0x70FF

#define HIT_NONE						((uint64_t)-1)
#define INSPECT_MAX						8					// Bytes the inspector turns into numbers
#define INSPECT_ROWS					10					// Most lines in the inspector box

typedef struct TailBlock_t												// One CBuffer that Tail() took bytes from
{
	uint64_t				u64Sequence;						// CBuffer::u64Sequence (odd ones get the shading)
	uint64_t				u64Timestamp_us;					// When it arrived
	uint8_t					u8Dir;								// BUFFER_DIR_RX / TX
} TailBlock_t;


// ************************************************************************************************
// ***                                      CPanelCanvas                                        ***
// ************************************************************************************************

class CPanelCanvas : public CPanel
{
public:		// Public Virtual Functions

							CPanelCanvas(CCtrl* pMyParent);
	virtual				   ~CPanelCanvas();

public:		// Public Functions

	BOOL					Render(CSurface* pDS);

	BOOL					HandleMouseLDown(POINT ptMonitor);
	BOOL					HandleMouseLUp(POINT ptMonitor);
	BOOL					HandleMouseMove(POINT ptMonitor);
	BOOL					HandleKeyDown(KeyTranslation_t tsKey);
	BOOL					HandleChar(KeyTranslation_t tsKey);
	BOOL					HandleMouseRDown(POINT ptMonitor);
	BOOL					HandleMouseRUp(POINT ptMonitor);

	// Right-click menus (PanelCanvasMenu.cpp)
	//
	UINT					ShowContextMenu(HWND hWnd, char** ppszPath);		// Main Thread: the menu for tsCtx, and a file name if the pick needs one
	void					ContextCommand(uint32_t u32Cmd, const char* szPath);	// Process Thread: do it
	void					DoCommand(SessionWin_t* pWin, uint32_t u32Cmd, const char* szPath);	// A pick (or its key) on a window (NULL - the Canvas)
	UINT					AskFile(HWND hWnd, UINT u32Cmd, const char* szName, BOOL bLogging, char** ppszPath);	// Main Thread: the file dialog a pick needs
	UINT					FileMenu(HWND hWnd, UINT u32Item, char** ppszPath);	// Main Thread: File > Open Data File / Save Capture / Save Selection
	void					FrontCommand(uint32_t u32Cmd, const char* szPath);	// Process Thread: a File menu command on the front window
	SessionWin_t*			OpenDataFile(const char* szSpec, uint8_t u8Format);	// The file as a Session of its own (Import.cpp reads it)
	void					MinimizeAll(BOOL bMin);
	void					SetMinimized(SessionWin_t* pWin, BOOL bMin);
	void					SetMaximized(SessionWin_t* pWin, BOOL bMax);
	Rect_t					MaxRect(void);										// Where a maximized window goes
	SessionWin_t*			BreakOutSelection(SessionWin_t* pWin);				// The selected bytes as their own Session (a snapshot port), in a new window

	SessionWin_t*			AddWindow(CSession* pSession, uint8_t u8View);
	void					Cascade(void);
	void					Tile(void);
	void					NextWindow(void);									// The back one comes to the front
	void					ToggleView(void);									// Front window: TERM <-> HEX
	void					SetSkin(int32_t s32NewSkin);
	void					CloseSession(CSession* pSession);					// Close box: close its port, drop the Session and its window
	void					PortChanged(CSession* pSession);					// The Session was reopened on a new CPort - start its window over
	int32_t					RestoreSessions(void);								// Reopen what the .terminus file remembered
	static void				CollectSessions(void);								// What's open, for the .terminus file
	void					SetView(SessionWin_t* pWin, uint8_t u8NewView);		// TERM / HEX, keeping a scrolled view on the same data						// tsCanvasSkins[s32NewSkin]

	int32_t					s32Skin;											// The skin showing

public:		// Public Variables

	static CPanelCanvas*	pInstance;

	SessionWin_t			tsWin[CANVAS_WIN_MAX];				// Back to front (the last one is on top)
	uint8_t					u8Wins;

private:	// Private Functions

	void					SyncSessions(void);
	void					BringToFront(int32_t s32Index);
	int32_t					WindowAt(POINT pt);
	int32_t					EdgeAt(SessionWin_t* pWin, POINT pt);
	void					SetEdgeCursor(int32_t s32Edge);
	Rect_t					Workspace(void);
	int32_t					BarH(void);											// RES_TITLEBAR's height

	void					RenderGrid(CSurface* pDS);
	void					RenderBar(CSurface* pDS);
	void					RenderWindow(CSurface* pDS, SessionWin_t* pWin, BOOL bFront);
	void					RenderTerm(CSurface* pDS, SessionWin_t* pWin, Rect_t rBody);
	void					RenderHex(CSurface* pDS, SessionWin_t* pWin, Rect_t rBody);
	void					RenderCorners(CSurface* pDS, Rect_t r, int32_t s32Len, CPen* pPen);
	uint32_t				Tail(SessionWin_t* pWin, uint32_t u32Max, uint64_t* pu64Total);
	uint32_t				Fetch(SessionWin_t* pWin, uint64_t u64Start, uint32_t u32Max);
	uint64_t				TotalBytes(SessionWin_t* pWin);
	void					IndexLines(SessionWin_t* pWin);
	void					FreeWindow(SessionWin_t* pWin);

	// Selection (copy / inspect)
	//
	BOOL					HitByte(SessionWin_t* pWin, POINT pt, uint64_t* pu64Offset);	// Mouse -> capture offset (nearest on the row)
	BOOL					SelRange(SessionWin_t* pWin, uint64_t* pu64Lo, uint64_t* pu64Hi);	// Inclusive
	void					CopySelection(SessionWin_t* pWin);					// Clipboard: TERM text / HEX "01 02 .."
	void					CopyAs(SessionWin_t* pWin, uint32_t u32Format);		// IDM_CTX_COPY_xxx
	BOOL					SetClipboardText(const char* szText, size_t stLen);
	BOOL					FindNext(SessionWin_t* pWin);						// szFind, after the selection (wraps)
	void					ScrollToOffset(SessionWin_t* pWin, uint64_t u64Offset);
	void					ClearCapture(SessionWin_t* pWin);					// Every window on its port starts over
	BOOL					SaveBytes(SessionWin_t* pWin, const char* szSpec, uint64_t u64Lo, uint64_t u64Count);
	void					Note(SessionWin_t* pWin, const char* szFormat, ...);	// A moment's message in the input line
	SessionWin_t*			WinByNumber(uint16_t u16Number);
	void					LayoutMinimized(void);
	void					BuildContext(POINT pt);								// Fill tsCtx for what's under pt
	void					EnterInput(SessionWin_t* pWin);						// Enter on the input line (TX / FIND / NAME)
	int32_t					TimeCols(SessionWin_t* pWin);						// Width of the time column, in characters (0 - hidden)
	void					RenderTime(CSurface* pDS, SessionWin_t* pWin, int32_t x, int32_t y, uint16_t u16Blk, uint64_t* pu64PrevSeq);	// "12:00:00.000" ("TX 12:00.." capturing TX)
	void					RenderMarks(CSurface* pDS, SessionWin_t* pWin);
	BOOL					CellRect(SessionWin_t* pWin, uint64_t u64Offset, Rect_t* pr);	// Where the last frame drew that byte (Ctrl co-ordinates)
	void					RenderMinimized(CSurface* pDS, SessionWin_t* pWin, BOOL bFront);
	BOOL					IsDuplicate(SessionWin_t* pWin);					// Another window (further back) shows the same Session
	void					CloseWindow(SessionWin_t* pWin);					// Close box: just this window if another shows its Session, else CloseSession()
	void					HitTermStart(SessionWin_t* pWin, Rect_t rBody, int32_t x0, int32_t y0, int32_t s32Rows, int32_t s32Cols);
	void					HitTermRow(SessionWin_t* pWin, CSurface* pDS, int32_t s32Row, const uint64_t* pu64Offs, int32_t s32Len, int32_t x, int32_t y);
	void					RenderInspector(CSurface* pDS, SessionWin_t* pWin, Rect_t rBody);
	BOOL					SelChecksum(SessionWin_t* pWin, int32_t s32Alg, uint64_t* pu64Value);	// Over the whole selection (cached for the picked one)

	Rect_t					DataRect(SessionWin_t* pWin);						// Ctrl co-ordinates
	Rect_t					ScrollRect(SessionWin_t* pWin);
	void					ScrollMetrics(SessionWin_t* pWin, int64_t* ps64Total, int64_t* ps64Visible, int64_t* ps64Top);
	void					ScrollBy(SessionWin_t* pWin, int64_t s64Rows);
	void					ScrollTo(SessionWin_t* pWin, int64_t s64Top);
	BOOL					ThumbRect(SessionWin_t* pWin, Rect_t* prThumb);
	void					RenderScroll(CSurface* pDS, SessionWin_t* pWin);
	void					RenderTermFrom(CSurface* pDS, SessionWin_t* pWin, Rect_t rBody);
	void					RenderLine(CSurface* pDS, const char* pszLine, const uint32_t* pu32Attr, int32_t x, int32_t y, uint8_t u8Highlight);
	uint8_t					Highlight(SessionWin_t* pWin);
	BOOL					IsTelnet(SessionWin_t* pWin);						// Its port has Telnet on (the view hides IAC sequences)
	uint32_t				LineAt(SessionWin_t* pWin, uint64_t u64Offset);		// The line (index into pu64Lines) holding a capture offset

public:

	BOOL					HandleMouseWheel(POINT ptMonitor, int16_t s16Delta);

private:
	void					RenderShade(CSurface* pDS, float fX, int32_t y, const uint16_t* pu16Blk, uint32_t u32Count, float fCellW, float fPitch);
	static char*			FormatTime(char* szDest, uint64_t u64UNIX_us);

private:	// Private Variables

	COLORREF				cLine;								// Line work
	COLORREF				cLineDim;
	COLORREF				cLineBright;
	COLORREF				cText;
	COLORREF				cTextDim;
	COLORREF				cTabText;
	COLORREF				cAlert;

	CPen*					pPenLine;
	CPen*					pPenLineDim;
	CPen*					pPenLineBright;
	CPen*					pPenGrid;
	CPen*					pPenCorner;
	CPen*					pPenIcon;
	CPen*					pPenIconHot;
	CBrush*					pBrushBar;
	CBrush*					pBrushIconHot;
	CBrush*					pBrushWin;
	CBrush*					pBrushTitle;
	CBrush*					pBrushTitleFront;
	CBrush*					pBrushTab;
	CBrush*					pBrushAlert;
	CBrush*					pBrushBlock;						// Every other CBuffer's bytes sit on this
	CBrush*					pBrushSel;							// The selection: half way from the window to the Tab colour
	CBrush*					pBrushInspect;						// The inspector's box
	CBrush*					pBrushVT[16];						// tsVTColours, for <Esc>[4xm backgrounds

	int32_t					s32SelDrag;							// Window whose data is being dragged over to select (-1 none)
	BOOL					bSelMoved;							// ... and the drag has left the byte it started on
	int32_t					s32Drag;							// Window being moved / resized (-1 none)
	int32_t					s32DragEdge;						// 0 = move, else the EDGE_xxx bits
	BOOL					bDragThumb;							// s32Drag is dragging its scroll bar's thumb
	int32_t					s32ThumbGrab;						// .. where on the thumb it was grabbed (pixels from its top)
	POINT					ptDragStart;
	Rect_t					rDragStart;

	Rect_t					rBtnCascade;						// Bar buttons (Canvas co-ordinates)
	Rect_t					rBtnTile;

	int32_t					s32CharW;							// Mono font cell
	int32_t					s32CharH;
	float					fCharW;								// Exact advance, for laying out long runs
	uint8_t*				pu8Scratch;							// Tail() lands here: the bytes, oldest first
	uint16_t*				pu16Block;							// ... and for each byte, its index into ptsBlock
	TailBlock_t*			ptsBlock;							// ... and the CBuffers they came from (0 = the newest)

	CanvasContext_t			tsCtx;								// The last right-click
	CBrush*					pBrushTx;							// Behind captured TX bytes
	CPen*					pPenMark;							// Marks

	int32_t					s32BarH;							// BarH(), once the art's loaded
	BOOL					bTiled;								// Last layout was Tile() - re-tile when the Canvas resizes
	int32_t					s32LastW;
	int32_t					s32LastH;
};
// class CPanelCanvas

// PanelCanvas.hpp
