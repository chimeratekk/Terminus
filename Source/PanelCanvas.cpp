// ************************************************************************************************
//
//	Copyright (C) 2026 - Syntactics
//
//	File:		PanelCanvas.cpp
//
//	Author:		A. Jones
//
//	Date:		19 November, 2026
//
//	Brief:		The main area - fills the window. Session windows live on it.
//
//	Notes:		See PanelCanvas.hpp. Everything is teal line work on near black.
//
//				Window rectangles are kept in Canvas (Ctrl) co-ordinates, the same as
//				ptMouseCtrl, and offset by rSurface when drawn.
//
// ************************************************************************************************

// *** I N C L U D E S ****************************************************************************

#include "Project.hpp"
#include "PanelCanvas.hpp"
#include "Monitor.hpp"
#include "Session.hpp"
#include "Connection.hpp"
#include "DialogConnections.hpp"
#include "Checksum.hpp"
#include "Registry.hpp"

#ifdef USE_SDL3
#include <SDL3/SDL.h>
#endif


// *** D E F I N E S ******************************************************************************

#define EDGE_L							0x01
#define EDGE_R							0x02
#define EDGE_T							0x04
#define EDGE_B							0x08



#define KEY_HELD(VK)					((GetKeyState(VK) & 0x8000) != 0)


// *** L O C A L S ********************************************************************************

static char								szTermLines[TERM_MAX_ROWS][TERM_MAX_COLS + 1];	// Render thread only
static uint16_t							u16TermBlocks[TERM_MAX_ROWS][TERM_MAX_COLS];	// ... and which CBuffer each character came from
static uint32_t							u32TermAttrs[TERM_MAX_ROWS][TERM_MAX_COLS];		// ... and its colours (VT_ATTR_xxx)
static uint64_t							u64TermOffs[TERM_MAX_ROWS][TERM_MAX_COLS];		// ... and its capture offset (for selecting)


// ************************************************************************************************
// ***                                       CPanelCanvas                                       ***
// ************************************************************************************************

CPanelCanvas* CPanelCanvas::pInstance = NULL;


// ************************************************************************************************
//
//	Function:	Constructor
//
//	Notes:		OnSizeChanged() (Project.cpp) gives it the whole window
//
// ************************************************************************************************
//
CPanelCanvas::CPanelCanvas(CCtrl* pMyParent) : CPanel(pMyParent, (char*)"PanelCanvas", PANEL_CLASS_VIEW)
{
	CPanelCanvas::pInstance = this;
	CConnection::pfnCollectSessions = CPanelCanvas::CollectSessions;				// Saving the .terminus file remembers what's open

	// Colours - from the skin table at the top of PanelCanvas.hpp
	//
	this->s32Skin = -1;
	this->pBrushBack = NULL;
	this->pBrushWin = this->pBrushTitle = this->pBrushTitleFront = this->pBrushTab = this->pBrushAlert = this->pBrushBlock = NULL;
	this->pBrushSel = this->pBrushInspect = this->pBrushTx = NULL;
	this->pPenMark = NULL;
	ZeroMemory(&this->tsCtx, sizeof(this->tsCtx));
	this->pPenLine = this->pPenLineDim = this->pPenLineBright = this->pPenGrid = this->pPenCorner = NULL;
	{
		DWORD dwSkin = Reg_LoadDWORD(REG_CANVAS_SKIN);								// Saved as skin + 1 (0 - never picked)
		SetSkin(dwSkin ? (int32_t)dwSkin - 1 : CANVAS_SKIN);
	}

	this->pPenIcon			= CPen::New(PS_SOLID, 1.0f, COLOR_RGB(235, 235, 235));		// Title bar icons
	this->pPenIconHot		= CPen::New(PS_SOLID, 1.0f, COLOR_RGB(255, 168, 0));		// The art's orange
	this->pBrushBar			= CBrush::New(COLOR_RGB(60, 60, 60));						// RES_TITLEBAR's grey
	this->pBrushIconHot		= CBrush::New(COLOR_RGB(78, 78, 78));
	for (int32_t c = 0; c < 16; ++c)
		this->pBrushVT[c]	= CBrush::New(tsVTColours[c]);						// <Esc>[4xm backgrounds

	this->u8Wins = 0;
	ZeroMemory(this->tsWin, sizeof(this->tsWin));

	this->s32Drag = -1;
	this->s32SelDrag = -1;
	this->s32BarH = 0;
	this->bSelMoved = FALSE;
	this->s32DragEdge = 0;
	this->bDragThumb = FALSE;
	this->s32ThumbGrab = 0;
	this->ptDragStart = { 0, 0 };
	ZeroMemory(&this->rDragStart, sizeof(this->rDragStart));
	ZeroMemory(&this->rBtnCascade, sizeof(this->rBtnCascade));
	ZeroMemory(&this->rBtnTile, sizeof(this->rBtnTile));

	this->bTiled = FALSE;
	this->s32LastW = 0;
	this->s32LastH = 0;

	this->s32CharW = 0;
	this->s32CharH = 0;
	this->fCharW = 0.0f;
	this->pu8Scratch = (uint8_t*)malloc(SCRATCH_SIZE);
	this->pu16Block = (uint16_t*)malloc(SCRATCH_SIZE * sizeof(uint16_t));
	this->ptsBlock = (TailBlock_t*)malloc(SCRATCH_SIZE * sizeof(TailBlock_t));		// A CBuffer is at least 1 byte
}
// CPanelCanvas()


// ************************************************************************************************
//
//	Function:	Destructor
//
// ************************************************************************************************
//
CPanelCanvas::~CPanelCanvas()
{
	while (u8Wins)
		FreeWindow(&tsWin[--u8Wins]);

	free(pu8Scratch);
	free(pu16Block);
	free(ptsBlock);
	for (int32_t c = 0; c < 16; ++c)
		delete pBrushVT[c];

	if (CPanelCanvas::pInstance == this)
		CPanelCanvas::pInstance = NULL;
}
// ~CPanelCanvas()


// ************************************************************************************************
//
//	Function:	AddWindow
//
//	Usage:		Put a window for pSession on the Canvas (on top)
//
//	Params:		pSession	- What it shows
//				u8View		- SESSION_VIEW_TERM / SESSION_VIEW_HEX
//
//	Returns:	The window, NULL when the Canvas is full
//
//	Notes:		It lands cascaded from the last one
//
// ************************************************************************************************
//
SessionWin_t* CPanelCanvas::AddWindow(CSession* pSession, uint8_t u8View)
{
	SessionWin_t*	pWin;
	Rect_t			rWS = Workspace();
	int32_t			s32W = MAX((int32_t)SESSION_MIN_W, WIDTH(rWS) * 3 / 5);
	int32_t			s32H = MAX((int32_t)SESSION_MIN_H, HEIGHT(rWS) * 3 / 5);
	int32_t			s32Step = 30 * (u8Wins % 8);
	uint16_t		u16Number = 1;
	uint8_t			n;

	if (u8Wins >= CANVAS_WIN_MAX)
		return NULL;

	for (n = 0; n < u8Wins; ++n)
		u16Number = MAX(u16Number, (uint16_t)(tsWin[n].u16Number + 1));

	pWin = &tsWin[u8Wins++];
	ZeroMemory(pWin, sizeof(SessionWin_t));
	pWin->bFollow = TRUE;
	pWin->bInspect = TRUE;
	pWin->pSession = pSession;
	pWin->u8View = u8View;
	pWin->u16Number = u16Number;
	pWin->r = UI_RectSet(rWS.left + 16 + s32Step, rWS.top + 16 + s32Step, rWS.left + 16 + s32Step + s32W, rWS.top + 16 + s32Step + s32H);

	return pWin;
}
// AddWindow()


// ************************************************************************************************
//
//	Function:	SyncSessions
//
//	Usage:		Each Session is one window on the Canvas: drop windows whose Session is gone,
//				add one (TERM view) for a new Session, then re-tile
//
// ************************************************************************************************
//
void CPanelCanvas::SyncSessions(void)
{
	CSession*	pS;
	BOOL		bFound;
	BOOL		bAdded = FALSE;
	uint8_t		n;

	// Gone?
	//
	n = 0;
	while (n < u8Wins)
	{
		bFound = FALSE;
		for (pS = CSession::pSessions; pS && !bFound; pS = pS->pNext)
			bFound = (pS == tsWin[n].pSession);
		if (bFound)
			++n;
		else
		{
			FreeWindow(&tsWin[n]);
			memmove(&tsWin[n], &tsWin[n + 1], (u8Wins - n - 1) * sizeof(SessionWin_t));
			--u8Wins;
			s32Drag = -1;
		}
	}

	// New?
	//
	for (pS = CSession::pSessions; pS; pS = pS->pNext)
	{
		bFound = FALSE;
		for (n = 0; (n < u8Wins) && !bFound; ++n)
			bFound = (tsWin[n].pSession == pS);
		if (!bFound && (WIDTH(rSurface) > 0))
		{
			AddWindow(pS, SESSION_VIEW_TERM);										// One window per Session
			bAdded = TRUE;
		}
	}

	if (bAdded)
		Tile();
}
// SyncSessions()


// ************************************************************************************************
//
//	Function:	Workspace
//
//	Usage:		The Canvas below the bar (Ctrl co-ordinates)
//
// ************************************************************************************************
//
Rect_t CPanelCanvas::Workspace(void)
{
	return UI_RectSet(0, CANVAS_BAR_H, WIDTH(rSurface), HEIGHT(rSurface));
}
// Workspace()


int32_t CPanelCanvas::BarH(void)
{
	if (s32BarH <= 0)																// Andrew's art sets it - 48 now, 32 before
	{
		CResource* pRes = CResource::GetResource((uint16_t)RES_TITLEBAR);
		s32BarH = (pRes && (pRes->h > 0)) ? pRes->h : 32;
	}
	return s32BarH;
}
// BarH()


// ************************************************************************************************
//
//	Function:	Cascade / Tile
//
// ************************************************************************************************
//
void CPanelCanvas::Cascade(void)
{
	bTiled = FALSE;

	Rect_t		rWS = Workspace();
	int32_t		s32W = MAX((int32_t)SESSION_MIN_W, WIDTH(rWS) * 3 / 5);
	int32_t		s32H = MAX((int32_t)SESSION_MIN_H, HEIGHT(rWS) * 3 / 5);
	int32_t		s32Step;
	uint8_t		n;
	int32_t		k = 0;

	for (n = 0; n < u8Wins; ++n)
	{
		if (tsWin[n].bMin)																// Minimized ones stay along the bottom
			continue;
		s32Step = 30 * (k++ % 10);
		tsWin[n].bMax = FALSE;
		tsWin[n].r = UI_RectSet(rWS.left + 16 + s32Step, rWS.top + 16 + s32Step, rWS.left + 16 + s32Step + s32W, rWS.top + 16 + s32Step + s32H);
	}
	LayoutMinimized();
}
// Cascade()


void CPanelCanvas::Tile(void)
{
	bTiled = TRUE;

	Rect_t		rWS = Workspace();
	int32_t		s32Gap = 10;
	int32_t		s32Cols;
	int32_t		s32Rows;
	int32_t		s32W;
	int32_t		s32H;
	int32_t		x;
	int32_t		y;
	uint8_t		n;
	int32_t		s32Open = 0;													// Not minimized
	int32_t		k = 0;

	for (n = 0; n < u8Wins; ++n)
		s32Open += tsWin[n].bMin ? 0 : 1;
	if (s32Open == 0)
	{
		LayoutMinimized();
		return;
	}
	if (s32Open < (int32_t)u8Wins)
		rWS.bottom -= SESSION_TITLE_H + 2 * s32Gap;										// Room for the minimized bars

	s32Cols = 1;
	while (s32Cols * s32Cols < s32Open)
		++s32Cols;
	s32Rows = (s32Open + s32Cols - 1) / s32Cols;

	s32W = (WIDTH(rWS) - s32Gap * (s32Cols + 1)) / s32Cols;
	s32H = (HEIGHT(rWS) - s32Gap * (s32Rows + 1)) / s32Rows;

	for (n = 0; n < u8Wins; ++n)
	{
		if (tsWin[n].bMin)
			continue;
		tsWin[n].bMax = FALSE;
		x = rWS.left + s32Gap + (k % s32Cols) * (s32W + s32Gap);
		y = rWS.top + s32Gap + (k / s32Cols) * (s32H + s32Gap);
		tsWin[n].r = UI_RectSet(x, y, x + s32W, y + s32H);
		++k;
	}
	LayoutMinimized();
}
// Tile()


// ************************************************************************************************
//
//	Function:	BringToFront / WindowAt / EdgeAt
//
// ************************************************************************************************
//
void CPanelCanvas::BringToFront(int32_t s32Index)
{
	SessionWin_t	tsTop;

	if ((s32Index < 0) || (s32Index >= (int32_t)u8Wins - 1))
		return;

	tsTop = tsWin[s32Index];
	memmove(&tsWin[s32Index], &tsWin[s32Index + 1], (u8Wins - s32Index - 1) * sizeof(SessionWin_t));
	tsWin[u8Wins - 1] = tsTop;
}
// BringToFront()


int32_t CPanelCanvas::WindowAt(POINT pt)
{
	int32_t		n;
	Rect_t		r;

	for (n = (int32_t)u8Wins - 1; n >= 0; --n)									// Front first
	{
		r = tsWin[n].r;
		InflateRect(&r, SESSION_EDGE / 2, SESSION_EDGE / 2);					// Edges are a little outside
		if (UI_PtInRect(r, pt))
			return n;
	}

	return -1;
}
// WindowAt()


int32_t CPanelCanvas::EdgeAt(SessionWin_t* pWin, POINT pt)
{
	int32_t		s32Edge = 0;
	Rect_t		r = pWin->r;
	int32_t		e = SESSION_EDGE;

	if (pWin->bMin)																	// A title bar - no resizing
		return 0;

	if ((pt.y >= r.top - e) && (pt.y < r.bottom + e))
	{
		if (abs(pt.x - r.left) <= e)		s32Edge |= EDGE_L;
		if (abs(pt.x - r.right) <= e)		s32Edge |= EDGE_R;
	}
	if ((pt.x >= r.left - e) && (pt.x < r.right + e))
	{
		if (abs(pt.y - r.top) <= e)			s32Edge |= EDGE_T;
		if (abs(pt.y - r.bottom) <= e)		s32Edge |= EDGE_B;
	}

	return s32Edge;
}
// EdgeAt()


void CPanelCanvas::SetEdgeCursor(int32_t s32Edge)
{
	#ifdef USE_SDL3
	static SDL_Cursor*				pCursor[5] = { NULL };
	static const SDL_SystemCursor	eCursor[5] = { SDL_SYSTEM_CURSOR_DEFAULT, SDL_SYSTEM_CURSOR_NWSE_RESIZE, SDL_SYSTEM_CURSOR_NESW_RESIZE, SDL_SYSTEM_CURSOR_EW_RESIZE, SDL_SYSTEM_CURSOR_NS_RESIZE };
	static int						nShown = -1;
	int								n;

	if ((s32Edge == (EDGE_L | EDGE_T)) || (s32Edge == (EDGE_R | EDGE_B)))			n = 1;
	else if ((s32Edge == (EDGE_R | EDGE_T)) || (s32Edge == (EDGE_L | EDGE_B)))		n = 2;
	else if (s32Edge & (EDGE_L | EDGE_R))											n = 3;
	else if (s32Edge & (EDGE_T | EDGE_B))											n = 4;
	else																			n = 0;

	if (n == nShown)
		return;
	if (pCursor[n] == NULL)
		pCursor[n] = SDL_CreateSystemCursor(eCursor[n]);
	if (pCursor[n])
		SDL_SetCursor(pCursor[n]);
	nShown = n;
	#else
	UNUSED(s32Edge);
	#endif
}
// SetEdgeCursor()


// ************************************************************************************************
//
//	Function:	HandleMouseLDown
//
//	Notes:		Bar buttons, then the front-most window under the mouse: its tabs, close,
//				an edge (resize) or anywhere else on it (move from the title, else just front)
//
// ************************************************************************************************
//
BOOL CPanelCanvas::HandleMouseLDown(POINT ptMonitor)
{
	SessionWin_t*	pWin;
	POINT			pt;
	int32_t			n;
	int32_t			x;

	CCtrl::HandleMouseLDown(ptMonitor);
	pt = MonitorToCtrl(ptMonitor);

	if (!IsVisible() || (pt.x < 0) || (pt.y < 0) || (pt.x >= WIDTH(rSurface)) || (pt.y >= HEIGHT(rSurface)))
		return FALSE;

	// The bar
	//
	if (UI_PtInRect(rBtnCascade, pt))	{ Cascade(); return TRUE; }
	if (UI_PtInRect(rBtnTile, pt))		{ Tile(); return TRUE; }

	// A window
	//
	n = WindowAt(pt);
	if (n < 0)
		return TRUE;
	BringToFront(n);
	n = (int32_t)u8Wins - 1;
	pWin = &tsWin[n];

	// Minimized: the close box closes it, anywhere else on the bar (its Restore button too) brings it back
	//
	if (pWin->bMin)
	{
		if ((pt.x >= CLOSE_LEFT(pWin->r)) && (pt.x < pWin->r.right - CLOSE_MARGIN))
			CloseWindow(pWin);
		else
			SetMinimized(pWin, FALSE);
		return TRUE;
	}

	// Scroll bar: drag the thumb, or a page up / down from a click on the track
	//
	if (UI_PtInRect(ScrollRect(pWin), pt) && (pt.x < pWin->r.right - 3))
	{
		Rect_t	rThumb;
		int64_t	s64Total;
		int64_t	s64Visible;
		int64_t	s64Top;

		if (ThumbRect(pWin, &rThumb))
		{
			if (UI_PtInRect(rThumb, pt))
			{
				s32Drag = n;
				s32DragEdge = 0;
				bDragThumb = TRUE;
				s32ThumbGrab = pt.y - rThumb.top;
			}
			else
			{
				ScrollMetrics(pWin, &s64Total, &s64Visible, &s64Top);
				ScrollBy(pWin, (pt.y < rThumb.top) ? -s64Visible : s64Visible);
			}
		}
		return TRUE;
	}

	// Title bar: the TERM / HEX tabs
	//
	if ((pt.y >= pWin->r.top) && (pt.y < pWin->r.top + SESSION_TITLE_H) && (pt.x < pWin->r.right - SESSION_EDGE))
	{
		x = pWin->r.right - TABS_MARGIN;
		if (pt.x >= x)
		{
			if ((pt.x >= CLOSE_LEFT(pWin->r)) && (pt.x < pWin->r.right - CLOSE_MARGIN))
				CloseWindow(pWin);														// Close box
			else if ((pt.x >= MAX_LEFT(pWin->r)) && (pt.x < MAX_LEFT(pWin->r) + CLOSE_W))
				SetMaximized(pWin, !pWin->bMax);										// Maximize / Restore
			else if ((pt.x >= MIN_LEFT(pWin->r)) && (pt.x < MIN_LEFT(pWin->r) + CLOSE_W))
				SetMinimized(pWin, TRUE);												// Minimize
			return TRUE;
		}
		x -= TAB_W;
		if (pt.x >= x)						{ SetView(pWin, SESSION_VIEW_HEX);	return TRUE; }
		x -= TAB_W;
		if (pt.x >= x)						{ SetView(pWin, SESSION_VIEW_TERM);	return TRUE; }
		x -= SETUP_W + 4;
		if (pt.x >= x)																// Setup - the Connections dialog on this Session
		{
			if (g_pDialogConnections && !g_pDialogConnections->IsVisible())
				g_pDialogConnections->OpenFor(pWin->pSession);
			return TRUE;
		}
	}

	// Edge = resize, title = move
	//
	s32DragEdge = EdgeAt(pWin, pt);
	if (s32DragEdge || ((pt.y >= pWin->r.top) && (pt.y < pWin->r.top + SESSION_TITLE_H)))
	{
		s32Drag = n;
		ptDragStart = pt;
		rDragStart = pWin->r;
	}
	else if (UI_PtInRect(DataRect(pWin), pt))										// The data: start a selection (a click in HEX picks one byte, in TERM clears)
	{
		uint64_t u64At;

		if (HitByte(pWin, pt, &u64At))
		{
			s32SelDrag = n;
			bSelMoved = FALSE;
			pWin->u64SelA = pWin->u64SelB = u64At;
			pWin->bSel = (pWin->u8View == SESSION_VIEW_HEX);
		}
		else
			pWin->bSel = FALSE;
	}

	return TRUE;
}
// HandleMouseLDown()


// ************************************************************************************************
//
//	Function:	HandleMouseLUp
//
// ************************************************************************************************
//
BOOL CPanelCanvas::HandleMouseLUp(POINT ptMonitor)
{
	BOOL bWasDragging = (s32Drag >= 0) || (s32SelDrag >= 0);

	CCtrl::HandleMouseLUp(ptMonitor);

	s32SelDrag = -1;
	s32Drag = -1;
	s32DragEdge = 0;
	bDragThumb = FALSE;

	return bWasDragging;
}
// HandleMouseLUp()


// ************************************************************************************************
//
//	Function:	HandleMouseMove
//
//	Notes:		Moving keeps at least the title bar on the Canvas; resizing keeps SESSION_MIN_W x H
//
// ************************************************************************************************
//
BOOL CPanelCanvas::HandleMouseMove(POINT ptMonitor)
{
	SessionWin_t*	pWin;
	Rect_t			r;
	Rect_t			rWS = Workspace();
	POINT			pt;
	int32_t			dx;
	int32_t			dy;
	int32_t			n;

	CCtrl::HandleMouseMove(ptMonitor);
	pt = MonitorToCtrl(ptMonitor);

	// Selecting: the end follows the mouse; off the top / bottom of the data it scrolls
	//
	if ((s32Drag < 0) && (s32SelDrag >= 0) && (s32SelDrag < (int32_t)u8Wins))
	{
		uint64_t	u64At;
		Rect_t		rData;

		pWin = &tsWin[s32SelDrag];
		rData = DataRect(pWin);
		if (pt.y < rData.top)
			ScrollBy(pWin, -1);
		else if (pt.y >= rData.bottom)
			ScrollBy(pWin, 1);
		if (HitByte(pWin, pt, &u64At) && (u64At != pWin->u64SelB))
		{
			pWin->u64SelB = u64At;
			bSelMoved = TRUE;
		}
		if (bSelMoved)
			pWin->bSel = TRUE;
		return TRUE;
	}

	// Not dragging: show what a press would do
	//
	if ((s32Drag < 0) || (s32Drag >= (int32_t)u8Wins))
	{
		n = WindowAt(pt);
		SetEdgeCursor((n >= 0) ? EdgeAt(&tsWin[n], pt) : 0);
		return FALSE;
	}

	pWin = &tsWin[s32Drag];

	// Dragging a scroll bar's thumb
	//
	if (bDragThumb)
	{
		Rect_t	rTrack = ScrollRect(pWin);
		Rect_t	rThumb;
		int64_t	s64Total;
		int64_t	s64Visible;
		int64_t	s64Top;
		int32_t	s32Room;

		if (ThumbRect(pWin, &rThumb))
		{
			ScrollMetrics(pWin, &s64Total, &s64Visible, &s64Top);
			s32Room = MAX(1, HEIGHT(rTrack) - HEIGHT(rThumb));
			ScrollTo(pWin, (int64_t)(pt.y - s32ThumbGrab - rTrack.top) * (s64Total - s64Visible) / s32Room);
		}
		return TRUE;
	}

	dx = pt.x - ptDragStart.x;
	dy = pt.y - ptDragStart.y;
	r = rDragStart;

	if (s32DragEdge == 0)															// Move
	{
		dx = LIMIT(dx, rWS.left + 40 - r.right, rWS.right - 40 - r.left);
		dy = LIMIT(dy, rWS.top - r.top, rWS.bottom - SESSION_TITLE_H - r.top);
		pWin->r = UI_RectOffset(r, dx, dy);
	}
	else																			// Resize
	{
		if (s32DragEdge & EDGE_L)	r.left = MIN(r.left + dx, r.right - SESSION_MIN_W);
		if (s32DragEdge & EDGE_R)	r.right = MAX(r.right + dx, r.left + SESSION_MIN_W);
		if (s32DragEdge & EDGE_T)	r.top = LIMIT(r.top + dy, rWS.top, r.bottom - SESSION_MIN_H);
		if (s32DragEdge & EDGE_B)	r.bottom = MAX(r.bottom + dy, r.top + SESSION_MIN_H);
		pWin->r = r;
	}

	SetEdgeCursor(s32DragEdge);
	bTiled = FALSE;																	// Hand placed now
	pWin->bMax = FALSE;																// ... so not maximized any more

	return TRUE;
}
// HandleMouseMove()


// ************************************************************************************************
//
//	Function:	HandleKeyDown
//
// ************************************************************************************************
//
BOOL CPanelCanvas::HandleKeyDown(KeyTranslation_t tsKey)
{
	BOOL bCtrlShift = KEY_HELD(VK_CONTROL) && KEY_HELD(VK_SHIFT);

	if ((tsKey.vkCode == VK_TAB) && KEY_HELD(VK_CONTROL))	{ NextWindow(); return TRUE; }
	if (tsKey.vkCode == VK_TAB)								{ ToggleView(); return TRUE; }
	if (bCtrlShift && (tsKey.vkCode == 'C'))				{ Cascade(); return TRUE; }
	if (bCtrlShift && (tsKey.vkCode == 'T'))				{ Tile(); return TRUE; }
	if (bCtrlShift && (tsKey.vkCode == 'K'))				{ SetSkin((s32Skin + 1) % (int32_t)CANVAS_SKINS); return TRUE; }
	if ((tsKey.vkCode == VK_F3) && u8Wins)					{ FindNext(&tsWin[u8Wins - 1]); return TRUE; }

	// Scroll the front window: Page Up / Down, Up / Down a line, Home (oldest), End (newest - follows again)
	//
	if (u8Wins)
	{
		SessionWin_t*	pFront = &tsWin[u8Wins - 1];
		int64_t			s64Total;
		int64_t			s64Visible;
		int64_t			s64Top;

		ScrollMetrics(pFront, &s64Total, &s64Visible, &s64Top);
		switch (tsKey.vkCode)
		{
			case VK_PRIOR:	ScrollBy(pFront, -MAX(1, s64Visible - 1));	return TRUE;
			case VK_NEXT:	ScrollBy(pFront, MAX(1, s64Visible - 1));	return TRUE;
			case VK_UP:		ScrollBy(pFront, -1);						return TRUE;
			case VK_DOWN:	ScrollBy(pFront, 1);						return TRUE;
			case VK_HOME:	ScrollTo(pFront, 0);						return TRUE;
			case VK_END:	ScrollTo(pFront, s64Total);					return TRUE;
		}
	}

	return CCtrl::HandleKeyDown(tsKey);
}
// HandleKeyDown()


// ************************************************************************************************
//
//	Function:	HandleChar
//
//	Usage:		Typing goes into the front window's input line: printable characters are added,
//				Backspace takes one off, Esc clears it, Ctrl+V pastes, Enter sends it
//				(followed by SESSION_INPUT_EOL) out of the Session's port
//
// ************************************************************************************************
//
BOOL CPanelCanvas::HandleChar(KeyTranslation_t tsKey)
{
	SessionWin_t*	pWin;
	WORD			wChar = tsKey.wScanCode;

	if ((u8Wins == 0) || (g_pDialogConnections && g_pDialogConnections->IsVisible()))
		return CCtrl::HandleChar(tsKey);

	pWin = &tsWin[u8Wins - 1];
	switch (wChar)
	{
		case '\r':														// Enter - send the line / find / rename (EnterInput)
			EnterInput(pWin);
			return TRUE;

		case 8:															// Backspace
			if (pWin->u32InputLen)
				pWin->szInput[--pWin->u32InputLen] = 0;
			return TRUE;

		case 27:														// Esc - Find / Name go back to TX, then the selection goes, then the line
			if (pWin->u8InputMode != INPUT_MODE_TX)
			{
				pWin->u8InputMode = INPUT_MODE_TX;
				StringCopy(pWin->szInput, pWin->szDraft);						// What was being typed before
				pWin->u32InputLen = (uint32_t)strlen(pWin->szInput);
			}
			else if (pWin->bSel)
				pWin->bSel = FALSE;
			else
			{
				pWin->u32InputLen = 0;
				pWin->szInput[0] = 0;
			}
			return TRUE;

		case 6:															// Ctrl+F - Find
			DoCommand(pWin, IDM_CTX_FIND, NULL);
			return TRUE;

		case 1:															// Ctrl+A - select everything captured
			DoCommand(pWin, IDM_CTX_SELECT_ALL, NULL);
			return TRUE;

		case 3:															// Ctrl+C - copy the selection
			CopySelection(pWin);
			return TRUE;

		case 22:														// Ctrl+V - paste (first line only)
			if (OpenClipboard(NULL))
			{
				HANDLE hData = GetClipboardData(CF_TEXT);
				const char* psz = hData ? (const char*)GlobalLock(hData) : NULL;

				if (psz)
				{
					while (*psz && (*psz != '\r') && (*psz != '\n') && (pWin->u32InputLen < SESSION_INPUT_MAX))
					{
						pWin->szInput[pWin->u32InputLen++] = (*psz == '\t') ? ' ' : *psz;
						++psz;
					}
					pWin->szInput[pWin->u32InputLen] = 0;
					GlobalUnlock(hData);
				}
				CloseClipboard();
			}
			return TRUE;

		default:
			if ((wChar >= ' ') && (wChar <= '~'))
			{
				if (pWin->u32InputLen < SESSION_INPUT_MAX)
				{
					pWin->szInput[pWin->u32InputLen++] = (char)wChar;
					pWin->szInput[pWin->u32InputLen] = 0;
				}
				return TRUE;
			}
			break;
	}

	return CCtrl::HandleChar(tsKey);
}
// HandleChar()


// ************************************************************************************************
//
//	Function:	SetSkin
//
//	Usage:		Colour the Canvas with one of tsCanvasSkins (PanelCanvas.hpp)
//
//	Params:		s32NewSkin	- Index into tsCanvasSkins (out of range = the first)
//
//	Notes:		Makes the Pens and Brushes again (Rival's New() isn't pooled, so the old ones go)
//
// ************************************************************************************************
//
void CPanelCanvas::SetSkin(int32_t s32NewSkin)
{
	const CanvasSkin_t*	pSkin;

	if ((s32NewSkin < 0) || (s32NewSkin >= (int32_t)CANVAS_SKINS))
		s32NewSkin = 0;
	pSkin = &tsCanvasSkins[s32NewSkin];
	s32Skin = s32NewSkin;

	cBack = pSkin->cBack;
	cLine = pSkin->cLine;
	cLineDim = pSkin->cLineDim;
	cLineBright = pSkin->cLineBright;
	cText = pSkin->cText;
	cTextDim = pSkin->cTextDim;
	cTabText = pSkin->cTabText;
	cAlert = pSkin->cAlert;

	delete pBrushBack;			pBrushBack = CBrush::New(pSkin->cBack);
	delete pBrushWin;			pBrushWin = CBrush::New(pSkin->cWindow);
	delete pBrushTitle;			pBrushTitle = CBrush::New(pSkin->cTitle);
	delete pBrushTitleFront;	pBrushTitleFront = CBrush::New(pSkin->cTitleFront);
	delete pBrushTab;			pBrushTab = CBrush::New(pSkin->cTab);
	{
		COLORREF a = pSkin->cWindow;
		COLORREF b = pSkin->cTab;
		delete pBrushSel;		pBrushSel = CBrush::New(COLOR_RGB(((a & 0xFF) + (b & 0xFF)) / 2, (((a >> 8) & 0xFF) + ((b >> 8) & 0xFF)) / 2, (((a >> 16) & 0xFF) + ((b >> 16) & 0xFF)) / 2));
		delete pBrushInspect;	pBrushInspect = CBrush::New(pSkin->cTitle);
		b = VT_COLOUR_ACCENT;																// Captured TX: a quarter of the way to the orange
		delete pBrushTx;		pBrushTx = CBrush::New(COLOR_RGB(((a & 0xFF) * 3 + (b & 0xFF)) / 4, (((a >> 8) & 0xFF) * 3 + ((b >> 8) & 0xFF)) / 4, (((a >> 16) & 0xFF) * 3 + ((b >> 16) & 0xFF)) / 4));
		if (pPenMark == NULL)
			pPenMark = CPen::New(PS_SOLID, 2.0f, VT_COLOUR_ACCENT);
	}
	delete pBrushAlert;			pBrushAlert = CBrush::New(pSkin->cAlert);
	delete pBrushBlock;			pBrushBlock = CBrush::New(pSkin->cBlock);

	delete pPenLine;			pPenLine = CPen::New(PS_SOLID, 1.0f, pSkin->cLine);
	delete pPenLineDim;			pPenLineDim = CPen::New(PS_SOLID, 1.0f, pSkin->cLineDim);
	delete pPenLineBright;		pPenLineBright = CPen::New(PS_SOLID, 1.0f, pSkin->cLineBright);
	delete pPenGrid;			pPenGrid = CPen::New(PS_SOLID, 1.0f, pSkin->cGrid);
	delete pPenCorner;			pPenCorner = CPen::New(PS_SOLID, 2.0f, pSkin->cLineBright);

	// Remember it, and tick it in the Skin menu
	//
	Reg_SaveDWORD(REG_CANVAS_SKIN, (DWORD)(s32Skin + 1));
	if (g_hWnd && GetMenu(g_hWnd))
		CheckMenuRadioItem(GetMenu(g_hWnd), IDM_SKIN_TEAL, IDM_SKIN_TEAL + (UINT)CANVAS_SKINS - 1, IDM_SKIN_TEAL + (UINT)s32Skin, MF_BYCOMMAND);

	LogPrintf(LOG_INFO, "Canvas skin: %s", pSkin->szName);
}
// SetSkin()


// ************************************************************************************************
//
//	Function:	NextWindow / ToggleView
//
//	Usage:		Window > Next Window (the back one comes to the front), Window > Switch View
//
// ************************************************************************************************
//
void CPanelCanvas::NextWindow(void)
{
	if (u8Wins > 1)
		BringToFront(0);
}
// NextWindow()


void CPanelCanvas::ToggleView(void)
{
	if (u8Wins)
		SetView(&tsWin[u8Wins - 1], tsWin[u8Wins - 1].u8View ^ 1);
}
// ToggleView()


// ************************************************************************************************
//
//	Function:	SetView
//
//	Usage:		Show a window as TERM or HEX
//
//	Notes:		Scrolled back, it stays on the same data: a line's first byte becomes its hex row,
//				a hex row's first byte finds the line it's in
//
// ************************************************************************************************
//
void CPanelCanvas::SetView(SessionWin_t* pWin, uint8_t u8NewView)
{
	uint64_t	u64At;
	int64_t		lo;
	int64_t		hi;
	int64_t		mid;

	if (u8NewView == pWin->u8View)
		return;

	if (!pWin->bFollow && pWin->pu64Lines && pWin->u32Lines)
	{
		if (u8NewView == SESSION_VIEW_HEX)
		{
			u64At = pWin->pu64Lines[LIMIT(pWin->s64Top, 0LL, (int64_t)pWin->u32Lines - 1)];
			pWin->s64Top = (int64_t)(u64At / HEX_PER_ROW);
		}
		else
		{
			u64At = (uint64_t)pWin->s64Top * HEX_PER_ROW;
			lo = 0;
			hi = (int64_t)pWin->u32Lines - 1;
			while (lo < hi)															// The last line starting at or before u64At
			{
				mid = (lo + hi + 1) / 2;
				if (pWin->pu64Lines[mid] <= u64At)
					lo = mid;
				else
					hi = mid - 1;
			}
			pWin->s64Top = lo;
		}
	}

	pWin->u8View = u8NewView;
}
// SetView()

// ************************************************************************************************
//
//	Function:	Tail
//
//	Usage:		Copy the latest bytes the window's Session has captured
//
//	Params:		pWin		- The window
//				u32Max		- At most this many bytes
//				pu64Total	- All the bytes captured so far (the offset of the last byte + 1)
//
//	Returns:	Bytes copied into pu8Scratch (oldest first)
//
//	Notes:		Walks the Port's RX list back from the tail under its lock. For each byte,
//				pu16Block[] says which CBuffer it came from (an index into ptsBlock[],
//				0 = the newest CBuffer), so the views can show when each block arrived.
//
// ************************************************************************************************
//
uint32_t CPanelCanvas::Tail(SessionWin_t* pWin, uint32_t u32Max, uint64_t* pu64Total)
{
	CPort*		pPort = pWin->pSession ? pWin->pSession->pPort : NULL;
	CBuffer*	pB;
	uint32_t	u32Len = 0;
	uint32_t	u32Take;
	uint32_t	u32At;
	uint32_t	u32Blocks = 0;
	uint32_t	n;

	*pu64Total = 0;
	if ((pPort == NULL) || (pu8Scratch == NULL) || (pu16Block == NULL) || (ptsBlock == NULL))
		return 0;
	u32Max = MIN(u32Max, (uint32_t)SCRATCH_SIZE);

	pPort->LockRX();

	if (pPort->pRXTail)
		*pu64Total = pPort->pRXTail->u64Offset + pPort->pRXTail->u64Bytes;

	// Back from the tail, filling from the end
	//
	for (pB = pPort->pRXTail; pB && (u32Len < u32Max); pB = pB->pPrev)
	{
		u32Take = (uint32_t)MIN((uint64_t)(u32Max - u32Len), pB->u64Bytes);
		u32At = u32Max - u32Len - u32Take;
		memcpy(&pu8Scratch[u32At], &pB->pu8Buffer[pB->u64Bytes - u32Take], u32Take);
		for (n = 0; n < u32Take; ++n)
			pu16Block[u32At + n] = (uint16_t)u32Blocks;
		ptsBlock[u32Blocks].u64Sequence = pB->u64Sequence;
		ptsBlock[u32Blocks].u64Timestamp_us = pB->u64Timestamp_us; ptsBlock[u32Blocks].u8Dir = pB->u8Dir;
		++u32Blocks;
		u32Len += u32Take;
	}

	pPort->UnlockRX();

	// Slide it to the front
	//
	if (u32Len < u32Max)
	{
		memmove(pu8Scratch, &pu8Scratch[u32Max - u32Len], u32Len);
		memmove(pu16Block, &pu16Block[u32Max - u32Len], u32Len * sizeof(uint16_t));
	}

	return u32Len;
}
// Tail()


// ************************************************************************************************
//
//	Function:	TotalBytes
//
//	Usage:		Everything the window's Session has captured (the offset of the last byte + 1)
//
// ************************************************************************************************
//
uint64_t CPanelCanvas::TotalBytes(SessionWin_t* pWin)
{
	CPort*		pPort = pWin->pSession ? pWin->pSession->pPort : NULL;
	uint64_t	u64Total = 0;

	if (pPort == NULL)
		return 0;

	pPort->LockRX();
	if (pPort->pRXTail)
		u64Total = pPort->pRXTail->u64Offset + pPort->pRXTail->u64Bytes;
	pPort->UnlockRX();

	return u64Total;
}
// TotalBytes()


// ************************************************************************************************
//
//	Function:	Fetch
//
//	Usage:		Copy captured bytes from any point - for a window that's scrolled back
//
//	Params:		pWin		- The window
//				u64Start	- Capture offset of the first byte wanted
//				u32Max		- At most this many
//
//	Returns:	Bytes copied into pu8Scratch (pu16Block / ptsBlock say which CBuffer each came from)
//
//	Notes:		Starts from pWin->pHint and walks the (doubly linked) RX list to u64Start, so moving
//				the view a little costs a little. The list is only ever added to, so a CBuffer*
//				stays good between frames (if CBuffers are ever freed, pHint and pScan must be
//				reset).
//
// ************************************************************************************************
//
uint32_t CPanelCanvas::Fetch(SessionWin_t* pWin, uint64_t u64Start, uint32_t u32Max)
{
	CPort*		pPort = pWin->pSession ? pWin->pSession->pPort : NULL;
	CBuffer*	pB;
	uint32_t	u32Len = 0;
	uint32_t	u32Take;
	uint32_t	u32Blocks = 0;
	uint32_t	n;
	uint64_t	u64From;

	if ((pPort == NULL) || (pu8Scratch == NULL) || (pu16Block == NULL) || (ptsBlock == NULL))
		return 0;
	u32Max = MIN(u32Max, (uint32_t)SCRATCH_SIZE);

	pPort->LockRX();

	// Find the CBuffer holding u64Start
	//
	pB = pWin->pHint ? pWin->pHint : pPort->pRXHead;
	while (pB && (u64Start < pB->u64Offset))
		pB = pB->pPrev;
	while (pB && (u64Start >= pB->u64Offset + pB->u64Bytes) && pB->pNext)
		pB = pB->pNext;
	pWin->pHint = pB;

	// Copy forward from there
	//
	for (; pB && (u32Len < u32Max); pB = pB->pNext)
	{
		if (u64Start >= pB->u64Offset + pB->u64Bytes)
			continue;
		u64From = (u64Start > pB->u64Offset) ? (u64Start - pB->u64Offset) : 0;
		u32Take = (uint32_t)MIN((uint64_t)(u32Max - u32Len), pB->u64Bytes - u64From);
		memcpy(&pu8Scratch[u32Len], &pB->pu8Buffer[u64From], u32Take);
		for (n = 0; n < u32Take; ++n)
			pu16Block[u32Len + n] = (uint16_t)u32Blocks;
		ptsBlock[u32Blocks].u64Sequence = pB->u64Sequence;
		ptsBlock[u32Blocks].u64Timestamp_us = pB->u64Timestamp_us; ptsBlock[u32Blocks].u8Dir = pB->u8Dir;
		++u32Blocks;
		u32Len += u32Take;
	}

	pPort->UnlockRX();

	return u32Len;
}
// Fetch()


// ************************************************************************************************
//
//	Function:	IndexLines
//
//	Usage:		Note where each new line starts (after every LF) in what's arrived since last time,
//				and the colours it starts in
//
//	Notes:		Every frame - it only looks at new bytes. pu64Lines / pu32LineAttr grow in steps.
//				Every byte goes through tsScanVT, so an <Esc>[..m in one line colours the next.
//
// ************************************************************************************************
//
void CPanelCanvas::IndexLines(SessionWin_t* pWin)
{
	CPort*		pPort = pWin->pSession ? pWin->pSession->pPort : NULL;
	CBuffer*	pB;
	uint64_t	u64At;
	uint64_t	i;
	BOOL		bTelnet = IsTelnet(pWin);

	if (pPort == NULL)
		return;

	if (pWin->pu64Lines == NULL)
	{
		pWin->u32LinesMax = 4096;
		pWin->pu64Lines = (uint64_t*)malloc(pWin->u32LinesMax * sizeof(uint64_t));
		pWin->pu32LineAttr = (uint32_t*)malloc(pWin->u32LinesMax * sizeof(uint32_t));
		if ((pWin->pu64Lines == NULL) || (pWin->pu32LineAttr == NULL))
		{
			FreeWindow(pWin);
			return;
		}
		pWin->pu64Lines[0] = 0;														// The first line starts at the start ...
		pWin->pu32LineAttr[0] = VT_ATTR_DEFAULT;									// ... in no colour
		pWin->u32Lines = 1;
		pWin->pScan = NULL;
		pWin->u64ScanNext = 0;
		VT_Reset(&pWin->tsScanVT, VT_ATTR_DEFAULT);
	}

	pPort->LockRX();

	pB = pWin->pScan ? pWin->pScan : pPort->pRXHead;
	for (; pB; pB = pB->pNext)
	{
		pWin->pScan = pB;
		u64At = pB->u64Offset + pB->u64Bytes;
		if (pWin->u64ScanNext >= u64At)
			continue;																// Done already
		for (i = pWin->u64ScanNext - pB->u64Offset; i < pB->u64Bytes; ++i)
		{
			if (VT_Feed(&pWin->tsScanVT, pB->pu8Buffer[i], bTelnet) != '\n')
				continue;
			if (pWin->u32Lines >= pWin->u32LinesMax)
			{
				uint64_t* pNew = (uint64_t*)realloc(pWin->pu64Lines, (size_t)pWin->u32LinesMax * 2 * sizeof(uint64_t));
				if (pNew == NULL)
					break;
				pWin->pu64Lines = pNew;
				uint32_t* pNewAttr = (uint32_t*)realloc(pWin->pu32LineAttr, (size_t)pWin->u32LinesMax * 2 * sizeof(uint32_t));
				if (pNewAttr == NULL)
					break;
				pWin->pu32LineAttr = pNewAttr;
				pWin->u32LinesMax *= 2;
			}
			pWin->pu32LineAttr[pWin->u32Lines] = pWin->tsScanVT.u32Attr;
			pWin->pu64Lines[pWin->u32Lines++] = pB->u64Offset + i + 1;
		}
		pWin->u64ScanNext = u64At;
	}

	pPort->UnlockRX();
}
// IndexLines()


// ************************************************************************************************
//
//	Function:	FreeWindow
//
//	Usage:		Let go of a window's line index (it's going away)
//
// ************************************************************************************************
//
void CPanelCanvas::FreeWindow(SessionWin_t* pWin)
{
	free(pWin->pu64Lines);
	pWin->pu64Lines = NULL;
	free(pWin->pu64Hit);
	pWin->pu64Hit = NULL;
	pWin->u32HitMax = 0;
	pWin->s32HitRows = 0;
	pWin->bSel = FALSE;
	free(pWin->pu32LineAttr);
	pWin->pu32LineAttr = NULL;
	pWin->u32Lines = 0;
	pWin->u32LinesMax = 0;
	pWin->pScan = NULL;
	pWin->pHint = NULL;
}
// FreeWindow()


// ************************************************************************************************
//
//	Function:	SelRange
//
//	Usage:		The window's selection, lowest and highest capture offsets (both included)
//
//	Returns:	FALSE - nothing selected
//
// ************************************************************************************************
//
BOOL CPanelCanvas::SelRange(SessionWin_t* pWin, uint64_t* pu64Lo, uint64_t* pu64Hi)
{
	if (!pWin->bSel)
		return FALSE;

	*pu64Lo = MIN(pWin->u64SelA, pWin->u64SelB);
	*pu64Hi = MAX(pWin->u64SelA, pWin->u64SelB);
	return TRUE;
}
// SelRange()


// ************************************************************************************************
//
//	Function:	HitTermStart / HitTermRow
//
//	Usage:		TERM rendering tells the window where each character's byte is drawn; HitTermRow
//				also puts the selection behind the row's selected characters
//
// ************************************************************************************************
//
void CPanelCanvas::HitTermStart(SessionWin_t* pWin, Rect_t rBody, int32_t x0, int32_t y0, int32_t s32Rows, int32_t s32Cols)
{
	uint32_t u32Need = (uint32_t)MAX(1, s32Rows) * (uint32_t)MAX(1, s32Cols);

	(void)rBody;
	if (u32Need > pWin->u32HitMax)
	{
		uint64_t* p = (uint64_t*)realloc(pWin->pu64Hit, u32Need * sizeof(uint64_t));
		if (p == NULL)
		{
			pWin->s32HitRows = 0;
			return;
		}
		pWin->pu64Hit = p;
		pWin->u32HitMax = u32Need;
	}
	for (uint32_t i = 0; i < u32Need; ++i)
		pWin->pu64Hit[i] = HIT_NONE;

	pWin->u8HitView = SESSION_VIEW_TERM;
	pWin->s32HitX0 = x0 - rSurface.left;
	pWin->s32HitY0 = y0 - rSurface.top;
	pWin->s32HitRows = s32Rows;
	pWin->s32HitCols = s32Cols;
	pWin->fHitPitch = fCharW;
}

void CPanelCanvas::HitTermRow(SessionWin_t* pWin, CSurface* pDS, int32_t s32Row, const uint64_t* pu64Offs, int32_t s32Len, int32_t x, int32_t y)
{
	uint64_t	u64Lo;
	uint64_t	u64Hi;
	int32_t		c;
	int32_t		s32Run = -1;

	if ((pWin->pu64Hit == NULL) || (s32Row < 0) || (s32Row >= pWin->s32HitRows))
		return;
	s32Len = MIN(s32Len, pWin->s32HitCols);
	memcpy(&pWin->pu64Hit[s32Row * pWin->s32HitCols], pu64Offs, (size_t)MAX(0, s32Len) * sizeof(uint64_t));

	if (!SelRange(pWin, &u64Lo, &u64Hi))
		return;
	for (c = 0; c <= s32Len; ++c)															// Runs of selected characters
	{
		BOOL bIn = (c < s32Len) && (pu64Offs[c] >= u64Lo) && (pu64Offs[c] <= u64Hi);
		if (bIn && (s32Run < 0))
			s32Run = c;
		else if (!bIn && (s32Run >= 0))
		{
			int32_t x0 = x + (int32_t)((float)s32Run * fCharW);
			int32_t x1 = x + (int32_t)((float)c * fCharW + 0.99f);
			UI_FillRect(pDS, x0, y, x1 - x0, s32CharH, pBrushSel);
			s32Run = -1;
		}
	}
}
// HitTermStart() / HitTermRow()


// ************************************************************************************************
//
//	Function:	HitByte
//
//	Usage:		Which byte is under the mouse (as the last frame drew it). Past the end of a row it's
//				the row's last byte; above / below the rows, the first / last row.
//
//	Returns:	FALSE - no bytes there
//
// ************************************************************************************************
//
BOOL CPanelCanvas::HitByte(SessionWin_t* pWin, POINT pt, uint64_t* pu64Offset)
{
	int32_t	s32Row;
	int32_t	s32Col;

	if ((pWin->s32HitRows <= 0) || (s32CharH <= 0))
		return FALSE;

	s32Row = (pt.y < pWin->s32HitY0) ? 0 : (pt.y - pWin->s32HitY0) / s32CharH;
	s32Row = LIMIT(s32Row, 0, pWin->s32HitRows - 1);

	if (pWin->u8HitView == SESSION_VIEW_HEX)
	{
		uint64_t	u64Row = pWin->u64HitFirst + (uint64_t)s32Row * HEX_PER_ROW;
		int32_t		s32Byte;

		if (pWin->u64HitEnd <= pWin->u64HitFirst)
			return FALSE;
		if (pt.x >= pWin->s32HitXAsc - (int32_t)fCharW)											// The ASCII column
			s32Byte = (int32_t)floorf((float)(pt.x - pWin->s32HitXAsc) / fCharW);
		else																					// The hex: "00 01 .. 07  08 .."
		{
			s32Col = (int32_t)floorf((float)(pt.x - pWin->s32HitX0) / pWin->fHitPitch);
			if (s32Col >= 25)
				s32Col -= 1;
			s32Byte = (s32Col < 0) ? 0 : s32Col / 3;
		}
		s32Byte = LIMIT(s32Byte, 0, HEX_PER_ROW - 1);
		*pu64Offset = MIN(u64Row + (uint64_t)s32Byte, pWin->u64HitEnd - 1);
		*pu64Offset = MAX(*pu64Offset, pWin->u64HitFirst);
		return TRUE;
	}

	// TERM: the cell, or the nearest filled one to its left (rows above, if the row is empty)
	//
	if (pWin->pu64Hit == NULL)
		return FALSE;
	s32Col = (int32_t)floorf((float)(pt.x - pWin->s32HitX0) / pWin->fHitPitch);
	s32Col = LIMIT(s32Col, 0, pWin->s32HitCols - 1);
	for (; s32Row >= 0; --s32Row, s32Col = pWin->s32HitCols - 1)
	{
		const uint64_t*	pRow = &pWin->pu64Hit[s32Row * pWin->s32HitCols];
		int32_t			c;

		for (c = s32Col; c >= 0; --c)
			if (pRow[c] != HIT_NONE)
			{
				*pu64Offset = pRow[c];
				return TRUE;
			}
	}
	return FALSE;
}
// HitByte()




// ************************************************************************************************
//
//	Function:	RenderInspector
//
//	Usage:		A box along the bottom of the data while something's selected: where, how many
//				bytes, and (up to INSPECT_MAX bytes) the bytes as numbers, little and big endian -
//
//					1		uint8_t  int8_t  char  binary
//					2		uint16_t int16_t
//					4		uint32_t int32_t float
//					8		uint64_t int64_t double
//					3,5,6,7	unsigned / signed of that many bits
//
// ************************************************************************************************
//
void CPanelCanvas::RenderInspector(CSurface* pDS, SessionWin_t* pWin, Rect_t rBody)
{
	uint64_t	u64Lo;
	uint64_t	u64Hi;
	uint64_t	u64Count;
	uint8_t		u8B[INSPECT_MAX];
	uint32_t	u32Have = 0;
	char		szLine[4][256];
	int32_t		s32Lines = 1;
	int32_t		s32H;
	int32_t		n;
	Rect_t		rBox;

	if (!SelRange(pWin, &u64Lo, &u64Hi))
		return;
	u64Count = u64Hi - u64Lo + 1;
	if (u64Count <= INSPECT_MAX)
		u32Have = Fetch(pWin, u64Lo, (uint32_t)u64Count);
	if (u32Have)
		memcpy(u8B, pu8Scratch, u32Have);

	sprintf_s(szLine[0], sizeof(szLine[0]), "SEL %08llX-%08llX   %llu BYTE%s   Ctrl+C copies   Esc clears", (unsigned long long)u64Lo, (unsigned long long)u64Hi, (unsigned long long)u64Count, (u64Count == 1) ? "" : "S");

	if (u32Have && (u32Have == u64Count))
	{
		uint64_t	u64LE = 0;
		uint64_t	u64BE = 0;
		uint32_t	i;

		for (i = 0; i < u32Have; ++i)
		{
			u64LE |= (uint64_t)u8B[i] << (8 * i);
			u64BE = (u64BE << 8) | u8B[i];
		}

		switch (u32Have)
		{
			case 1:
			{
				char	szBin[9];
				BOOL	bPrint = (u8B[0] >= 32) && (u8B[0] < 127);

				for (i = 0; i < 8; ++i)
					szBin[i] = (u8B[0] & (0x80 >> i)) ? '1' : '0';
				szBin[8] = 0;
				if (bPrint)
					SPrintf(szLine[1], "uint8_t %u   int8_t %d   char '%c'   bin %s   hex 0x%02X", (unsigned)u8B[0], (int)(int8_t)u8B[0], (char)u8B[0], szBin, (unsigned)u8B[0]);
				else
					SPrintf(szLine[1], "uint8_t %u   int8_t %d   bin %s   hex 0x%02X", (unsigned)u8B[0], (int)(int8_t)u8B[0], szBin, (unsigned)u8B[0]);
				s32Lines = 2;
				break;
			}

			case 2:
				SPrintf(szLine[1], "LE  uint16_t %u   int16_t %d   hex 0x%04X", (unsigned)(uint16_t)u64LE, (int)(int16_t)u64LE, (unsigned)(uint16_t)u64LE);
				SPrintf(szLine[2], "BE  uint16_t %u   int16_t %d   hex 0x%04X", (unsigned)(uint16_t)u64BE, (int)(int16_t)u64BE, (unsigned)(uint16_t)u64BE);
				s32Lines = 3;
				break;

			case 4:
			{
				uint32_t	u32LE = (uint32_t)u64LE;
				uint32_t	u32BE = (uint32_t)u64BE;
				float		fLE;
				float		fBE;

				memcpy(&fLE, &u32LE, 4);
				memcpy(&fBE, &u32BE, 4);
				SPrintf(szLine[1], "LE  uint32_t %u   int32_t %d   float %.9g   hex 0x%08X", u32LE, (int32_t)u32LE, (double)fLE, u32LE);
				SPrintf(szLine[2], "BE  uint32_t %u   int32_t %d   float %.9g   hex 0x%08X", u32BE, (int32_t)u32BE, (double)fBE, u32BE);
				s32Lines = 3;
				break;
			}

			case 8:
			{
				double dLE;
				double dBE;

				memcpy(&dLE, &u64LE, 8);
				memcpy(&dBE, &u64BE, 8);
				SPrintf(szLine[1], "LE  uint64_t %llu   int64_t %lld   double %.17g", (unsigned long long)u64LE, (long long)u64LE, dLE);
				SPrintf(szLine[2], "BE  uint64_t %llu   int64_t %lld   double %.17g", (unsigned long long)u64BE, (long long)u64BE, dBE);
				s32Lines = 3;
				break;
			}

			default:																		// 3, 5, 6, 7 - sign extended from the top bit
			{
				uint32_t	u32Bits = u32Have * 8;
				int64_t		s64LE = (int64_t)(u64LE << (64 - u32Bits)) >> (64 - u32Bits);
				int64_t		s64BE = (int64_t)(u64BE << (64 - u32Bits)) >> (64 - u32Bits);

				SPrintf(szLine[1], "LE  uint%u %llu   int%u %lld", u32Bits, (unsigned long long)u64LE, u32Bits, (long long)s64LE);
				SPrintf(szLine[2], "BE  uint%u %llu   int%u %lld", u32Bits, (unsigned long long)u64BE, u32Bits, (long long)s64BE);
				s32Lines = 3;
				break;
			}
		}
	}

	// Big Endian (the right-click toggle) reads first
	//
	if (pWin->bBigEndian && (s32Lines == 3))
	{
		char szSwap[256];
		StringCopy(szSwap, szLine[1]);
		StringCopy(szLine[1], szLine[2]);
		StringCopy(szLine[2], szSwap);
	}

	// The picked checksum (right-click > Checksum), over the whole selection, and its bytes both ways round
	//
	if (pWin->s8CkPick)
	{
		uint64_t	u64Ck;
		char		szVal[40];

		if (SelChecksum(pWin, pWin->s8CkPick - 1, &u64Ck))
		{
			int32_t	s32Bytes = (tsChecksums[pWin->s8CkPick - 1].u8Width + 7) / 8;
			char	szLE[32] = "";
			char	szBE[32] = "";

			for (int32_t b = 0; b < s32Bytes; ++b)
			{
				char szB[4];
				sprintf_s(szB, sizeof(szB), "%02X ", (unsigned)((u64Ck >> (8 * b)) & 0xFF));
				strcat_s(szLE, sizeof(szLE), szB);
				sprintf_s(szB, sizeof(szB), "%02X ", (unsigned)((u64Ck >> (8 * (s32Bytes - 1 - b))) & 0xFF));
				strcat_s(szBE, sizeof(szBE), szB);
			}
			if (s32Bytes > 1)
				sprintf_s(szLine[s32Lines++], sizeof(szLine[0]), "%s %s   LE %s  BE %s", tsChecksums[pWin->s8CkPick - 1].szName, Checksum_Format(szVal, sizeof(szVal), pWin->s8CkPick - 1, u64Ck), szLE, szBE);
			else
				sprintf_s(szLine[s32Lines++], sizeof(szLine[0]), "%s %s", tsChecksums[pWin->s8CkPick - 1].szName, Checksum_Format(szVal, sizeof(szVal), pWin->s8CkPick - 1, u64Ck));
		}
	}
	// Fit the box: a line too wide breaks between its fields (they're three spaces apart),
	// the rest of it indented under the first
	//
	char	szOut[INSPECT_ROWS][256];
	BOOL	bHead[INSPECT_ROWS];
	int32_t	s32Out = 0;
	int32_t	s32Room = MAX(8, (int32_t)((float)(WIDTH(rBody) - 32) / fCharW));		// Characters across

	for (n = 0; (n < s32Lines) && (s32Out < INSPECT_ROWS); ++n)
	{
		const char*	p = szLine[n];
		BOOL		bFirst = TRUE;

		while (*p && (s32Out < INSPECT_ROWS))
		{
			const char*	pCut = NULL;
			const char*	q;
			int32_t		s32Indent = bFirst ? 0 : 4;
			int32_t		s32Fit = MAX(4, s32Room - s32Indent);

			if ((int32_t)strlen(p) <= s32Fit)
				pCut = p + strlen(p);
			else
			{
				for (q = strstr(p, "   "); q && (q - p <= s32Fit); q = strstr(q + 3, "   "))
					pCut = q;
				if (pCut == NULL)
					pCut = p + s32Fit;														// One field wider than the box
			}
			sprintf_s(szOut[s32Out], sizeof(szOut[s32Out]), "%*s%.*s", s32Indent, "", (int)(pCut - p), p);
			bHead[s32Out++] = (n == 0);
			for (p = pCut; *p == ' '; ++p)
				;
			bFirst = FALSE;
		}
	}

	// The box, along the bottom of the data
	//
	s32H = s32Out * s32CharH + 10;
	rBox = UI_RectSet(rBody.left + 6, rBody.bottom - s32H - 6, rBody.right - 6, rBody.bottom - 6);
	if (rBox.top < rBody.top)
		return;
	UI_FillRect(pDS, rBox, pBrushInspect);
	UI_DrawRect(pDS, rBox, pPenLine);
	RenderCorners(pDS, rBox, 8, pPenCorner);
	for (n = 0; n < s32Out; ++n)
		UI_DrawText(pDS, szOut[n], rBox.left + 10, rBox.top + 5 + n * s32CharH, DT_LEFT | DT_TOP | DT_NOPREFIX, bHead[n] ? cTextDim : cLineBright, CFont::pFontMonoNormal);
}
// RenderInspector()


// ************************************************************************************************
//
//	Function:	PortChanged
//
//	Usage:		A Session was reopened on a new CPort (the Connections dialog's Open on a Connection
//				that already has a Session) - its window keeps its place, view and input line, and
//				starts reading the new port's data from the top
//
// ************************************************************************************************
//
void CPanelCanvas::PortChanged(CSession* pSession)
{
	uint8_t n;

	for (n = 0; n < u8Wins; ++n)
		if (tsWin[n].pSession == pSession)
		{
			FreeWindow(&tsWin[n]);
			tsWin[n].u64ScanNext = 0;
			tsWin[n].s64Top = 0;
			tsWin[n].bFollow = TRUE;
			BringToFront(n);
			break;
		}
}
// PortChanged()


// ************************************************************************************************
//
//	Function:	CloseSession
//
//	Usage:		The close box - close the Session's port, take the Session (and the port, if no other
//				Session uses it) off their lists, and the window goes with them
//
// ************************************************************************************************
//
void CPanelCanvas::CloseSession(CSession* pSession)
{
	CSession**	ppS;
	CSession*	pS;
	CPort**		ppP;
	CPort*		pPort;
	BOOL		bShared = FALSE;

	if (pSession == NULL)
		return;
	pPort = pSession->pPort;

	for (ppS = &CSession::pSessions; *ppS; ppS = &(*ppS)->pNext)
		if (*ppS == pSession)
		{
			*ppS = pSession->pNext;
			break;
		}
	for (pS = CSession::pSessions; pS; pS = pS->pNext)
		bShared |= (pS->pPort == pPort);

	LogPrintf(LOG_INFO, "Session closed: %s", pSession->szConnection[0] ? pSession->szConnection : (pPort ? pPort->szPhysicalName : "-"));
	pSession->Close();

	SyncSessions();																// The window goes (before the port, it points into its RX list)
	delete pSession;

	if (pPort && !bShared)
	{
		pPort->Close();
		for (ppP = &CPort::pPorts; *ppP; ppP = &(*ppP)->pNext)
			if (*ppP == pPort)
			{
				*ppP = pPort->pNext;
				break;
			}
		delete pPort;
	}
}
// CloseSession()


// ************************************************************************************************
//
//	Function:	CollectSessions
//
//	Usage:		Fill CConnection::tsSessions with every open window's Session (back to front), so
//				the .terminus file reopens them at the next start
//
//	Notes:		The port's own settings are kept (not the Connection's - it may have changed since),
//				with the Connection's name so the window is titled and highlighted as before
//
// ************************************************************************************************
//
void CPanelCanvas::CollectSessions(void)
{
	CPanelCanvas*	pCanvas = CPanelCanvas::pInstance;
	SessionWin_t*	pWin;
	CPort*			pPort;
	CConnection*	pC;
	uint8_t			n;

	CConnection::ClearSessions();
	if (pCanvas == NULL)
		return;
	CConnection::bTiled = pCanvas->bTiled;

	for (n = 0; (n < pCanvas->u8Wins) && (CConnection::s32Sessions < CONNECTION_SESSIONS_MAX); ++n)
	{
		pWin = &pCanvas->tsWin[n];
		pPort = pWin->pSession ? pWin->pSession->pPort : NULL;
		if ((pPort == NULL) || ((pPort->pSerial == NULL) && (pPort->pSocket == NULL)))
			continue;
		if (pCanvas->IsDuplicate(pWin))													// A second window on a Session - the first one saves it
			continue;

		pC = new CConnection();
		strncpy_s(pC->szName, sizeof(pC->szName), pWin->pSession->szConnection, _TRUNCATE);
		if (pPort->pSerial)
		{
			SerialConfig_t* pCfg = &pPort->pSerial->tsConfig;
			pC->u8Type = CONNECTION_SERIAL;
			strncpy_s(pC->szPort, sizeof(pC->szPort), pCfg->szPort[0] ? pCfg->szPort : pPort->szPhysicalName, _TRUNCATE);
			pC->u32Baud = pCfg->u32Baud;
			pC->cParity = (char)(pCfg->u8Parity ? pCfg->u8Parity : 'N');
			pC->u8DataBits = pCfg->u8DataBits;
			pC->u8StopBits = pCfg->u8StopBits;
			pC->u8Flow = pCfg->u8Flow;
		}
		else
		{
			SocketConfig_t* pCfg = &pPort->pSocket->tsConfig;
			pC->u8Type = CONNECTION_ETHERNET;
			pC->u8SokType = pCfg->u8Type;
			strncpy_s(pC->szAdapter, sizeof(pC->szAdapter), pCfg->szLocalAddress, _TRUNCATE);
			pC->u16LocalPort = pCfg->u16LocalPort;
			strncpy_s(pC->szRemoteAddress, sizeof(pC->szRemoteAddress), pCfg->szRemoteAddress, _TRUNCATE);
			pC->u16RemotePort = pCfg->u16RemotePort;
			pC->bTelnet = (pPort->u32Flags & PORT_FLAG_TELNET) ? TRUE : FALSE;
		}

		SavedSession_t* pS = &CConnection::tsSessions[CConnection::s32Sessions++];
		Rect_t rSave = pWin->bMin ? pWin->rRestore : pWin->r;							// Minimized - where it goes back to
		pS->pSettings = pC;
		pS->x = rSave.left;
		pS->y = rSave.top;
		pS->w = WIDTH(rSave);
		pS->h = HEIGHT(rSave);
		pS->u8View = pWin->u8View;
		strncpy_s(pS->szTitle, sizeof(pS->szTitle), pWin->szTitle, _TRUNCATE);
	}
}
// CollectSessions()


// ************************************************************************************************
//
//	Function:	RestoreSessions
//
//	Usage:		Reopen the Sessions the .terminus file remembered, each in its window as it was
//
//	Returns:	How many windows came back (0 - there were none saved)
//
//	Notes:		A port that won't open now still gets its window (CLOSED), so nothing vanishes
//
// ************************************************************************************************
//
int32_t CPanelCanvas::RestoreSessions(void)
{
	SavedSession_t*	pS;
	CConnection*	pC;
	CSession*		pSession;
	CPort*			pPort;
	SessionWin_t*	pWin;
	int32_t			n;
	int32_t			s32Back = 0;

	for (n = 0; n < CConnection::s32Sessions; ++n)
	{
		pS = &CConnection::tsSessions[n];
		pC = pS->pSettings;
		if (pC == NULL)
			continue;

		if (pC->u8Type == CONNECTION_SERIAL)
		{
			pPort = CPort::CreateSerialPort(pC->szPort, pC->u32Baud, pC->cParity, pC->u8DataBits, pC->u8StopBits);
			if (pPort && pPort->pSerial)
				pPort->pSerial->tsConfig.u8Flow = pC->u8Flow;
		}
		else
		{
			pPort = CPort::CreateSocketPort(pC->u8SokType, pC->szAdapter, pC->u16LocalPort, pC->szRemoteAddress, pC->u16RemotePort);
			if (pPort)
				pPort->EnableTelnet(pC->bTelnet);
		}
		if (pPort == NULL)
			continue;

		pSession = new CSession();
		pSession->pPort = pPort;
		strncpy_s(pSession->szConnection, sizeof(pSession->szConnection), pC->szName, _TRUNCATE);
		if (!pSession->Open())
			LogPrintf(LOG_WARN, "Sessions: '%s' (%s) didn't reopen", pC->szName, pPort->szPhysicalName);

		pWin = AddWindow(pSession, pS->u8View ? SESSION_VIEW_HEX : SESSION_VIEW_TERM);
		if (pWin && (pS->w > 0) && (pS->h > 0))
			pWin->r = UI_RectSet(pS->x, pS->y, pS->x + pS->w, pS->y + pS->h);
		if (pWin)
			strncpy_s(pWin->szTitle, sizeof(pWin->szTitle), pS->szTitle, _TRUNCATE);
		++s32Back;
	}

	bTiled = CConnection::bTiled;													// Tiled re-tiles once the Canvas knows its size
	s32LastW = 0;
	s32LastH = 0;
	if (s32Back)
		LogPrintf(LOG_INFO, "Sessions: %d reopened", (int)s32Back);

	return s32Back;
}
// RestoreSessions()

// ************************************************************************************************
//
//	Function:	DataRect / ScrollRect
//
//	Usage:		Where a window's data goes, and its scroll bar (Ctrl co-ordinates)
//
// ************************************************************************************************
//
Rect_t CPanelCanvas::DataRect(SessionWin_t* pWin)
{
	Rect_t r = pWin->r;

	return UI_RectSet(r.left + 1, r.top + SESSION_TITLE_H + SESSION_INFO_H + 1, r.right - 1 - SESSION_SCROLL_W - 2, r.bottom - SESSION_STATUS_H - SESSION_INPUT_H);
}
// DataRect()


Rect_t CPanelCanvas::ScrollRect(SessionWin_t* pWin)
{
	Rect_t r = pWin->r;

	return UI_RectSet(r.right - 1 - SESSION_SCROLL_W - 1, r.top + SESSION_TITLE_H + SESSION_INFO_H + 3, r.right - 3, r.bottom - SESSION_STATUS_H - SESSION_INPUT_H - 2);
}
// ScrollRect()


// ************************************************************************************************
//
//	Function:	ScrollMetrics
//
//	Usage:		How far a window can scroll, in lines (TERM) or rows (HEX)
//
//	Params:		ps64Total	- All of them
//				ps64Visible	- How many fit
//				ps64Top		- The first one showing (following: as far down as it goes)
//
// ************************************************************************************************
//
void CPanelCanvas::ScrollMetrics(SessionWin_t* pWin, int64_t* ps64Total, int64_t* ps64Visible, int64_t* ps64Top)
{
	Rect_t	rData = DataRect(pWin);
	int64_t	s64Rows = MAX(1, (HEIGHT(rData) - 8) / MAX(1, s32CharH));

	if (pWin->u8View == SESSION_VIEW_HEX)
	{
		*ps64Total = (int64_t)((TotalBytes(pWin) + HEX_PER_ROW - 1) / HEX_PER_ROW);
		*ps64Visible = MAX(1, s64Rows - 1);											// Under the ruler
	}
	else
	{
		*ps64Total = pWin->pu64Lines ? (int64_t)pWin->u32Lines : 1;
		*ps64Visible = s64Rows;
	}

	*ps64Top = pWin->bFollow ? MAX(0, *ps64Total - *ps64Visible) : LIMIT(pWin->s64Top, 0LL, MAX(0, *ps64Total - *ps64Visible));
}
// ScrollMetrics()


// ************************************************************************************************
//
//	Function:	ScrollTo / ScrollBy
//
//	Usage:		Move a window's view. At (or past) the end it follows the new data again.
//
// ************************************************************************************************
//
void CPanelCanvas::ScrollTo(SessionWin_t* pWin, int64_t s64Top)
{
	int64_t	s64Total;
	int64_t	s64Visible;
	int64_t	s64Now;
	int64_t	s64Max;

	ScrollMetrics(pWin, &s64Total, &s64Visible, &s64Now);
	s64Max = MAX(0, s64Total - s64Visible);

	pWin->s64Top = LIMIT(s64Top, 0LL, s64Max);
	pWin->bFollow = !pWin->bHold && (pWin->s64Top >= s64Max);						// Hold Scroll - stays put at the end too
}
// ScrollTo()


void CPanelCanvas::ScrollBy(SessionWin_t* pWin, int64_t s64Rows)
{
	int64_t	s64Total;
	int64_t	s64Visible;
	int64_t	s64Top;

	ScrollMetrics(pWin, &s64Total, &s64Visible, &s64Top);
	ScrollTo(pWin, s64Top + s64Rows);
}
// ScrollBy()


// ************************************************************************************************
//
//	Function:	ThumbRect
//
//	Usage:		Where the scroll bar's thumb is (Ctrl co-ordinates)
//
//	Returns:	FALSE when everything fits (no thumb)
//
// ************************************************************************************************
//
BOOL CPanelCanvas::ThumbRect(SessionWin_t* pWin, Rect_t* prThumb)
{
	Rect_t	rTrack = ScrollRect(pWin);
	int64_t	s64Total;
	int64_t	s64Visible;
	int64_t	s64Top;
	int32_t	s32H = HEIGHT(rTrack);
	int32_t	s32Thumb;
	int32_t	y;

	ScrollMetrics(pWin, &s64Total, &s64Visible, &s64Top);
	if (s64Total <= s64Visible)
		return FALSE;

	s32Thumb = MAX(18, (int32_t)((int64_t)s32H * s64Visible / s64Total));
	y = rTrack.top + (int32_t)((int64_t)(s32H - s32Thumb) * s64Top / MAX(1, s64Total - s64Visible));
	*prThumb = UI_RectSet(rTrack.left, y, rTrack.right, y + s32Thumb);

	return TRUE;
}
// ThumbRect()


// ************************************************************************************************
//
//	Function:	RenderScroll
//
//	Usage:		A window's scroll bar - a thin track, the thumb, and a mark when it's held back
//
// ************************************************************************************************
//
void CPanelCanvas::RenderScroll(CSurface* pDS, SessionWin_t* pWin)
{
	Rect_t	rTrack = UI_RectOffset(ScrollRect(pWin), rSurface.left, rSurface.top);
	Rect_t	rThumb;
	int32_t	cx = HALF(rTrack.left + rTrack.right);

	UI_DrawLine(pDS, cx, rTrack.top, cx, rTrack.bottom, pPenLineDim);

	if (ThumbRect(pWin, &rThumb))
	{
		rThumb = UI_RectOffset(rThumb, rSurface.left, rSurface.top);
		UI_FillRect(pDS, rThumb, pWin->bFollow ? pBrushTitleFront : pBrushTab);
		UI_DrawRect(pDS, rThumb, pWin->bFollow ? pPenLine : pPenLineBright);
	}
}
// RenderScroll()


// ************************************************************************************************
//
//	Function:	RenderTermFrom
//
//	Usage:		Terminal view, scrolled back - from line pWin->s64Top down, wrapped to the window
//
//	Notes:		The same look as RenderTerm() (timestamp, shading, highlighted first word),
//				but built forward from a line start instead of back from the newest byte
//
// ************************************************************************************************
//
void CPanelCanvas::RenderTermFrom(CSurface* pDS, SessionWin_t* pWin, Rect_t rBody)
{
	int32_t		xTime = rBody.left + 8;
	int32_t		xText = xTime + TimeCols(pWin) * s32CharW;
	int32_t		s32Rows = MIN((int32_t)TERM_MAX_ROWS, MAX(1, (HEIGHT(rBody) - 8) / s32CharH));
	int32_t		s32Cols = MIN((int32_t)TERM_MAX_COLS, MAX(8, (rBody.right - 8 - xText) / s32CharW));
	int32_t		s32Line = 0;
	int32_t		s32Col = 0;
	int32_t		s32Len;
	int32_t		y;
	int32_t		n;
	int64_t		s64Total;
	int64_t		s64Visible;
	int64_t		s64Top;
	uint64_t	u64PrevSeq = (uint64_t)-1;
	uint32_t	u32Len;
	uint32_t	i;
	uint8_t		c;
	char*		pszLine;

	uint8_t		u8Highlight = Highlight(pWin);
	BOOL		bTelnet = IsTelnet(pWin);
	VTState_t	tsVT;
	int32_t		s32Show;
	uint32_t	u32First;

	if ((pWin->pu64Lines == NULL) || (pWin->u32Lines == 0))
		return;

	ScrollMetrics(pWin, &s64Total, &s64Visible, &s64Top);
	u32First = (uint32_t)LIMIT(s64Top, 0LL, (int64_t)pWin->u32Lines - 1);
	u32Len = Fetch(pWin, pWin->pu64Lines[u32First], (uint32_t)(s32Rows * s32Cols * 2));
	uint64_t u64Base = pWin->pu64Lines[u32First];										// Capture offset of pu8Scratch[0]
	VT_Reset(&tsVT, pWin->pu32LineAttr ? pWin->pu32LineAttr[u32First] : VT_ATTR_DEFAULT);		// The colours the first line starts in

	// Build rows forward until the window is full (escape sequences and Telnet bytes aren't shown)
	//
	szTermLines[0][0] = 0;
	for (i = 0; (i < u32Len) && (s32Line < s32Rows); ++i)
	{
		s32Show = VT_Feed(&tsVT, pu8Scratch[i], bTelnet);
		if (s32Show == VT_SHOW_NOTHING)
			continue;
		c = (uint8_t)s32Show;
		if (c == '\r')
			continue;
		if ((c == '\n') || (s32Col >= s32Cols))
		{
			szTermLines[s32Line][s32Col] = 0;
			++s32Line;
			s32Col = 0;
			if (s32Line >= s32Rows)
				break;
			szTermLines[s32Line][0] = 0;
			if (c == '\n')
				continue;
		}
		u16TermBlocks[s32Line][s32Col] = pu16Block[i];
		u64TermOffs[s32Line][s32Col] = u64Base + i;
		u32TermAttrs[s32Line][s32Col] = tsVT.u32Attr;
		szTermLines[s32Line][s32Col++] = (c == '\t') ? ' ' : (((c >= 32) && (c < 127)) ? (char)c : '.');
	}
	if (s32Line < s32Rows)
	{
		szTermLines[s32Line][s32Col] = 0;
		++s32Line;
	}

	// Draw them
	//
	UI_DrawLine(pDS, xText - HALF(s32CharW), rBody.top + 2, xText - HALF(s32CharW), rBody.bottom - 2, pPenLineDim);
	y = rBody.top + 4;
	HitTermStart(pWin, rBody, xText, y, s32Line, s32Cols);
	for (n = 0; n < s32Line; ++n)
	{
		pszLine = szTermLines[n];
		s32Len = (int32_t)strlen(pszLine);
		if (s32Len)
		{
			RenderTime(pDS, pWin, xTime, y, u16TermBlocks[n][0], &u64PrevSeq);
			RenderShade(pDS, (float)xText, y, u16TermBlocks[n], (uint32_t)s32Len, fCharW, fCharW);
		}
		HitTermRow(pWin, pDS, n, u64TermOffs[n], s32Len, xText, y);							// Remember where its bytes are; the selection behind them

		RenderLine(pDS, pszLine, u32TermAttrs[n], xText, y, u8Highlight);						// Its colours, or as the Connection's Highlight says
		y += s32CharH;
	}
}
// RenderTermFrom()


// ************************************************************************************************
//
//	Function:	HandleMouseWheel
//
//	Usage:		Scroll the window under the mouse
//
// ************************************************************************************************
//
BOOL CPanelCanvas::HandleMouseWheel(POINT ptMonitor, int16_t s16Delta)
{
	POINT	pt;
	int32_t	n;

	CCtrl::HandleMouseWheel(ptMonitor, s16Delta);
	pt = MonitorToCtrl(ptMonitor);

	n = WindowAt(pt);
	if (n < 0)
		return FALSE;

	ScrollBy(&tsWin[n], (int64_t)s16Delta * SESSION_WHEEL_ROWS);					// +1 = a notch towards you = further down

	return TRUE;
}
// HandleMouseWheel()


// ************************************************************************************************
//
//	Function:	FormatTime
//
//	Usage:		"hh:mm:ss.mmm" local time
//
// ************************************************************************************************
//
char* CPanelCanvas::FormatTime(char* szDest, uint64_t u64UNIX_us)
{
	ULARGE_INTEGER	uli;
	FILETIME		ft;
	FILETIME		ftLocal;
	SYSTEMTIME		st;

	uli.QuadPart = u64UNIX_us * 10ULL + 116444736000000000ULL;						// 100ns ticks since 1601
	ft.dwLowDateTime = uli.LowPart;
	ft.dwHighDateTime = uli.HighPart;
	FileTimeToLocalFileTime(&ft, &ftLocal);
	FileTimeToSystemTime(&ftLocal, &st);
	SPrintf(szDest, "%02u:%02u:%02u.%03u", (unsigned)st.wHour, (unsigned)st.wMinute, (unsigned)st.wSecond, (unsigned)st.wMilliseconds);

	return szDest;
}
// FormatTime()


// ************************************************************************************************
//
//	Function:	RenderShade
//
//	Usage:		The subtle background behind every other CBuffer's bytes
//
//	Params:		fX			- Where the first cell starts
//				y			- Top of the line
//				pu16Blk		- For each cell, its index into ptsBlock[]
//				u32Count	- Cells on the line
//				fCellW		- Width to shade per cell
//				fPitch		- Distance from one cell to the next
//
//	Notes:		Runs of cells from the same CBuffer are one rectangle
//
// ************************************************************************************************
//
void CPanelCanvas::RenderShade(CSurface* pDS, float fX, int32_t y, const uint16_t* pu16Blk, uint32_t u32Count, float fCellW, float fPitch)
{
	uint32_t	i = 0;
	uint32_t	j;
	uint16_t	u16Blk;
	int32_t		x0;
	int32_t		x1;

	while (i < u32Count)
	{
		u16Blk = pu16Blk[i];
		j = i + 1;
		while ((j < u32Count) && (pu16Blk[j] == u16Blk))
			++j;
		if (ptsBlock[u16Blk].u8Dir == BUFFER_DIR_TX)									// Sent - always marked
		{
			x0 = (int32_t)(fX + (float)i * fPitch);
			x1 = (int32_t)(fX + (float)(j - 1) * fPitch + fCellW + 0.5f);
			UI_FillRect(pDS, x0, y, x1 - x0, s32CharH, pBrushTx);
		}
		else if (ptsBlock[u16Blk].u64Sequence & 1)
		{
			x0 = (int32_t)(fX + (float)i * fPitch);
			x1 = (int32_t)(fX + (float)(j - 1) * fPitch + fCellW + 0.5f);
			UI_FillRect(pDS, x0, y, x1 - x0, s32CharH, pBrushBlock);
		}
		i = j;
	}
}
// RenderShade()


// ************************************************************************************************
//
//	Function:	Highlight
//
//	Usage:		Which highlighter a window's Terminal view uses - its Connection's Highlight
//
//	Notes:		Sessions aren't opened from a Connection yet, so it's the first Serial Connection on
//				the same COM port (none - plain text). Read every frame, so a change in the
//				Connections dialog shows at once.
//
// ************************************************************************************************
//
uint8_t CPanelCanvas::Highlight(SessionWin_t* pWin)
{
	CPort*			pPort = pWin->pSession ? pWin->pSession->pPort : NULL;
	CConnection*	pC;

	// Opened from a Connection: that one's Highlight
	//
	if (pWin->pSession && pWin->pSession->szConnection[0])
	{
		pC = CConnection::Find(pWin->pSession->szConnection);
		return pC ? pC->u8Highlight : CONNECTION_HIGHLIGHT_NONE;
	}

	if ((pPort == NULL) || (pPort->pSerial == NULL))
		return CONNECTION_HIGHLIGHT_NONE;

	pC = CConnection::FindByPort(pPort->szPhysicalName);

	return pC ? pC->u8Highlight : CONNECTION_HIGHLIGHT_NONE;
}
// Highlight()


// ************************************************************************************************
//
//	Function:	IsTelnet
//
//	Usage:		The window's port has Telnet on - its Terminal view hides IAC sequences
//
// ************************************************************************************************
//
BOOL CPanelCanvas::IsTelnet(SessionWin_t* pWin)
{
	CPort* pPort = pWin->pSession ? pWin->pSession->pPort : NULL;

	return (pPort && (pPort->u32Flags & PORT_FLAG_TELNET)) ? TRUE : FALSE;
}
// IsTelnet()


// ************************************************************************************************
//
//	Function:	LineAt
//
//	Usage:		Which line a capture offset is in
//
//	Returns:	Index into pWin->pu64Lines (0 when there's no index yet)
//
//	Notes:		pu64Lines only goes up, so it's a binary search for the last start <= u64Offset
//
// ************************************************************************************************
//
uint32_t CPanelCanvas::LineAt(SessionWin_t* pWin, uint64_t u64Offset)
{
	uint32_t	u32Lo = 0;
	uint32_t	u32Hi;
	uint32_t	u32Mid;

	if ((pWin->pu64Lines == NULL) || (pWin->u32Lines == 0))
		return 0;

	u32Hi = pWin->u32Lines - 1;
	while (u32Lo < u32Hi)
	{
		u32Mid = u32Lo + (u32Hi - u32Lo + 1) / 2;
		if (pWin->pu64Lines[u32Mid] <= u64Offset)
			u32Lo = u32Mid;
		else
			u32Hi = u32Mid - 1;
	}

	return u32Lo;
}
// LineAt()


// ************************************************************************************************
//
//	Function:	RenderLine
//
//	Usage:		One Terminal view row, in the colours the far end sent, else coloured by a highlighter
//
//	Params:		pszLine		- The row's text (already printable)
//				pu32Attr	- Each character's colours (VT_ATTR_xxx), NULL - none
//				x, y		- Where it starts
//				u8Highlight	- CONNECTION_HIGHLIGHT_xxx
//
//	Notes:		A row with any <Esc>[..m colour is drawn in runs of the same colours (VT100.hpp):
//				the background filled from pBrushVT, the text in tsVTColours, a character with
//				none in the skin's cText (cLineBright when bright). The highlighter is for rows
//				with no colours:
//
//				NONE	- plain text
//				NMEA	- a row starting '$' or '!': the sentence name ($GPGGA) bright, the fields
//						  as text, and "*hh" dim when the checksum (XOR of everything between the
//						  first character and '*') is right, in the alert colour when it isn't
//
// ************************************************************************************************
//
void CPanelCanvas::RenderLine(CSurface* pDS, const char* pszLine, const uint32_t* pu32Attr, int32_t x, int32_t y, uint8_t u8Highlight)
{
	char		szPart[TERM_MAX_COLS + 1];
	const char*	pComma;
	const char*	pStar;
	const char*	p;
	uint8_t		u8Sum = 0;
	BOOL		bGood;
	size_t		stLen;

	if ((pszLine == NULL) || (pszLine[0] == 0))
		return;

	// Coloured by the far end
	//
	if (pu32Attr)
	{
		size_t		stCols = strlen(pszLine);
		size_t		i;
		size_t		j;
		BOOL		bAny = FALSE;

		for (i = 0; (i < stCols) && !bAny; ++i)
			bAny = (pu32Attr[i] != VT_ATTR_DEFAULT);

		if (bAny)
		{
			for (i = 0; i < stCols; i = j)
			{
				uint32_t	u32A = pu32Attr[i];
				uint8_t		u8FG = VT_ATTR_FG(u32A);								// 0 = the skin's, 1..16 = tsVTColours[0..15]
				uint8_t		u8BG = VT_ATTR_BG(u32A);
				COLORREF	cFG;
				CBrush*		pBG;
				int32_t		x0;
				int32_t		x1;

				for (j = i + 1; (j < stCols) && (pu32Attr[j] == u32A); ++j)
					;

				if (u8FG && (u8FG <= 8) && (u32A & VT_ATTR_BRIGHT))
					u8FG += 8;															// Bright 30-37 = 90-97
				cFG = u8FG ? tsVTColours[u8FG - 1] : ((u32A & VT_ATTR_BRIGHT) ? cLineBright : cText);
				pBG = u8BG ? pBrushVT[u8BG - 1] : NULL;
				if (u32A & VT_ATTR_REVERSE)
				{
					pBG = u8FG ? pBrushVT[u8FG - 1] : pBrushTab;
					cFG = u8BG ? tsVTColours[u8BG - 1] : tsVTColours[0];
				}

				x0 = x + (int32_t)((float)i * fCharW);
				x1 = x + (int32_t)((float)j * fCharW + 0.5f);
				if (pBG)
					UI_FillRect(pDS, x0, y, x1 - x0, s32CharH, pBG);

				strncpy_s(szPart, sizeof(szPart), &pszLine[i], j - i);
				UI_DrawText(pDS, szPart, x0, y, DT_LEFT | DT_TOP | DT_NOPREFIX, cFG, CFont::pFontMonoNormal);
			}
			return;
		}
	}

	if ((u8Highlight != CONNECTION_HIGHLIGHT_NMEA) || ((pszLine[0] != '$') && (pszLine[0] != '!')))
	{
		UI_DrawText(pDS, pszLine, x, y, DT_LEFT | DT_TOP | DT_NOPREFIX, cText, CFont::pFontMonoNormal);
		return;
	}

	// Sentence name - up to the first comma (or '*', or the end)
	//
	pComma = strpbrk(pszLine, ",*");
	stLen = pComma ? (size_t)(pComma - pszLine) : strlen(pszLine);
	strncpy_s(szPart, sizeof(szPart), pszLine, stLen);
	UI_DrawText(pDS, szPart, x, y, DT_LEFT | DT_TOP | DT_NOPREFIX, cLineBright, CFont::pFontMonoNormal);
	x += (int32_t)UI_TextWidth(pDS, szPart, CFont::pFontMonoNormal);
	if (pComma == NULL)
		return;

	// The fields - up to '*'
	//
	pStar = strchr(pComma, '*');
	stLen = pStar ? (size_t)(pStar - pComma) : strlen(pComma);
	if (stLen)
	{
		strncpy_s(szPart, sizeof(szPart), pComma, stLen);
		UI_DrawText(pDS, szPart, x, y, DT_LEFT | DT_TOP | DT_NOPREFIX, cText, CFont::pFontMonoNormal);
		x += (int32_t)UI_TextWidth(pDS, szPart, CFont::pFontMonoNormal);
	}
	if (pStar == NULL)
		return;

	// The checksum
	//
	for (p = pszLine + 1; p < pStar; ++p)
		u8Sum ^= (uint8_t)*p;
	szPart[0] = pStar[1];
	szPart[1] = szPart[0] ? pStar[2] : 0;
	szPart[2] = 0;
	bGood = isxdigit((unsigned char)szPart[0]) && isxdigit((unsigned char)szPart[1]) && ((uint8_t)strtoul(szPart, NULL, 16) == u8Sum);
	UI_DrawText(pDS, pStar, x, y, DT_LEFT | DT_TOP | DT_NOPREFIX, bGood ? cTextDim : cAlert, CFont::pFontMonoNormal);
}
// RenderLine()

// ************************************************************************************************
//
//	Function:	Render
//
//	Params:		pDS		- The Monitor's Surface
//
//	Returns:	TRUE
//
// ************************************************************************************************
//
BOOL CPanelCanvas::Render(CSurface* pDS)
{
	SIZE	sz;
	uint8_t	n;

	Prep();

	if (s32CharW == 0)
	{
		sz = UI_TextDimensions(pDS, "0000000000000000000000000000000000000000", CFont::pFontMonoNormal);
		s32CharW = MAX(1, ((int32_t)sz.cx + 39) / 40);								// Round up - never overlap
		fCharW = MAX(1.0f, (float)sz.cx / 40.0f);
		s32CharH = MAX(1, (int32_t)sz.cy + 1);
	}

	SyncSessions();
	if ((WIDTH(rSurface) != s32LastW) || (HEIGHT(rSurface) != s32LastH))			// Canvas resized
	{
		s32LastW = WIDTH(rSurface);
		s32LastH = HEIGHT(rSurface);
		if (bTiled)
			Tile();
		else
			LayoutMinimized();														// The bars stay along the bottom, maximized windows fill
	}

	UI_FillRect(pDS, rSurface, pBrushBack);
	RenderGrid(pDS);

	for (n = 0; n < u8Wins; ++n)
		RenderWindow(pDS, &tsWin[n], (n == u8Wins - 1));

	if (u8Wins == 0)
		UI_DrawText(pDS, "NO SESSIONS // OPEN A PORT", rSurface.left + HALF(WIDTH(rSurface)), rSurface.top + HALF(HEIGHT(rSurface)), DT_CENTER | DT_VCENTER | DT_NOPREFIX, cTextDim, CFont::pFontMonoNormal);

	RenderBar(pDS);

	PostRender(pDS);

	return TRUE;
}
// Render()


// ************************************************************************************************
//
//	Function:	RenderGrid
//
//	Usage:		Faint teal graph paper, with a + on every 4th crossing
//
// ************************************************************************************************
//
void CPanelCanvas::RenderGrid(CSurface* pDS)
{
	int32_t	x;
	int32_t	y;
	int32_t	ox = rSurface.left;
	int32_t	oy = rSurface.top + CANVAS_BAR_H;

	for (x = 0; x < WIDTH(rSurface); x += 32)
		UI_DrawLine(pDS, ox + x, oy, ox + x, rSurface.bottom, pPenGrid);
	for (y = 0; y < HEIGHT(rSurface); y += 32)
		UI_DrawLine(pDS, ox, oy + y, rSurface.right, oy + y, pPenGrid);

	for (x = 0; x < WIDTH(rSurface); x += 128)										// + marks on the major crossings
		for (y = 0; y < HEIGHT(rSurface); y += 128)
		{
			UI_DrawLine(pDS, ox + x - 3, oy + y, ox + x + 4, oy + y, pPenLineDim);
			UI_DrawLine(pDS, ox + x, oy + y - 3, ox + x, oy + y + 4, pPenLineDim);
		}
}
// RenderGrid()


// ************************************************************************************************
//
//	Function:	RenderBar
//
//	Usage:		The bar along the top: name, session count, CASCADE / TILE
//
// ************************************************************************************************
//
void CPanelCanvas::RenderBar(CSurface* pDS)
{
	Rect_t		rBar = UI_RectSet(rSurface.left, rSurface.top, rSurface.right, rSurface.top + CANVAS_BAR_H);
	Rect_t		rBtn;
	char		szText[MAX_PATH];
	const char*	szBtn[2] = { "CASCADE", "TILE" };
	Rect_t*		prBtn[2] = { &rBtnCascade, &rBtnTile };
	int32_t		x;
	int32_t		s32W;
	int			n;
	CSession*	pS;
	int32_t		s32Sessions = 0;

	for (pS = CSession::pSessions; pS; pS = pS->pNext)
		++s32Sessions;

	// Andrew's TitleBar art (800 wide, CANVAS_BAR_H high): as drawn, and its last column stretched out to the right
	//
	GetResource(RES_TITLEBAR);
	UI_BitBlt(pDS, rBar.left, rBar.top, MIN((int32_t)w, WIDTH(rBar)), CANVAS_BAR_H, hDCRes, 0, 0, SRCCOPY);
	if (WIDTH(rBar) > (int32_t)w)
		UI_BitBltStretch(pDS, rBar.left + w, rBar.top, WIDTH(rBar) - w, CANVAS_BAR_H, hDCRes, w - 1, 0, 1, h);

	SPrintf(szText, "Serial Protocol Analyser   [ Sessions %d ]", s32Sessions);
	UI_DrawText(pDS, szText, rBar.left + TITLEBAR_TEXT_X, rBar.top + HALF(CANVAS_BAR_H - 1), DT_LEFT | DT_VCENTER | DT_NOPREFIX, COLOR_RGB(150, 150, 150), CFont::pFontNormal);

	// Cascade and Tile as small white icons, right to left (orange under the mouse, like the art's accent)
	//
	UNUSED(szBtn);
	s32W = 38;
	x = rBar.right - 12;
	for (n = 1; n >= 0; --n)
	{
		BOOL	bHot;
		CPen*	pPen;
		int32_t	cx;
		int32_t	cy;
		int32_t	i;

		rBtn = UI_RectSet(x - s32W, rBar.top + HALF(CANVAS_BAR_H) - 17, x, rBar.top + HALF(CANVAS_BAR_H) + 17);	// 34 high, centred on the bar
		*prBtn[n] = UI_RectOffset(rBtn, -rSurface.left, -rSurface.top);			// Hit tests are in Ctrl co-ordinates
		bHot = UI_PtInRect(*prBtn[n], ptMouseCtrl) && (s32Drag < 0);
		pPen = bHot ? pPenIconHot : pPenIcon;
		if (bHot)
			UI_FillRect(pDS, rBtn, pBrushIconHot);

		cx = HALF(rBtn.left + rBtn.right);
		cy = HALF(rBtn.top + rBtn.bottom);
		if (n == 0)																	// Cascade: three windows stepping down and right
		{
			for (i = 0; i < 3; ++i)
			{
				Rect_t rWin = UI_RectSet(cx - 13 + i * 4, cy - 11 + i * 4, cx - 13 + i * 4 + 18, cy - 11 + i * 4 + 14);
				UI_FillRect(pDS, rWin, bHot ? pBrushIconHot : pBrushBar);			// Hides the one behind
				UI_DrawRect(pDS, rWin, pPen);
				UI_DrawLine(pDS, rWin.left, rWin.top + 3, rWin.right - 1, rWin.top + 3, pPen);
			}
		}
		else																		// Tile: four windows, 2 x 2
		{
			for (i = 0; i < 4; ++i)
			{
				int32_t x0 = cx - 13 + (i % 2) * 14;
				int32_t y0 = cy - 11 + (i / 2) * 12;
				UI_DrawRect(pDS, UI_RectSet(x0, y0, x0 + 12, y0 + 10), pPen);
				UI_DrawLine(pDS, x0, y0 + 2, x0 + 11, y0 + 2, pPen);						// Each with a title bar, like Cascade's
			}
		}
		x -= s32W + 6;
	}
}
// RenderBar()


// ************************************************************************************************
//
//	Function:	RenderCorners
//
//	Usage:		Bright L brackets on the four corners of r
//
// ************************************************************************************************
//
void CPanelCanvas::RenderCorners(CSurface* pDS, Rect_t r, int32_t s32Len, CPen* pPen)
{
	int32_t	x0 = r.left;
	int32_t	y0 = r.top;
	int32_t	x1 = r.right - 1;
	int32_t	y1 = r.bottom - 1;

	UI_DrawLine(pDS, x0, y0, x0 + s32Len, y0, pPen);	UI_DrawLine(pDS, x0, y0, x0, y0 + s32Len, pPen);
	UI_DrawLine(pDS, x1, y0, x1 - s32Len, y0, pPen);	UI_DrawLine(pDS, x1, y0, x1, y0 + s32Len, pPen);
	UI_DrawLine(pDS, x0, y1, x0 + s32Len, y1, pPen);	UI_DrawLine(pDS, x0, y1, x0, y1 - s32Len, pPen);
	UI_DrawLine(pDS, x1, y1, x1 - s32Len, y1, pPen);	UI_DrawLine(pDS, x1, y1, x1, y1 - s32Len, pPen);
}
// RenderCorners()


// ************************************************************************************************
//
//	Function:	RenderWindow
//
//	Usage:		One Session window: title + tabs, port settings, the data, status line
//
// ************************************************************************************************
//
void CPanelCanvas::RenderWindow(CSurface* pDS, SessionWin_t* pWin, BOOL bFront)
{
	Rect_t			r = UI_RectOffset(pWin->r, rSurface.left, rSurface.top);
	Rect_t			rTitle = UI_RectSet(r.left, r.top, r.right, r.top + SESSION_TITLE_H);
	Rect_t			rInfo = UI_RectSet(r.left, rTitle.bottom, r.right, rTitle.bottom + SESSION_INFO_H);
	Rect_t			rStatus = UI_RectSet(r.left, r.bottom - SESSION_STATUS_H, r.right, r.bottom);
	Rect_t			rBody = UI_RectSet(r.left + 1, rInfo.bottom + 1, r.right - 1, rStatus.top);
	Rect_t			rTab;
	CPort*			pPort = pWin->pSession ? pWin->pSession->pPort : NULL;
	CSerial*		pSerial = pPort ? pPort->pSerial : NULL;
	CBuffer*		pLast = NULL;
	BOOL			bOpen = pPort && (pPort->u32Flags & PORT_FLAG_OPEN);
	BOOL			bLive;
	char			szText[MAX_PATH];
	char			szPortName[MAX_NAME];
	const char*		szStop;
	uint64_t		u64Now_us = GetUNIX_us();
	uint64_t		u64Last_us = 0;
	int32_t			s32Saved;
	int32_t			x;
	int32_t			y;
	int				n;

	if (pWin->bMin)																	// Just its title bar
	{
		RenderMinimized(pDS, pWin, bFront);
		return;
	}

	// Last arrival (for LIVE / IDLE and the clock in the status line)
	//
	if (pPort)
	{
		pPort->LockRX();
		pLast = pPort->pRXTail;
		if (pLast)
			u64Last_us = pLast->u64Timestamp_us;
		pPort->UnlockRX();
	}
	bLive = bOpen && u64Last_us && (u64Now_us - u64Last_us < 1500000);

	// Frame
	//
	UI_FillRect(pDS, r, pBrushWin);
	UI_FillRect(pDS, rTitle, bFront ? pBrushTitleFront : pBrushTitle);
	UI_DrawRect(pDS, r, bFront ? pPenLine : pPenLineDim);
	UI_DrawLine(pDS, r.left, rTitle.bottom, r.right, rTitle.bottom, pPenLineDim);
	UI_DrawLine(pDS, r.left, rInfo.bottom, r.right, rInfo.bottom, pPenLineDim);
	UI_DrawLine(pDS, r.left, rStatus.top, r.right, rStatus.top, pPenLineDim);
	if (bFront)
		RenderCorners(pDS, r, 12, pPenCorner);

	// Title
	//
	StringNCopy(szPortName, pPort ? pPort->szPhysicalName : "----", MAX_NAME);
	if (pWin->szTitle[0])
		SPrintf(szText, ">_ SESSION %02u :: %s // %s", (unsigned)pWin->u16Number, pWin->szTitle, szPortName);
	else if (pWin->pSession && pWin->pSession->szConnection[0])
		SPrintf(szText, ">_ SESSION %02u :: %s // %s", (unsigned)pWin->u16Number, pWin->pSession->szConnection, szPortName);
	else
		SPrintf(szText, ">_ SESSION %02u :: %s", (unsigned)pWin->u16Number, szPortName);
	s32Saved = UI_SetClip(pDS, UI_RectSet(rTitle.left, rTitle.top, rTitle.right - TABS_MARGIN - 2 * TAB_W - SETUP_W - 8, rTitle.bottom));	// Short of the buttons
	UI_DrawText(pDS, szText, rTitle.left + 10, rTitle.top + HALF(SESSION_TITLE_H), DT_LEFT | DT_VCENTER | DT_NOPREFIX, bFront ? cLineBright : cText, CFont::pFontMonoNormal);
	UI_RestoreClip(pDS, s32Saved);

	// The view tabs (right to left: HEX, TERM)
	//
	x = rTitle.right - TABS_MARGIN;
	for (n = SESSION_VIEW_HEX; n >= SESSION_VIEW_TERM; --n)
	{
		x -= TAB_W;
		rTab = UI_RectSet(x + 3, rTitle.top + 4, x + TAB_W - 3, rTitle.bottom - 4);
		{
			BOOL bHot = UI_PtInRect(UI_RectOffset(rTab, -rSurface.left, -rSurface.top), ptMouseCtrl) && (s32Drag < 0);	// Lights up under the mouse, like Setup

			if (pWin->u8View == n)
				UI_FillRect(pDS, rTab, pBrushTab);
			else if (bHot)
				UI_FillRect(pDS, rTab, pBrushTitleFront);
			UI_DrawRect(pDS, rTab, ((pWin->u8View == n) || bHot) ? pPenLineBright : pPenLineDim);
			UI_DrawText(pDS, (n == SESSION_VIEW_HEX) ? "HEX" : "TERM", rTab.left + HALF(WIDTH(rTab)), rTab.top + HALF(HEIGHT(rTab)), DT_CENTER | DT_VCENTER | DT_NOPREFIX, (pWin->u8View == n) ? cTabText : (bHot ? cLineBright : cTextDim), CFont::pFontMonoNormal);
		}
	}

	// Minimize and Maximize / Restore, left of the close box
	//
	{
		Rect_t	rMin = UI_RectSet(MIN_LEFT(rTitle), rTitle.top + 4, MIN_LEFT(rTitle) + CLOSE_W, rTitle.bottom - 4);
		Rect_t	rMax = UI_RectSet(MAX_LEFT(rTitle), rTitle.top + 4, MAX_LEFT(rTitle) + CLOSE_W, rTitle.bottom - 4);
		BOOL	bHotMin = UI_PtInRect(UI_RectOffset(rMin, -rSurface.left, -rSurface.top), ptMouseCtrl) && (s32Drag < 0);
		BOOL	bHotMax = UI_PtInRect(UI_RectOffset(rMax, -rSurface.left, -rSurface.top), ptMouseCtrl) && (s32Drag < 0);
		CPen*	pPenB;

		pPenB = bHotMin ? pPenLineBright : pPenLineDim;
		if (bHotMin)
			UI_FillRect(pDS, rMin, pBrushTitleFront);
		UI_DrawRect(pDS, rMin, pPenB);
		UI_DrawLine(pDS, rMin.left + 7, rMin.bottom - 6, rMin.right - 7, rMin.bottom - 6, pPenB);
		UI_DrawLine(pDS, rMin.left + 7, rMin.bottom - 5, rMin.right - 7, rMin.bottom - 5, pPenB);

		pPenB = bHotMax ? pPenLineBright : pPenLineDim;
		if (bHotMax)
			UI_FillRect(pDS, rMax, pBrushTitleFront);
		UI_DrawRect(pDS, rMax, pPenB);
		if (pWin->bMax)																// Restore: two windows
		{
			Rect_t rBack = UI_RectSet(rMax.left + 10, rMax.top + 4, rMax.left + 20, rMax.top + 12);
			Rect_t rFrontW = UI_RectSet(rMax.left + 6, rMax.top + 8, rMax.left + 16, rMax.top + 16);
			UI_DrawRect(pDS, rBack, pPenB);
			UI_FillRect(pDS, rFrontW, (bHotMax || bFront) ? pBrushTitleFront : pBrushTitle);
			UI_DrawRect(pDS, rFrontW, pPenB);
		}
		else																		// Maximize: one window
		{
			Rect_t rOne = UI_RectSet(rMax.left + 7, rMax.top + 4, rMax.right - 7, rMax.bottom - 4);
			UI_DrawRect(pDS, rOne, pPenB);
			UI_DrawLine(pDS, rOne.left, rOne.top + 2, rOne.right - 1, rOne.top + 2, pPenB);
		}
	}

	// Close box (far right)
	//
	{
		Rect_t	rClose = UI_RectSet(rTitle.right - CLOSE_MARGIN - CLOSE_W, rTitle.top + 4, rTitle.right - CLOSE_MARGIN, rTitle.bottom - 4);
		BOOL	bHot = UI_PtInRect(UI_RectOffset(rClose, -rSurface.left, -rSurface.top), ptMouseCtrl) && (s32Drag < 0);
		CPen*	pPen = bHot ? pPenLineBright : pPenLineDim;
		int32_t	cx = HALF(rClose.left + rClose.right);
		int32_t	cy = HALF(rClose.top + rClose.bottom);

		if (bHot)
			UI_FillRect(pDS, rClose, pBrushAlert);
		UI_DrawRect(pDS, rClose, pPen);
		UI_DrawLine(pDS, cx - 5, cy - 5, cx + 6, cy + 6, pPen);
		UI_DrawLine(pDS, cx + 5, cy - 5, cx - 6, cy + 6, pPen);
	}

	// Setup button (left of the tabs): three sliders - opens the Connections dialog on this Session
	//
	{
		Rect_t	rSetup = UI_RectSet(x - SETUP_W - 4 + 3, rTitle.top + 4, x - 4 + 3 - 3, rTitle.bottom - 4);
		BOOL	bHot = UI_PtInRect(UI_RectOffset(rSetup, -rSurface.left, -rSurface.top), ptMouseCtrl) && (s32Drag < 0);
		CPen*	pPen = bHot ? pPenLineBright : pPenLineDim;
		int32_t	cx = HALF(rSetup.left + rSetup.right);
		int32_t	cy = HALF(rSetup.top + rSetup.bottom);
		int32_t	i;

		if (bHot)
			UI_FillRect(pDS, rSetup, pBrushTitleFront);
		UI_DrawRect(pDS, rSetup, pPen);
		for (i = -1; i <= 1; ++i)
		{
			int32_t yy = cy + i * 5;
			int32_t xk = cx + ((i == 0) ? 3 : -3);
			UI_DrawLine(pDS, cx - 8, yy, cx + 9, yy, pPen);
			UI_FillRect(pDS, xk - 2, yy - 2, 5, 5, bHot ? pBrushTab : pBrushTitle);
			UI_DrawRect(pDS, xk - 2, yy - 2, 5, 5, pPen);
		}
	}

	// Port settings
	//
	y = rInfo.top + HALF(SESSION_INFO_H);
	if (pSerial)
	{
		szStop = (pSerial->tsConfig.u8StopBits == SERIAL_STOPBITS_2) ? "2" : ((pSerial->tsConfig.u8StopBits == SERIAL_STOPBITS_1_5) ? "1.5" : "1");
		SPrintf(szText, "PORT %s %s   BAUD %u   FMT %u%c%s   FLOW %s", pPort->szLogicalName, szPortName, pSerial->tsConfig.u32Baud, (unsigned)pSerial->tsConfig.u8DataBits, pSerial->tsConfig.u8Parity ? pSerial->tsConfig.u8Parity : 'N', szStop,
			(pSerial->tsConfig.u8Flow & SERIAL_FLOW_RTS_CTS) ? "RTS/CTS" : ((pSerial->tsConfig.u8Flow & SERIAL_FLOW_XON_XOFF) ? "XON/XOFF" : "NONE"));
	}
	else if (pPort && pPort->pSocket)
	{
		char szSok[200];
		SPrintf(szText, "PORT %s  %s", pPort->szLogicalName, pPort->pSocket->Describe(szSok, sizeof(szSok)));
	}
	else if (pPort)
		SPrintf(szText, "PORT %s  %s", pPort->szLogicalName, pPort->szPhysicalName);
	else
		StringCopy(szText, "PORT --");
	s32Saved = UI_SetClip(pDS, UI_RectSet(rInfo.left, rInfo.top, rInfo.right - 30 - 6 * s32CharW, rInfo.bottom));	// Stops short of the lamp
	UI_DrawText(pDS, szText, rInfo.left + 10, y, DT_LEFT | DT_VCENTER | DT_NOPREFIX, cTextDim, CFont::pFontMonoNormal);
	UI_RestoreClip(pDS, s32Saved);

	// LIVE / IDLE / CLOSED lamp, right side of the strip
	//
	x = rInfo.right - 10 - 6 * s32CharW;
	if (pPort && pPort->IsSnapshot())
		x -= 2 * s32CharW;																// "SNAPSHOT" is longer
	UI_FillRect(pDS, x - 14, y - 4, 8, 8, bLive ? pBrushTab : ((bOpen || (pPort && pPort->IsSnapshot())) ? pBrushTitleFront : pBrushAlert));
	if (bLive)
		UI_DrawRect(pDS, x - 15, y - 5, 10, 10, pPenLineBright);
	UI_DrawText(pDS, bLive ? "LIVE" : (bOpen ? "IDLE" : ((pPort && pPort->IsSnapshot()) ? "SNAPSHOT" : "CLOSED")), x, y, DT_LEFT | DT_VCENTER | DT_NOPREFIX, bLive ? cLineBright : ((bOpen || (pPort && pPort->IsSnapshot())) ? cTextDim : cAlert), CFont::pFontMonoNormal);

	// The data (left of the scroll bar) - the newest while following, else from where it's scrolled to
	//
	IndexLines(pWin);
	rBody = UI_RectOffset(DataRect(pWin), rSurface.left, rSurface.top);
	s32Saved = UI_SetClip(pDS, rBody);
	if (pWin->u8View == SESSION_VIEW_HEX)
		RenderHex(pDS, pWin, rBody);
	else if (pWin->bFollow)
		RenderTerm(pDS, pWin, rBody);
	else
		RenderTermFrom(pDS, pWin, rBody);
	RenderMarks(pDS, pWin);																// The marked bytes
	if (pWin->bInspect)
		RenderInspector(pDS, pWin, rBody);												// What's selected, as numbers
	UI_RestoreClip(pDS, s32Saved);
	RenderScroll(pDS, pWin);

	// Input line (above the status line): TX> what's been typed, a cursor while in front
	//
	{
		Rect_t		rInput = UI_RectSet(r.left + 1, rStatus.top - SESSION_INPUT_H, r.right - 1, rStatus.top);
		BOOL		bSent = (GetTickCount64() - pWin->u64SentAt_ms < 250);
		int32_t		xPrompt = rInput.left + 10;
		int32_t		xInput = xPrompt + 4 * s32CharW;
		int32_t		s32Fit = MAX(1, (rInput.right - 10 - xInput) / MAX(1, s32CharW) - 1);
		const char*	pszShow = pWin->szInput;

		const char*	szPrompt = (pWin->u8InputMode == INPUT_MODE_FIND) ? "FIND>" : ((pWin->u8InputMode == INPUT_MODE_NAME) ? "NAME>" : "TX>");
		BOOL		bNote = pWin->szNote[0] && (GetTickCount64() - pWin->u64NoteAt_ms < 2500);

		xInput = xPrompt + ((int32_t)strlen(szPrompt) + 1) * s32CharW;
		s32Fit = MAX(1, (rInput.right - 10 - xInput) / MAX(1, s32CharW) - 1);
		UI_FillRect(pDS, rInput, bFront ? pBrushTitle : pBrushWin);
		UI_DrawLine(pDS, r.left, rInput.top, r.right, rInput.top, pPenLineDim);
		y = rInput.top + HALF(SESSION_INPUT_H);
		UI_DrawText(pDS, szPrompt, xPrompt, y, DT_LEFT | DT_VCENTER | DT_NOPREFIX, (bSent || (pWin->u8InputMode != INPUT_MODE_TX)) ? cLineBright : (bOpen ? cLineDim : cAlert), CFont::pFontMonoNormal);

		if ((int32_t)pWin->u32InputLen > s32Fit)
			pszShow += pWin->u32InputLen - s32Fit;										// Long lines show their end
		s32Saved = UI_SetClip(pDS, UI_RectSet(xInput, rInput.top, rInput.right - 4, rInput.bottom));
		if (pWin->u32InputLen)
			UI_DrawText(pDS, pszShow, xInput, y, DT_LEFT | DT_VCENTER | DT_NOPREFIX, cLineBright, CFont::pFontMonoNormal);
		else if (bNote)
			UI_DrawText(pDS, pWin->szNote, xInput, y, DT_LEFT | DT_VCENTER | DT_NOPREFIX, VT_COLOUR_ACCENT, CFont::pFontMonoNormal);
		else if (bFront && (pWin->u8InputMode == INPUT_MODE_FIND))
			UI_DrawText(pDS, "text, or 0x D0 0F .. for bytes - Enter finds, Esc cancels", xInput, y, DT_LEFT | DT_VCENTER | DT_NOPREFIX, cLineDim, CFont::pFontMonoNormal);
		else if (bFront && (pWin->u8InputMode == INPUT_MODE_NAME))
			UI_DrawText(pDS, "the window's name - Enter renames, empty Enter goes back to the Connection's", xInput, y, DT_LEFT | DT_VCENTER | DT_NOPREFIX, cLineDim, CFont::pFontMonoNormal);
		else if (bFront)
			UI_DrawText(pDS, bOpen ? "type to send - Enter sends, Esc clears, right-click for more" : ((pPort && pPort->IsSnapshot()) ? "a snapshot - nothing to send to; right-click for more" : "port closed"), xInput, y, DT_LEFT | DT_VCENTER | DT_NOPREFIX, cLineDim, CFont::pFontMonoNormal);
		if (bFront && (((GetTickCount64() / 500) & 1) == 0))
		{
			int32_t xCur = xInput + (int32_t)((float)strlen(pszShow) * fCharW);
			UI_FillRect(pDS, xCur, y - HALF(s32CharH) + 1, s32CharW, s32CharH - 2, pBrushTab);
		}
		UI_RestoreClip(pDS, s32Saved);
	}

	// Status line (scrolled back: how far behind the newest)
	//
	y = rStatus.top + HALF(SESSION_STATUS_H);
	if (pSerial)
		SPrintf(szText, "%s   RX %llu   TX %llu   OVR %u   ERR %u", (pWin->u8View == SESSION_VIEW_HEX) ? "BIN/HEX" : "TERM/ASCII", pSerial->u64RxBytes, pSerial->u64TxBytes, pSerial->u32RxOverruns, pSerial->u32Errors);
	else if (pPort && pPort->pSocket)
	{
		char szFrom[32] = "-";
		if (pPort->pSocket->tsLastFrom.sin_port)
			inet_ntop(AF_INET, &pPort->pSocket->tsLastFrom.sin_addr, szFrom, sizeof(szFrom));
		SPrintf(szText, "%s   RX %llu   TX %llu   ERR %u   FROM %s:%u", (pWin->u8View == SESSION_VIEW_HEX) ? "BIN/HEX" : "TERM/ASCII", pPort->pSocket->u64RxBytes, pPort->pSocket->u64TxBytes, pPort->pSocket->u32Errors, szFrom, (unsigned)ntohs(pPort->pSocket->tsLastFrom.sin_port));
	}
	else
		StringCopy(szText, (pWin->u8View == SESSION_VIEW_HEX) ? "BIN/HEX" : "TERM/ASCII");
	if (pPort && pPort->bPaused)
	{
		char szPaused[48];
		SPrintf(szPaused, "   << PAUSED  %llu DROPPED >>", (unsigned long long)pPort->u64Dropped);
		StringCat(szText, szPaused);
	}
	if (pPort && pPort->pLog)
		StringCat(szText, "   LOG");
	if (pPort && pPort->bCaptureTx)
		StringCat(szText, "   +TX");
	if (!pWin->bFollow && !(pPort && pPort->IsSnapshot()))								// A snapshot (Promote, a file) doesn't grow - nothing to be behind
	{
		int64_t	s64Total;
		int64_t	s64Visible;
		int64_t	s64Top;
		char	szBehind[64];

		ScrollMetrics(pWin, &s64Total, &s64Visible, &s64Top);
		SPrintf(szBehind, "   << HELD  %lld %s BACK  [End] >>", (long long)MAX(0, s64Total - s64Visible - s64Top), (pWin->u8View == SESSION_VIEW_HEX) ? "ROWS" : "LINES");
		StringCat(szText, szBehind);
	}
	x = rStatus.right - 22 - 17 * s32CharW;										// Where LAST goes, if the rest leaves room
	s32Saved = UI_SetClip(pDS, UI_RectSet(rStatus.left, rStatus.top, rStatus.right - 18, rStatus.bottom));
	UI_DrawText(pDS, szText, rStatus.left + 10, y, DT_LEFT | DT_VCENTER | DT_NOPREFIX, cTextDim, CFont::pFontMonoNormal);
	UI_RestoreClip(pDS, s32Saved);

	if (u64Last_us && (rStatus.left + 10 + (int32_t)UI_TextWidth(pDS, szText, CFont::pFontMonoNormal) + 2 * s32CharW < x))
	{
		StringCopy(szText, "LAST ");
		FormatTime(&szText[5], u64Last_us);											// Local, like the timestamp column
		UI_DrawText(pDS, szText, rStatus.right - 22 - 17 * s32CharW, y, DT_LEFT | DT_VCENTER | DT_NOPREFIX, cTextDim, CFont::pFontMonoNormal);
	}

	// Resize grip
	//
	for (n = 0; n < 3; ++n)
		UI_DrawLine(pDS, r.right - 4 - n * 4, r.bottom - 2, r.right - 2, r.bottom - 4 - n * 4, pPenLine);
}
// RenderWindow()


// ************************************************************************************************
//
//	Function:	RenderTerm
//
//	Usage:		Terminal view - the latest lines, wrapped to the window, newest at the bottom
//
//	Notes:		CR is dropped, LF ends a line, TAB is a space, anything else unprintable is '.'
//				A line starting with '$' (NMEA), '!' or '>' gets its first word highlighted.
//
// ************************************************************************************************
//
void CPanelCanvas::RenderTerm(CSurface* pDS, SessionWin_t* pWin, Rect_t rBody)
{
	int32_t		xTime = rBody.left + 8;												// TIME column
	int32_t		xText = xTime + TimeCols(pWin) * s32CharW;										// The data
	int32_t		s32Rows = MIN((int32_t)TERM_MAX_ROWS, MAX(1, (HEIGHT(rBody) - 8) / s32CharH));
	int32_t		s32Cols = MIN((int32_t)TERM_MAX_COLS, MAX(8, (rBody.right - 8 - xText) / s32CharW));
	int32_t		s32Line = 0;														// Ring of s32Rows lines
	int32_t		s32Lines = 0;
	int32_t		s32Col = 0;
	int32_t		s32Len;
	int32_t		y;
	int32_t		n;
	int32_t		r;
	uint64_t	u64Total;
	uint64_t	u64PrevSeq = (uint64_t)-1;
	uint32_t	u32Len;
	uint32_t	i;
	uint8_t		c;
	char*		pszLine;

	uint8_t		u8Highlight = Highlight(pWin);
	BOOL		bTelnet = IsTelnet(pWin);
	VTState_t	tsVT;
	int32_t		s32Show;
	uint32_t	u32Want = MIN((uint32_t)(s32Rows * s32Cols * 2), (uint32_t)SCRATCH_SIZE);
	uint64_t	u64From;

	// The colours where the tail starts: those its line starts in, then the line's bytes before
	// the tail (when they fit in the scratch) - an <Esc>[..m there still counts
	//
	u64Total = TotalBytes(pWin);
	u64From = (u64Total > u32Want) ? (u64Total - u32Want) : 0;
	VT_Reset(&tsVT, VT_ATTR_DEFAULT);
	if (pWin->pu64Lines && pWin->pu32LineAttr && pWin->u32Lines)
	{
		uint32_t u32Line = LineAt(pWin, u64From);
		uint64_t u64Gap = u64From - pWin->pu64Lines[u32Line];

		VT_Reset(&tsVT, pWin->pu32LineAttr[u32Line]);
		if (u64Gap && (u64Gap <= SCRATCH_SIZE))
		{
			uint32_t u32Gap = Fetch(pWin, pWin->pu64Lines[u32Line], (uint32_t)u64Gap);
			for (i = 0; i < u32Gap; ++i)
				VT_Feed(&tsVT, pu8Scratch[i], bTelnet);
		}
	}

	u32Len = Tail(pWin, u32Want, &u64Total);
	uint64_t u64Base = u64Total - u32Len;												// Capture offset of pu8Scratch[0]

	// Build the lines (each character remembers which CBuffer it came from, and its colours;
	// escape sequences and Telnet bytes aren't shown)
	//
	szTermLines[0][0] = 0;
	for (i = 0; i < u32Len; ++i)
	{
		s32Show = VT_Feed(&tsVT, pu8Scratch[i], bTelnet);
		if (s32Show == VT_SHOW_NOTHING)
			continue;
		c = (uint8_t)s32Show;
		if (c == '\r')
			continue;
		if ((c == '\n') || (s32Col >= s32Cols))
		{
			szTermLines[s32Line][s32Col] = 0;
			s32Line = (s32Line + 1) % s32Rows;
			s32Lines = MIN(s32Lines + 1, s32Rows);
			s32Col = 0;
			szTermLines[s32Line][0] = 0;
			if (c == '\n')
				continue;
		}
		u16TermBlocks[s32Line][s32Col] = pu16Block[i];
		u64TermOffs[s32Line][s32Col] = u64Base + i;
		u32TermAttrs[s32Line][s32Col] = tsVT.u32Attr;
		szTermLines[s32Line][s32Col++] = (c == '\t') ? ' ' : (((c >= 32) && (c < 127)) ? (char)c : '.');
	}
	szTermLines[s32Line][s32Col] = 0;
	if (s32Col)
		s32Lines = MIN(s32Lines + 1, s32Rows);
	else
		s32Line = (s32Line + s32Rows - 1) % s32Rows;								// The last line is empty - end on the one before

	// Draw them, oldest at the top: arrival time, shading per CBuffer, then the text
	//
	if ((s32Col == 0) && (s32Lines >= s32Rows))
		s32Lines = s32Rows - 1;														// Leave the cursor's (empty) line on screen
	UI_DrawLine(pDS, xText - HALF(s32CharW), rBody.top + 2, xText - HALF(s32CharW), rBody.bottom - 2, pPenLineDim);
	y = rBody.top + 4;
	HitTermStart(pWin, rBody, xText, y, s32Lines, s32Cols);
	for (n = s32Lines - 1; n >= 0; --n)
	{
		r = (s32Line - n + s32Rows) % s32Rows;
		pszLine = szTermLines[r];
		s32Len = (int32_t)strlen(pszLine);
		if (s32Len)
		{
			// When the line's first character arrived (brighter when it starts a new CBuffer)
			//
			RenderTime(pDS, pWin, xTime, y, u16TermBlocks[r][0], &u64PrevSeq);

			RenderShade(pDS, (float)xText, y, u16TermBlocks[r], (uint32_t)s32Len, fCharW, fCharW);
		}
		HitTermRow(pWin, pDS, s32Lines - 1 - n, u64TermOffs[r], s32Len, xText, y);			// Remember where its bytes are; the selection behind them

		RenderLine(pDS, pszLine, u32TermAttrs[r], xText, y, u8Highlight);						// Its colours, or as the Connection's Highlight says
		y += s32CharH;
	}

	// Where the next received character goes - a steady outline (the blinking cursor is the input line's)
	//
	y = rBody.top + 4 + ((s32Col == 0) ? s32Lines : (MAX(s32Lines, 1) - 1)) * s32CharH;		// After a LF it sits on the next line
	UI_DrawRect(pDS, xText + (int32_t)((float)s32Col * fCharW), y + 1, s32CharW, s32CharH - 2, pPenLineDim);
}
// RenderTerm()


// ************************************************************************************************
//
//	Function:	RenderHex
//
//	Usage:		Binary view - arrival time, offset, 16 bytes in hex, the same bytes as ASCII;
//				newest row at the bottom
//
//	Notes:		Rows sit on 16 byte boundaries of the whole capture, so offsets line up.
//				The time is when the row's first byte arrived; every other CBuffer's bytes
//				are shaded in both the hex and the ASCII columns.
//
// ************************************************************************************************
//
void CPanelCanvas::RenderHex(CSurface* pDS, SessionWin_t* pWin, Rect_t rBody)
{
	static const char	cHex[] = "0123456789ABCDEF";
	static const char*	szRuler = "00 01 02 03 04 05 06 07  08 09 0A 0B 0C 0D 0E 0F";
	int32_t				s32Rows = MAX(1, (HEIGHT(rBody) - 8) / s32CharH);
	int32_t				xTime = rBody.left + 8;
	int32_t				xOff = xTime + TimeCols(pWin) * s32CharW;
	int32_t				xHex = xOff + 10 * s32CharW;
	int32_t				xAsc = xHex + (int32_t)UI_TextWidth(pDS, (char*)szRuler, CFont::pFontMonoNormal) + 2 * s32CharW;
	float				fHexPitch = (float)UI_TextWidth(pDS, (char*)szRuler, CFont::pFontMonoNormal) / 49.0f;	// One character of the ruler
	int32_t				y;
	uint64_t			u64Total;
	uint64_t			u64First;										// Capture offset of pu8Scratch[0]
	uint64_t			u64Row;
	uint64_t			u64PrevSeq = (uint64_t)-1;
	uint32_t			u32Len;
	uint32_t			u32Skip;
	uint32_t			u32InRow;
	uint32_t			i;
	uint32_t			j;
	uint8_t				c;

	char				szOff[24];
	char				szHex[HEX_PER_ROW * 3 + 4];
	char				szAsc[HEX_PER_ROW + 4];

	if (!pWin->bFollow)																// Scrolled back: the rows from s64Top
	{
		int64_t	s64Total;
		int64_t	s64Visible;
		int64_t	s64Top;

		ScrollMetrics(pWin, &s64Total, &s64Visible, &s64Top);
		u64First = (uint64_t)s64Top * HEX_PER_ROW;
		u32Len = Fetch(pWin, u64First, (uint32_t)(MAX(1, s32Rows - 1) * HEX_PER_ROW));
		u32Skip = 0;
	}
	else
	{
		u32Len = Tail(pWin, (uint32_t)((s32Rows + 1) * HEX_PER_ROW), &u64Total);
		u64First = u64Total - u32Len;
		u32Skip = 0;
	}
	if (u32Len == 0)
	{
		UI_DrawText(pDS, "-- WAITING FOR DATA --", rBody.left + 8, rBody.top + 4, DT_LEFT | DT_TOP | DT_NOPREFIX, cTextDim, CFont::pFontMonoNormal);
		return;
	}

	// Following: start on a row boundary, only the rows that fit under the ruler
	//
	if (pWin->bFollow)
	{
		u32Skip = (uint32_t)((HEX_PER_ROW - (u64First % HEX_PER_ROW)) % HEX_PER_ROW);
		if (u32Skip >= u32Len)
			u32Skip = 0;

		uint32_t	u32RowsHave = (u32Len - u32Skip + HEX_PER_ROW - 1) / HEX_PER_ROW;
		uint32_t	u32RowsFit = (uint32_t)MAX(1, s32Rows - 1);						// Under the ruler
		if (u32RowsHave > u32RowsFit)
			u32Skip += (u32RowsHave - u32RowsFit) * HEX_PER_ROW;
	}

	// Column ruler
	//
	y = rBody.top + 4;
	if (TimeCols(pWin))
		UI_DrawText(pDS, "TIME", xTime, y, DT_LEFT | DT_TOP | DT_NOPREFIX, cLineDim, CFont::pFontMonoNormal);
	UI_DrawText(pDS, "OFFSET", xOff, y, DT_LEFT | DT_TOP | DT_NOPREFIX, cLineDim, CFont::pFontMonoNormal);
	UI_DrawText(pDS, szRuler, xHex, y, DT_LEFT | DT_TOP | DT_NOPREFIX, cLineDim, CFont::pFontMonoNormal);
	UI_DrawText(pDS, "ASCII", xAsc, y, DT_LEFT | DT_TOP | DT_NOPREFIX, cLineDim, CFont::pFontMonoNormal);
	y += s32CharH;

	// Where the bytes are, for the mouse (Ctrl co-ordinates)
	//
	uint64_t	u64Lo = 0;
	uint64_t	u64Hi = 0;
	BOOL		bSel = SelRange(pWin, &u64Lo, &u64Hi);
	{
		pWin->u8HitView = SESSION_VIEW_HEX;
		pWin->s32HitX0 = xHex - rSurface.left;
		pWin->s32HitXAsc = xAsc - rSurface.left;
		pWin->s32HitY0 = y - rSurface.top;
		pWin->fHitPitch = fHexPitch;
		pWin->u64HitFirst = u64First + u32Skip;
		pWin->u64HitEnd = u64First + u32Len;
		pWin->s32HitRows = (int32_t)((u32Len - u32Skip + HEX_PER_ROW - 1) / HEX_PER_ROW);
	}

	// Rows
	//
	for (i = u32Skip; i < u32Len; i += HEX_PER_ROW)
	{
		u64Row = u64First + i;
		u32InRow = MIN((uint32_t)HEX_PER_ROW, u32Len - i);

		// Shading - per CBuffer, behind the hex (two halves) and the ASCII
		//
		RenderShade(pDS, (float)xHex, y, &pu16Block[i], MIN(u32InRow, 8U), 2.0f * fHexPitch, 3.0f * fHexPitch);
		if (u32InRow > 8)
			RenderShade(pDS, (float)xHex + 25.0f * fHexPitch, y, &pu16Block[i + 8], u32InRow - 8, 2.0f * fHexPitch, 3.0f * fHexPitch);
		RenderShade(pDS, (float)xAsc, y, &pu16Block[i], u32InRow, fCharW, fCharW);

		// The selection, over the shading (hex cells join up within each half row)
		//
		if (bSel && (u64Row + u32InRow > u64Lo) && (u64Row <= u64Hi))
		{
			for (j = 0; j < u32InRow; ++j)
			{
				uint64_t u64B = u64Row + j;
				if ((u64B < u64Lo) || (u64B > u64Hi))
					continue;
				float	fH = (float)xHex + (float)(j * 3 + ((j >= 8) ? 1 : 0)) * fHexPitch;
				BOOL	bJoin = (j + 1 < u32InRow) && (j != 7) && (u64B + 1 <= u64Hi);
				UI_FillRect(pDS, (int32_t)fH - 2, y, (int32_t)((bJoin ? 3.0f : 2.0f) * fHexPitch) + (bJoin ? 0 : 4), s32CharH, pBrushSel);
				UI_FillRect(pDS, xAsc + (int32_t)((float)j * fCharW), y, (int32_t)(fCharW + 0.99f), s32CharH, pBrushSel);
			}
		}

		// Time (when the row's first byte arrived) and offset
		//
		RenderTime(pDS, pWin, xTime, y, pu16Block[i], &u64PrevSeq);

		for (j = 0; j < 8; ++j)															// %08llX, by hand
			szOff[j] = cHex[(u64Row >> (28 - j * 4)) & 0x0F];
		szOff[8] = 0;

		for (j = 0; j < HEX_PER_ROW; ++j)
		{
			char* pH = &szHex[j * 3 + ((j >= 8) ? 1 : 0)];
			if (j < u32InRow)
			{
				c = pu8Scratch[i + j];
				pH[0] = cHex[c >> 4];
				pH[1] = cHex[c & 0x0F];
				szAsc[j] = ((c >= 32) && (c < 127)) ? (char)c : '.';
			}
			else
			{
				pH[0] = ' ';
				pH[1] = ' ';
				szAsc[j] = ' ';
			}
			pH[2] = ' ';
		}
		szHex[8 * 3] = ' ';
		szHex[HEX_PER_ROW * 3 + 1] = 0;
		szAsc[HEX_PER_ROW] = 0;

		UI_DrawText(pDS, szOff, xOff, y, DT_LEFT | DT_TOP | DT_NOPREFIX, cTextDim, CFont::pFontMonoNormal);
		UI_DrawText(pDS, szHex, xHex, y, DT_LEFT | DT_TOP | DT_NOPREFIX, cText, CFont::pFontMonoNormal);
		UI_DrawText(pDS, szAsc, xAsc, y, DT_LEFT | DT_TOP | DT_NOPREFIX, cLineBright, CFont::pFontMonoNormal);
		y += s32CharH;
	}

	// Separators
	//
	UI_DrawLine(pDS, xOff - s32CharW, rBody.top + 2, xOff - s32CharW, rBody.bottom - 2, pPenLineDim);
	UI_DrawLine(pDS, xHex - s32CharW, rBody.top + 2, xHex - s32CharW, rBody.bottom - 2, pPenLineDim);
	UI_DrawLine(pDS, xAsc - s32CharW, rBody.top + 2, xAsc - s32CharW, rBody.bottom - 2, pPenLineDim);
}
// RenderHex()

// PanelCanvas.cpp
