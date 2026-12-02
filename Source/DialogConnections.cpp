// ************************************************************************************************
//
//	Copyright (C) 2026 - ChimeraTekk (Syntactics)
//
//	File:		DialogConnections.cpp
//
//	Author:		A. Jones
//
//	Date:		28 Nov/2026
//
//	Brief:		Connections - add, delete and change the named Connections
//
//	Notes:		See DialogConnections.hpp. Modal, the same arrangement as BrainStorm's dialogs,
//				and on the process Thread like every Panel.
//
//				Everything is placed on the boxes in DlgSerial / DlgEthernet / DlgBluetooth
//				(690x350, the last 15 or so pixels right and bottom are shadow).
//
//				A drop down list is drawn by the Dialog itself, over the fields below it. While
//				it's open, the Edits it covers are hidden and the Dialog draws their text.
//
// ************************************************************************************************

// *** I N C L U D E S ****************************************************************************

#include "Project.hpp"
#include "DialogConnections.hpp"
#include "PanelCanvas.hpp"
#include "Connection.hpp"
#include "Monitor.hpp"
#include "Serial.hpp"
#include "Session.hpp"

#include <iphlpapi.h>

extern "C" {
	#include "Strings.h"
	#include "Log.h"
}

#pragma comment(lib, "iphlpapi.lib")


// *** D E F I N E S ******************************************************************************

#define DLGCON_W						690				// The art
#define DLGCON_H						350
#define DLGCON_CAPTION_H				27
#define DLGCON_ARROW_W					24				// A drop down's arrow, right end of the field
#define DLGCON_PICK_ROW_H				24
#define DLGCON_PICK_ROWS				8				// Showing at once (the wheel scrolls the rest)

#define KEY_HELD(VK)					((GetKeyState(VK) & 0x8000) != 0)


// *** C O N S T S ********************************************************************************

static const COLORREF					cDlgText = COLOR_RGB(222, 222, 222);
static const COLORREF					cDlgDim = COLOR_RGB(140, 140, 140);
static const COLORREF					cDlgAccent = COLOR_RGB(255, 168, 0);		// The art's orange
static const COLORREF					cDlgProblem = COLOR_RGB(255, 110, 100);

// Field value rects (inside the art's boxes) - DLGCON_FIELD_xxx order
//
static const RECT						rDlgField[DLGCON_FIELDS] = {
	{  18,  80, 559, 110 },					// Name			(+, - and Open are to its right)
	{  17, 152, 122, 182 },					// Port
	{ 148, 152, 300, 182 },					// Baud
	{ 326, 152, 419, 182 },					// Parity
	{ 445, 152, 538, 182 },					// Data Bits
	{ 564, 152, 657, 182 },					// Stop Bits
	{  66, 285, 226, 313 },					// Flow			(Options)
	{  18, 152, 657, 182 },					// Adapter
	{ 523, 213, 657, 243 },					// Type
	{ 340, 285, 510, 313 },					// Highlight	(Options, every tab - FieldRect() moves it per tab)
};

static const RECT						rDlgLocalPort = {  18, 213, 102, 243 };
static const RECT						rDlgRemoteAddress = { 127, 213, 389, 243 };
static const RECT						rDlgRemotePort = { 414, 213, 498, 243 };

static const uint32_t					u32DlgBauds[] = { 300, 1200, 2400, 4800, 9600, 14400, 19200, 38400, 57600, 115200, 230400, 460800, 921600 };


// ************************************************************************************************
// ***                                   CDialogConnections                                     ***
// ************************************************************************************************

// ************************************************************************************************
//
//	Function:	Constructor
//
//	Notes:		Created hidden - Open() shows it
//
// ************************************************************************************************
//
CDialogConnections::CDialogConnections(CCtrl* pMyParent) : CDialog(pMyParent, (char*)"DialogConnections", PANEL_CLASS_DIALOG_CONNECTIONS)
{
	RECT	rect;

	this->bModal = TRUE;
	this->pCur = NULL;
	this->s32Tab = CONNECTION_SERIAL;
	this->rBoundsDragStart = { -1, -1, -1, -1 };
	this->ptDragStart = { -1, -1 };
	this->s32Drag = 0;
	this->szNameProblem[0] = 0;
	this->s32PickField = DLGCON_FIELD_NONE;
	this->s32PickItems = 0;
	this->s32PickTop = 0;

	// Pens and Brushes (made once - New() isn't pooled)
	//
	this->pBrushField = CBrush::New(COLOR_RGB(10, 10, 10));						// As Check-1x2-01's box
	this->pBrushFieldHot = CBrush::New(COLOR_RGB(40, 30, 8));
	this->pBrushPick = CBrush::New(COLOR_RGB(10, 10, 10));
	this->pBrushPickHot = CBrush::New(COLOR_RGB(48, 36, 8));
	this->pBrushAccent = CBrush::New(cDlgAccent);
	this->pBrushDim = CBrush::New(cDlgDim);
	this->pPenAccent = CPen::New(PS_SOLID, 1.0f, cDlgAccent);
	this->pPenEdge = CPen::New(PS_SOLID, 1.0f, COLOR_RGB(80, 80, 80));			// As Check-1x2-01's edge
	this->pPenAccent2 = CPen::New(PS_SOLID, 2.0f, cDlgAccent);
	this->pPenText2 = CPen::New(PS_SOLID, 2.0f, cDlgText);
	this->pPenDim2 = CPen::New(PS_SOLID, 2.0f, cDlgDim);
	this->pBrushOpen = CBrush::New(COLOR_RGB(110, 210, 120));					// Go

	this->rClose = UI_RectSet(DLGCON_W - 15 - 30, 0, DLGCON_W - 15, DLGCON_CAPTION_H);
	this->rTab[CONNECTION_SERIAL] = UI_RectSet(0, 28, 145, 58);
	this->rTab[CONNECTION_ETHERNET] = UI_RectSet(145, 28, 290, 58);
	this->rTab[CONNECTION_BLUETOOTH] = UI_RectSet(290, 28, 440, 58);
	this->rAdd = UI_RectSet(566, 82, 592, 108);
	this->rDelete = UI_RectSet(598, 82, 624, 108);
	this->rOpen = UI_RectSet(630, 82, 656, 108);
	this->szOpenProblem[0] = 0;

	rect.left = 100;
	rect.top = 100;
	rect.right = rect.left + DLGCON_W;
	rect.bottom = rect.top + DLGCON_H;
	SetBounds(&rect);

	// The Edits (the drop down ones leave room for their arrow)
	//
	pEditName = NewEdit("EditName", UI_RectSet(rDlgField[DLGCON_FIELD_NAME].left, rDlgField[DLGCON_FIELD_NAME].top, rDlgField[DLGCON_FIELD_NAME].right - DLGCON_ARROW_W - 2, rDlgField[DLGCON_FIELD_NAME].bottom));
	pEditPort = NewEdit("EditPort", UI_RectSet(rDlgField[DLGCON_FIELD_PORT].left, rDlgField[DLGCON_FIELD_PORT].top, rDlgField[DLGCON_FIELD_PORT].right - DLGCON_ARROW_W - 2, rDlgField[DLGCON_FIELD_PORT].bottom));
	pEditBaud = NewEdit("EditBaud", UI_RectSet(rDlgField[DLGCON_FIELD_BAUD].left, rDlgField[DLGCON_FIELD_BAUD].top, rDlgField[DLGCON_FIELD_BAUD].right - DLGCON_ARROW_W - 2, rDlgField[DLGCON_FIELD_BAUD].bottom));
	pEditAdapter = NewEdit("EditAdapter", UI_RectSet(rDlgField[DLGCON_FIELD_ADAPTER].left, rDlgField[DLGCON_FIELD_ADAPTER].top, rDlgField[DLGCON_FIELD_ADAPTER].right - DLGCON_ARROW_W - 2, rDlgField[DLGCON_FIELD_ADAPTER].bottom));
	pEditLocalPort = NewEdit("EditLocalPort", rDlgLocalPort);
	pEditRemoteAddress = NewEdit("EditRemoteAddress", rDlgRemoteAddress);
	pEditRemotePort = NewEdit("EditRemotePort", rDlgRemotePort);

	rEditHome[0] = pEditName->rBounds;												// Where each lives (Layout() parks the hidden ones)
	rEditHome[1] = pEditPort->rBounds;
	rEditHome[2] = pEditBaud->rBounds;
	rEditHome[3] = pEditAdapter->rBounds;
	rEditHome[4] = pEditLocalPort->rBounds;
	rEditHome[5] = pEditRemoteAddress->rBounds;
	rEditHome[6] = pEditRemotePort->rBounds;

	pEditName->SetMaxLen(CONNECTION_NAME_MAX - 1);
	pEditPort->SetMaxLen(CONNECTION_NAME_MAX - 1);
	pEditBaud->SetMaxLen(8);
	pEditAdapter->SetMaxLen(CONNECTION_ADDRESS_MAX - 1);
	pEditLocalPort->SetMaxLen(5);
	pEditRemoteAddress->SetMaxLen(CONNECTION_ADDRESS_MAX - 1);
	pEditRemotePort->SetMaxLen(5);

	// Options (placed per tab by Layout())
	//
	pCheckTelnet = NewCheck("CheckTelnet", 0, 0);

	Layout();
}
// CDialogConnections()


CDialogConnections::~CDialogConnections()
{
}
// ~CDialogConnections()


// ************************************************************************************************
//
//	Function:	NewEdit / NewCheck
//
//	Notes:		The same look as BrainStorm's dialog Edits, a shade darker to sit in the art's boxes
//
// ************************************************************************************************
//
CCtrlEdit* CDialogConnections::NewEdit(const char* szCtrlName, Rect_t r)
{
	CCtrlEdit*	pEdit = new CCtrlEdit(this, (char*)szCtrlName, 0);

	pEdit->SetBounds(&r);
	pEdit->SetColorFore(COLOR_RGB(255, 255, 255));
	pEdit->SetColorBack(COLOR_RGB(10, 10, 10));							// As Check-1x2-01's box
	pEdit->SetColorEditBack(COLOR_RGB(10, 10, 10));
	pEdit->SetCursorColor(cDlgAccent);
	pEdit->SetFont(CFont::pFontNormal);
	pEdit->SetMaxLen(CTRL_EDIT_MAX_TEXT - 1);

	return pEdit;
}
// NewEdit()


CCtrlCheck* CDialogConnections::NewCheck(const char* szCtrlName, int32_t x, int32_t y)
{
	CCtrlCheck*	pCheck = new CCtrlCheck(this, (char*)szCtrlName);
	RECT		rect = { x, y, x + 34, y + CTRL_CHECK_HEIGHT };						// Just the box - the Dialog draws the label

	pCheck->SetBounds(&rect);

	return pCheck;
}
// NewCheck()


// ************************************************************************************************
//
//	Function:	_CursorHitTest
//
// ************************************************************************************************
//
int32_t CDialogConnections::_CursorHitTest(void)
{
	if (IsVisible() == FALSE)
		return HTNOWHERE;
	if (UI_PtInRect(rClose, ptMouseCtrl))
		return HTCLOSE;
	if ((ptMouseCtrl.y >= 0) && (ptMouseCtrl.y < DLGCON_CAPTION_H))
		return HTCAPTION;

	return HTCLIENT;
}
// _CursorHitTest()


// ************************************************************************************************
//
//	Function:	Open
//
//	Usage:		Shows the Dialog on the first Connection (or the one it was last on), centred
//
// ************************************************************************************************
//
BOOL CDialogConnections::Open(void)
{
	RECT	rect;

	if ((pCur == NULL) || (CConnection::IndexOf(pCur) < 0))
		pCur = CConnection::pConnections;
	Select(pCur);

	rect.left = (pMonitor->W - W) / 2;
	rect.top = (pMonitor->H - H) / 2;
	rect.right = rect.left + W;
	rect.bottom = rect.top + H;
	SetBounds(&rect);

	SetVisible(TRUE);
	pMonitor->BringToTop(this);

	return TRUE;
}
// Open()


// ************************************************************************************************
//
//	Function:	OpenFor
//
//	Usage:		The Setup button on a Session window - open the Dialog on that Session's Connection
//
//	Params:		pSession	- The Session
//
//	Notes:		Its own Connection if it was opened from one; else the Serial Connection on the same
//				COM port; else a new Connection made from the port's settings (named after the
//				port), which the Session is then linked to. Changes apply to the Connection - the
//				open port keeps its settings until the Session is opened again.
//
// ************************************************************************************************
//
BOOL CDialogConnections::OpenFor(CSession* pSession)
{
	CConnection*	pC = NULL;
	CPort*			pPort = pSession ? pSession->pPort : NULL;

	if (pSession == NULL)
		return Open();

	if (pSession->szConnection[0])
		pC = CConnection::Find(pSession->szConnection);
	if ((pC == NULL) && pPort && pPort->pSerial)
		pC = CConnection::FindByPort(pPort->szPhysicalName);

	if ((pC == NULL) && pPort && (pPort->pSerial || pPort->pSocket))
	{
		pC = CConnection::Add(pPort->szPhysicalName, pPort->pSerial ? CONNECTION_SERIAL : CONNECTION_ETHERNET);
		if (pPort->pSerial)
		{
			SerialConfig_t* pCfg = &pPort->pSerial->tsConfig;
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
			pC->u8SokType = pCfg->u8Type;
			strncpy_s(pC->szAdapter, sizeof(pC->szAdapter), pCfg->szLocalAddress, _TRUNCATE);
			pC->u16LocalPort = pCfg->u16LocalPort;
			strncpy_s(pC->szRemoteAddress, sizeof(pC->szRemoteAddress), pCfg->szRemoteAddress, _TRUNCATE);
			pC->u16RemotePort = pCfg->u16RemotePort;
		}
		LogPrintf(LOG_INFO, "Connections: '%s' made from %s's settings", pC->szName, pPort->szPhysicalName);
	}

	if (pC)
	{
		strncpy_s(pSession->szConnection, sizeof(pSession->szConnection), pC->szName, _TRUNCATE);
		pCur = pC;
	}

	return Open();
}
// OpenFor()

// ************************************************************************************************
//
//	Function:	Close
//
//	Usage:		Takes the last edits, saves the .terminus file, hides the Dialog
//
// ************************************************************************************************
//
BOOL CDialogConnections::Close(void)
{
	s32PickField = DLGCON_FIELD_NONE;
	FromControls();

	pEditName->EndEdit();
	pEditPort->EndEdit();
	pEditBaud->EndEdit();
	pEditAdapter->EndEdit();
	pEditLocalPort->EndEdit();
	pEditRemoteAddress->EndEdit();
	pEditRemotePort->EndEdit();

	CConnection::Save(CConnection::DefaultSpec());

	pMonitor->SendToBottom(this, TRUE);

	return TRUE;
}
// Close()


// ************************************************************************************************
//
//	Function:	Select
//
//	Usage:		Edit another Connection (its tab comes up)
//
// ************************************************************************************************
//
void CDialogConnections::Select(CConnection* pConnection)
{
	if (pCur && (pConnection != pCur) && (CConnection::IndexOf(pCur) >= 0))
		FromControls();

	pCur = pConnection;
	szNameProblem[0] = 0;
	szOpenProblem[0] = 0;
	if (pCur)
		s32Tab = pCur->u8Type;

	ToControls();
	Layout();
}
// Select()


// ************************************************************************************************
//
//	Function:	SetTab
//
//	Usage:		Show another tab - the Connection becomes that Type
//
// ************************************************************************************************
//
void CDialogConnections::SetTab(int32_t s32NewTab)
{
	if ((s32NewTab < 0) || (s32NewTab >= CONNECTION_TYPES))
		return;

	FromControls();
	s32Tab = s32NewTab;
	if (pCur)
		pCur->u8Type = (uint8_t)s32NewTab;
	s32PickField = DLGCON_FIELD_NONE;
	Layout();
}
// SetTab()


// ************************************************************************************************
//
//	Function:	Layout
//
//	Usage:		Which Edits / Checks show (the tab, a Connection or not, a drop down over them)
//
// ************************************************************************************************
//
void CDialogConnections::Layout(void)
{
	BOOL		bAny = (pCur != NULL);
	BOOL		bSerial = bAny && (s32Tab == CONNECTION_SERIAL);
	BOOL		bEthernet = bAny && (s32Tab == CONNECTION_ETHERNET);
	Rect_t		rPick = PickRect();
	CCtrlEdit*	pEdits[7] = { pEditName, pEditPort, pEditBaud, pEditAdapter, pEditLocalPort, pEditRemoteAddress, pEditRemotePort };
	BOOL		bShow[7] = { bAny, bSerial, bSerial, bEthernet, bEthernet, bEthernet, bEthernet };
	RECT		rect;
	int			n;

	RECT		rAway = { -2000, -2000, -1990, -1990 };								// Hidden Ctrls still take clicks on their bounds - park them off the Dialog
	BOOL		bOn;

	for (n = 0; n < 7; ++n)
	{
		if (bShow[n] && (s32PickField != DLGCON_FIELD_NONE) && UI_RectIntersect(rEditHome[n], rPick))
			bShow[n] = FALSE;														// Under the open drop down - drawn by RenderField()
		if (!bShow[n])
			pEdits[n]->EndEdit();
		pEdits[n]->SetBounds(bShow[n] ? &rEditHome[n] : &rAway);
		pEdits[n]->SetVisible(bShow[n]);
	}

	// Options: Telnet on Ethernet (the Highlight drop down is a field - see FieldRect())
	//
	rect.top = 284;
	rect.bottom = rect.top + CTRL_CHECK_HEIGHT;
	rect.left = 22;
	rect.right = rect.left + 34;
	rCheckTelnet = rect;
	bOn = bEthernet && !UI_RectIntersect(rect, rPick);
	pCheckTelnet->SetBounds(bOn ? &rect : &rAway);
	pCheckTelnet->SetVisible(bOn);
}
// Layout()


// ************************************************************************************************
//
//	Function:	ToControls / FromControls
//
//	Usage:		The Connection -> the Edits and Checks, and back
//
//	Notes:		FromControls() runs every frame, so the Name drop down and the file are always
//				current. A name already used by another Connection (or empty) isn't taken - the
//				reason shows under the Name until it's fixed.
//
// ************************************************************************************************
//
void CDialogConnections::ToControls(void)
{
	char	szText[32];

	if (pCur == NULL)
	{
		pEditName->SetText((char*)"");
		return;
	}

	pEditName->SetText(pCur->szName);
	pEditPort->SetText(pCur->szPort);
	SPrintf(szText, "%u", (unsigned)pCur->u32Baud);
	pEditBaud->SetText(szText);
	pEditAdapter->SetText(pCur->szAdapter);
	SPrintf(szText, "%u", (unsigned)pCur->u16LocalPort);
	pEditLocalPort->SetText(szText);
	pEditRemoteAddress->SetText(pCur->szRemoteAddress);
	SPrintf(szText, "%u", (unsigned)pCur->u16RemotePort);
	pEditRemotePort->SetText(szText);

	pCheckTelnet->bChecked = pCur->bTelnet;
}
// ToControls()


void CDialogConnections::FromControls(void)
{
	char			szTyped[CONNECTION_NAME_MAX];
	CConnection*	pOther;
	uint32_t		u32Baud;
	char*			p;

	if ((pCur == NULL) || (CConnection::IndexOf(pCur) < 0))
		return;

	// Name - trimmed, not empty, not another's
	//
	strncpy_s(szTyped, sizeof(szTyped), pEditName->szTextBuffer, _TRUNCATE);
	for (p = szTyped + strlen(szTyped); (p > szTyped) && (p[-1] == ' '); --p)
		p[-1] = 0;
	for (p = szTyped; *p == ' '; ++p)
		;
	pOther = CConnection::Find(p);
	if (*p == 0)
		StringCopy(szNameProblem, "A connection needs a name");
	else if (pOther && (pOther != pCur))
		StringCopy(szNameProblem, "Another connection already has that name");
	else
	{
		szNameProblem[0] = 0;
		strncpy_s(pCur->szName, sizeof(pCur->szName), p, _TRUNCATE);
	}

	// Serial
	//
	strncpy_s(pCur->szPort, sizeof(pCur->szPort), pEditPort->szTextBuffer, _TRUNCATE);
	u32Baud = (uint32_t)strtoul(pEditBaud->szTextBuffer, NULL, 10);
	if (u32Baud)
		pCur->u32Baud = u32Baud;

	// Ethernet
	//
	strncpy_s(pCur->szAdapter, sizeof(pCur->szAdapter), pEditAdapter->szTextBuffer, _TRUNCATE);
	pCur->u16LocalPort = (uint16_t)LIMIT(atoi(pEditLocalPort->szTextBuffer), 0, 65535);
	strncpy_s(pCur->szRemoteAddress, sizeof(pCur->szRemoteAddress), pEditRemoteAddress->szTextBuffer, _TRUNCATE);
	pCur->u16RemotePort = (uint16_t)LIMIT(atoi(pEditRemotePort->szTextBuffer), 0, 65535);

	// Options
	//
	pCur->bTelnet = pCheckTelnet->bChecked;
}
// FromControls()


// ************************************************************************************************
//
//	Function:	AddConnection / DeleteConnection
//
//	Notes:		+ makes "Connection" (or "Connection 2" ...) on the tab showing, ready to rename.
//				- removes the one showing and moves to the next (or the one before).
//
// ************************************************************************************************
//
void CDialogConnections::AddConnection(void)
{
	CConnection*	pNew;

	FromControls();
	pNew = CConnection::Add("Connection", (uint8_t)s32Tab);
	Select(pNew);
	pEditName->BeginEdit();
}
// AddConnection()


void CDialogConnections::DeleteConnection(void)
{
	CConnection*	pNextOne;
	int32_t			s32Index;

	if (pCur == NULL)
		return;

	s32Index = CConnection::IndexOf(pCur);
	pNextOne = pCur->pNext ? pCur->pNext : ((s32Index > 0) ? CConnection::At(s32Index - 1) : NULL);
	pEditName->EndEdit();
	CConnection::Remove(pCur);
	pCur = NULL;
	Select(pNextOne);
}
// DeleteConnection()


// ************************************************************************************************
//
//	Function:	Field helpers
//
// ************************************************************************************************
//
BOOL CDialogConnections::FieldShown(int32_t s32Field)
{
	if (pCur == NULL)
		return FALSE;

	switch (s32Field)
	{
		case DLGCON_FIELD_NAME:
		case DLGCON_FIELD_HIGHLIGHT:	return TRUE;
		case DLGCON_FIELD_PORT:
		case DLGCON_FIELD_BAUD:
		case DLGCON_FIELD_PARITY:
		case DLGCON_FIELD_DATABITS:
		case DLGCON_FIELD_STOPBITS:
		case DLGCON_FIELD_FLOW:		return (s32Tab == CONNECTION_SERIAL);
		case DLGCON_FIELD_ADAPTER:
		case DLGCON_FIELD_SOKTYPE:	return (s32Tab == CONNECTION_ETHERNET);
		default:					return FALSE;
	}
}
// FieldShown()


Rect_t CDialogConnections::FieldRect(int32_t s32Field)
{
	// Highlight sits in the Options where there's room on each tab (after Flow, after Telnet, at the start)
	//
	if (s32Field == DLGCON_FIELD_HIGHLIGHT)
	{
		int32_t x = (s32Tab == CONNECTION_SERIAL) ? 340 : ((s32Tab == CONNECTION_ETHERNET) ? 210 : 100);
		return UI_RectSet(x, rDlgField[s32Field].top, x + 170, rDlgField[s32Field].bottom);
	}

	return ((s32Field >= 0) && (s32Field < DLGCON_FIELDS)) ? rDlgField[s32Field] : UI_RectSet(0, 0, 0, 0);
}
// FieldRect()


Rect_t CDialogConnections::ArrowRect(int32_t s32Field)
{
	Rect_t	r = FieldRect(s32Field);

	r.left = r.right - DLGCON_ARROW_W;

	return r;
}
// ArrowRect()


CCtrlEdit* CDialogConnections::FieldEdit(int32_t s32Field)
{
	switch (s32Field)
	{
		case DLGCON_FIELD_NAME:		return pEditName;
		case DLGCON_FIELD_PORT:		return pEditPort;
		case DLGCON_FIELD_BAUD:		return pEditBaud;
		case DLGCON_FIELD_ADAPTER:	return pEditAdapter;
		default:					return NULL;
	}
}
// FieldEdit()


const char* CDialogConnections::FieldValue(int32_t s32Field, char* szDest)
{
	CCtrlEdit*	pEdit = FieldEdit(s32Field);

	szDest[0] = 0;
	if (pEdit)
		StringCopy(szDest, pEdit->szTextBuffer);
	else if (pCur)
	{
		switch (s32Field)
		{
			case DLGCON_FIELD_PARITY:
				StringCopy(szDest, (pCur->cParity == 'O') ? "Odd" : ((pCur->cParity == 'E') ? "Even" : ((pCur->cParity == 'M') ? "Mark" : ((pCur->cParity == 'S') ? "Space" : "None"))));
				break;
			case DLGCON_FIELD_DATABITS:
				SPrintf(szDest, "%u", (unsigned)pCur->u8DataBits);
				break;
			case DLGCON_FIELD_STOPBITS:
				StringCopy(szDest, (pCur->u8StopBits == 15) ? "1.5" : ((pCur->u8StopBits == 2) ? "2" : "1"));
				break;
			case DLGCON_FIELD_FLOW:
				StringCopy(szDest, (pCur->u8Flow == CONNECTION_FLOW_RTS_CTS) ? "RTS/CTS" : ((pCur->u8Flow == CONNECTION_FLOW_XON_XOFF) ? "XON/XOFF" : "None"));
				break;
			case DLGCON_FIELD_HIGHLIGHT:
				StringCopy(szDest, CConnection::HighlightName(pCur->u8Highlight));
				break;
			case DLGCON_FIELD_SOKTYPE:
				StringCopy(szDest, (pCur->u8SokType == CONNECTION_SOK_TCP_CLIENT) ? "TCP Client" : ((pCur->u8SokType == CONNECTION_SOK_TCP_SERVER) ? "TCP Server" : ((pCur->u8SokType == CONNECTION_SOK_MULTICAST) ? "Multicast" : "UDP")));
				break;
		}
	}

	return szDest;
}
// FieldValue()


// Which field a click on pt opens: the arrow of an Edit field, anywhere on a value-only field
//
int32_t CDialogConnections::FieldAt(POINT pt)
{
	int32_t	n;

	for (n = 0; n < DLGCON_FIELDS; ++n)
	{
		if (!FieldShown(n))
			continue;
		if (UI_PtInRect(FieldEdit(n) ? ArrowRect(n) : FieldRect(n), pt))
			return n;
	}

	return DLGCON_FIELD_NONE;
}
// FieldAt()


// ************************************************************************************************
//
//	Function:	OpenPick
//
//	Usage:		Open a field's drop down, filled with what it can be
//
// ************************************************************************************************
//
void CDialogConnections::OpenPick(int32_t s32Field)
{
	char			szPorts[DLGCON_PICK_MAX][MAX_NAME];
	CConnection*	pC;
	int32_t			n;
	uint8_t			u8Ports;

	FromControls();
	s32PickItems = 0;
	s32PickTop = 0;
	ZeroMemory(szPickNote, sizeof(szPickNote));

	auto AddItem = [&](const char* szText, const char* szValue, const char* szNote)
	{
		if (s32PickItems >= DLGCON_PICK_MAX)
			return;
		strncpy_s(szPickText[s32PickItems], CONNECTION_ADDRESS_MAX, szText, _TRUNCATE);
		strncpy_s(szPickValue[s32PickItems], CONNECTION_ADDRESS_MAX, szValue, _TRUNCATE);
		strncpy_s(szPickNote[s32PickItems], sizeof(szPickNote[0]), szNote ? szNote : "", _TRUNCATE);
		++s32PickItems;
	};

	switch (s32Field)
	{
		case DLGCON_FIELD_NAME:
			for (pC = CConnection::pConnections; pC; pC = pC->pNext)
				AddItem(pC->szName, pC->szName, CConnection::TypeName(pC->u8Type));
			break;

		case DLGCON_FIELD_PORT:
			u8Ports = CSerial::Enumerate(szPorts, DLGCON_PICK_MAX);
			for (n = 0; n < (int32_t)u8Ports; ++n)
				AddItem(szPorts[n], szPorts[n], NULL);
			if (u8Ports == 0)
				AddItem("(no COM ports)", "", NULL);
			break;

		case DLGCON_FIELD_BAUD:
			for (n = 0; n < (int32_t)(sizeof(u32DlgBauds) / sizeof(u32DlgBauds[0])); ++n)
			{
				char szBaud[16];
				SPrintf(szBaud, "%u", (unsigned)u32DlgBauds[n]);
				AddItem(szBaud, szBaud, NULL);
			}
			break;

		case DLGCON_FIELD_PARITY:
			AddItem("None", "N", NULL);
			AddItem("Odd", "O", NULL);
			AddItem("Even", "E", NULL);
			AddItem("Mark", "M", NULL);
			AddItem("Space", "S", NULL);
			break;

		case DLGCON_FIELD_DATABITS:
			AddItem("5", "5", NULL);
			AddItem("6", "6", NULL);
			AddItem("7", "7", NULL);
			AddItem("8", "8", NULL);
			break;

		case DLGCON_FIELD_STOPBITS:
			AddItem("1", "1", NULL);
			AddItem("1.5", "15", NULL);
			AddItem("2", "2", NULL);
			break;

		case DLGCON_FIELD_FLOW:
			AddItem("None", "0", NULL);
			AddItem("RTS/CTS", "1", "Hardware");
			AddItem("XON/XOFF", "2", "Software");
			break;

		case DLGCON_FIELD_ADAPTER:
		{
			ULONG					ulSize = 16 * 1024;
			IP_ADAPTER_ADDRESSES*	pAdapters = (IP_ADAPTER_ADDRESSES*)malloc(ulSize);
			IP_ADAPTER_ADDRESSES*	pA;
			IP_ADAPTER_UNICAST_ADDRESS* pU;
			char					szIP[64];
			char					szNote[32];

			AddItem("0.0.0.0", "0.0.0.0", "Any adapter");
			if (pAdapters && (GetAdaptersAddresses(AF_INET, GAA_FLAG_SKIP_ANYCAST | GAA_FLAG_SKIP_MULTICAST | GAA_FLAG_SKIP_DNS_SERVER, NULL, pAdapters, &ulSize) == ERROR_SUCCESS))
			{
				for (pA = pAdapters; pA; pA = pA->Next)
				{
					if (pA->OperStatus != IfOperStatusUp)
						continue;
					for (pU = pA->FirstUnicastAddress; pU; pU = pU->Next)
					{
						if (pU->Address.lpSockaddr->sa_family != AF_INET)
							continue;
						inet_ntop(AF_INET, &((SOCKADDR_IN*)pU->Address.lpSockaddr)->sin_addr, szIP, sizeof(szIP));
						WideCharToMultiByte(CP_ACP, 0, pA->FriendlyName, -1, szNote, sizeof(szNote) - 1, NULL, NULL);
						szNote[sizeof(szNote) - 1] = 0;
						AddItem(szIP, szIP, szNote);
					}
				}
			}
			free(pAdapters);
			break;
		}

		case DLGCON_FIELD_HIGHLIGHT:
			AddItem(CConnection::HighlightName(CONNECTION_HIGHLIGHT_NONE), "0", "Plain text");
			AddItem(CConnection::HighlightName(CONNECTION_HIGHLIGHT_NMEA), "1", "GPS, AIS");
			break;

		case DLGCON_FIELD_SOKTYPE:
			AddItem("UDP", "0", NULL);
			AddItem("TCP Client", "1", NULL);
			AddItem("TCP Server", "2", NULL);
			AddItem("Multicast", "3", "Remote = group");
			break;

		default:
			return;
	}

	s32PickField = s32Field;

	// Scrolled so the current value shows
	//
	{
		char	szValue[CONNECTION_ADDRESS_MAX];
		FieldValue(s32Field, szValue);
		for (n = 0; n < s32PickItems; ++n)
			if (_stricmp(szPickText[n], szValue) == 0)
				s32PickTop = LIMIT(n - PickRows() + 1, 0, MAX(0, s32PickItems - PickRows()));
	}

	Layout();																		// Hide the Edits it covers
}
// OpenPick()


// ************************************************************************************************
//
//	Function:	Pick
//
//	Usage:		An item in the open drop down was clicked
//
// ************************************************************************************************
//
void CDialogConnections::Pick(int32_t s32Item)
{
	int32_t		s32Field = s32PickField;
	const char*	szValue;
	CCtrlEdit*	pEdit;

	s32PickField = DLGCON_FIELD_NONE;
	if ((s32Item < 0) || (s32Item >= s32PickItems))
	{
		Layout();
		return;
	}
	szValue = szPickValue[s32Item];

	if (s32Field == DLGCON_FIELD_NAME)
	{
		Select(CConnection::Find(szValue));
		return;
	}

	pEdit = FieldEdit(s32Field);
	if (pEdit)
	{
		if (szValue[0])
			pEdit->SetText((char*)szValue);
	}
	else if (pCur)
	{
		switch (s32Field)
		{
			case DLGCON_FIELD_PARITY:	pCur->cParity = szValue[0];								break;
			case DLGCON_FIELD_DATABITS:	pCur->u8DataBits = (uint8_t)atoi(szValue);				break;
			case DLGCON_FIELD_STOPBITS:	pCur->u8StopBits = (uint8_t)atoi(szValue);				break;
			case DLGCON_FIELD_FLOW:		pCur->u8Flow = (uint8_t)atoi(szValue);					break;
			case DLGCON_FIELD_SOKTYPE:	pCur->u8SokType = (uint8_t)atoi(szValue);				break;
			case DLGCON_FIELD_HIGHLIGHT:	pCur->u8Highlight = (uint8_t)atoi(szValue);			break;
		}
	}

	FromControls();
	Layout();
}
// Pick()


// ************************************************************************************************
//
//	Function:	PickRect / PickAt
//
//	Usage:		Where the open drop down is drawn (under its field), and which item pt is on
//
// ************************************************************************************************
//
Rect_t CDialogConnections::PickRect(void)
{
	Rect_t	rField;
	Rect_t	r;
	int32_t	s32Rows = PickRows();
	int32_t	s32Below;

	if (s32PickField == DLGCON_FIELD_NONE)
		return UI_RectSet(0, 0, 0, 0);

	rField = FieldRect(s32PickField);
	s32Below = ((DLGCON_H - 18) - (rField.bottom + 1) - 2) / DLGCON_PICK_ROW_H;
	r.left = rField.left;
	r.right = MAX(rField.right, rField.left + 200);
	if (s32Rows <= s32Below)
	{
		r.top = rField.bottom + 1;
		r.bottom = r.top + s32Rows * DLGCON_PICK_ROW_H + 2;
	}
	else																			// Upward - there's more room above
	{
		r.bottom = rField.top - 1;
		r.top = r.bottom - (s32Rows * DLGCON_PICK_ROW_H + 2);
	}
	if (r.right > DLGCON_W - 18)
		r = UI_RectOffset(r, (DLGCON_W - 18) - r.right, 0);

	return r;
}
// PickRect()


// ************************************************************************************************
//
//	Function:	PickRows
//
//	Usage:		How many items the open drop down shows - all of them, up to DLGCON_PICK_ROWS,
//				and no more than fit in the Dialog below (or above) its field
//
// ************************************************************************************************
//
int32_t CDialogConnections::PickRows(void)
{
	Rect_t	rField;
	int32_t	s32Want = MIN(MAX(s32PickItems, 1), DLGCON_PICK_ROWS);
	int32_t	s32Below;
	int32_t	s32Above;

	if (s32PickField == DLGCON_FIELD_NONE)
		return 0;

	rField = FieldRect(s32PickField);
	s32Below = ((DLGCON_H - 18) - (rField.bottom + 1) - 2) / DLGCON_PICK_ROW_H;
	s32Above = ((rField.top - 1) - (DLGCON_CAPTION_H + 1) - 2) / DLGCON_PICK_ROW_H;

	if (s32Want <= s32Below)
		return s32Want;
	return MAX(1, MIN(s32Want, MAX(s32Below, s32Above)));
}
// PickRows()


int32_t CDialogConnections::PickAt(POINT pt)
{
	Rect_t	r = PickRect();
	int32_t	s32Row;

	if ((s32PickField == DLGCON_FIELD_NONE) || !UI_PtInRect(r, pt))
		return -1;

	s32Row = (pt.y - r.top - 1) / DLGCON_PICK_ROW_H;
	return ((s32PickTop + s32Row) < s32PickItems) ? (s32PickTop + s32Row) : -1;
}
// PickAt()


// ************************************************************************************************
//
//	Function:	HandleMouseLDown
//
//	Notes:		Modal - eats every click while shown. An open drop down sees the click first.
//
// ************************************************************************************************
//
BOOL CDialogConnections::HandleMouseLDown(POINT ptMonitor)
{
	BOOL	bHandled;
	POINT	pt;
	int32_t	n;

	if (IsVisible() == FALSE)														// Every Panel hears every click, shown or not
		return CCtrl::HandleMouseLDown(ptMonitor);

	pt = MonitorToCtrl(ptMonitor);

	// The open drop down
	//
	if (s32PickField != DLGCON_FIELD_NONE)
	{
		n = s32PickField;
		if (UI_PtInRect(PickRect(), pt))
			Pick(PickAt(pt));
		else
		{
			s32PickField = DLGCON_FIELD_NONE;
			Layout();
			if (FieldAt(pt) == n)
				return TRUE;														// Its own arrow - just close it
		}
		if (UI_PtInRect(PickRect(), pt) || !PtOnSurface(pt))
			return TRUE;
	}

	bHandled = CCtrl::HandleMouseLDown(ptMonitor);									// The Edits and Checks

	if (!bHandled && PtOnSurface(ptMouseCtrl) && IsAccessible())
	{
		pt = ptMouseCtrl;

		if (UI_PtInRect(rClose, pt))
			;																		// On release
		else if ((pt.y >= 0) && (pt.y < DLGCON_CAPTION_H))
		{
			s32Drag = HTCAPTION;
			rBoundsDragStart = rBounds;
			ptDragStart = ptMonitor;
		}
		else if (UI_PtInRect(rAdd, pt))
			AddConnection();
		else if (UI_PtInRect(rDelete, pt) && pCur)
			DeleteConnection();
		else if (UI_PtInRect(rOpen, pt) && pCur)
			OpenSession();
		else
		{
			for (n = 0; n < CONNECTION_TYPES; ++n)
				if (UI_PtInRect(rTab[n], pt))
					SetTab(n);

			n = FieldAt(pt);
			if (n != DLGCON_FIELD_NONE)
				OpenPick(n);
		}
		bHandled = TRUE;															// Eat it, we are Modal
	}
	else if (!bHandled)
	{
		PlaySound(L"SystemExclamation", NULL, SND_ASYNC);
		bHandled = TRUE;															// Eat it, we are Modal
	}

	return bHandled;
}
// HandleMouseLDown()


BOOL CDialogConnections::HandleMouseLUp(POINT ptMonitor)
{
	BOOL bHandled = CCtrl::HandleMouseLUp(ptMonitor);

	rBoundsDragStart = { -1, -1, -1, -1 };
	ptDragStart = { -1, -1 };
	s32Drag = 0;

	if (IsVisible() == FALSE)
		return bHandled;

	if (!bHandled && UI_PtInRect(rClose, ptMouseCtrl) && (s32PickField == DLGCON_FIELD_NONE))
		Close();

	return TRUE;																	// Eat it, we are Modal
}
// HandleMouseLUp()


BOOL CDialogConnections::HandleMouseRUp(POINT ptMonitor)
{
	BOOL bHandled = CCtrl::HandleMouseRUp(ptMonitor);

	return IsVisible() ? TRUE : bHandled;
}
// HandleMouseRUp()


BOOL CDialogConnections::HandleMouseLDoubleClick(POINT ptMonitor)
{
	BOOL bHandled = CCtrl::HandleMouseLDoubleClick(ptMonitor);

	return IsVisible() ? TRUE : bHandled;
}
// HandleMouseLDoubleClick()


BOOL CDialogConnections::HandleMouseMove(POINT ptMonitor)
{
	BOOL		bHandled = CCtrl::HandleMouseMove(ptMonitor);
	RECT		rect;

	if (!bHandled && IsAccessible() && (s32Drag == HTCAPTION))
	{
		rect.left = rBoundsDragStart.left + (ptMonitor.x - ptDragStart.x);
		rect.top = rBoundsDragStart.top + (ptMonitor.y - ptDragStart.y);
		rect.right = rect.left + WIDTH(rBoundsDragStart);
		rect.bottom = rect.top + HEIGHT(rBoundsDragStart);
		SetBounds(&rect);
		bHandled = TRUE;
	}

	return bHandled;
}
// HandleMouseMove()


BOOL CDialogConnections::HandleMouseWheel(POINT ptMonitor, int16_t s16Delta)
{
	BOOL bHandled = CCtrl::HandleMouseWheel(ptMonitor, s16Delta);

	if (IsVisible() && (s32PickField != DLGCON_FIELD_NONE))
		s32PickTop = LIMIT(s32PickTop + ((s16Delta > 0) ? 1 : -1), 0, MAX(0, s32PickItems - PickRows()));

	return IsVisible() ? TRUE : bHandled;
}
// HandleMouseWheel()


// ************************************************************************************************
//
//	Function:	HandleKeyDown
//
//	Usage:		Esc closes the drop down, or the Dialog. Ctrl+N adds, Ctrl+Delete deletes.
//
// ************************************************************************************************
//
BOOL CDialogConnections::HandleKeyDown(KeyTranslation_t tsKey)
{
	BOOL bHandled;

	if (IsVisible() && (tsKey.vkCode == VK_ESCAPE))
	{
		if (s32PickField != DLGCON_FIELD_NONE)
		{
			s32PickField = DLGCON_FIELD_NONE;
			Layout();
		}
		else
			Close();
		return TRUE;
	}

	bHandled = CCtrl::HandleKeyDown(tsKey);

	if (!bHandled && IsVisible())
	{
		if (KEY_HELD(VK_CONTROL) && (tsKey.vkCode == 'N'))
			AddConnection();
		else if (KEY_HELD(VK_CONTROL) && (tsKey.vkCode == VK_DELETE))
			DeleteConnection();
		else if (KEY_HELD(VK_CONTROL) && (tsKey.vkCode == 'O'))
			OpenSession();
		bHandled = TRUE;															// Eat it, we are Modal
	}

	return bHandled;
}
// HandleKeyDown()


// ************************************************************************************************
//
//	Function:	Render
//
//	Params:		pDS		- The Dialog's Surface (0,0 is its top left)
//
// ************************************************************************************************
//
BOOL CDialogConnections::Render(CSurface* pDS)
{
	static const uint8_t	u8Art[CONNECTION_TYPES] = { RES_DIALOG_SERIAL, RES_DIALOG_ETHERNET, RES_DIALOG_BLUETOOTH };
	char					szText[MAX_PATH];
	int32_t					n;
	BOOL					bHot;

	FromControls();																	// Live - the drop down and the file follow the typing

	// The art has a drop shadow (alpha): start from what's on the Monitor under the Dialog (the
	// Canvas has already been drawn there this frame), then blend the art over it
	//
	UI_BitBlt(pDS, 0, 0, W, H, pMonitor->hDC, rBounds.left, rBounds.top, SRCCOPY);
	GetResource(u8Art[LIMIT(s32Tab, 0, CONNECTION_TYPES - 1)]);
	UI_BitBltAlpha(pDS, 0, 0, w, h, hDCRes, 0, 0, w, h);

	// Close (the caption's right end)
	//
	bHot = UI_PtInRect(rClose, ptMouseCtrl);
	{
		CPen* pPen = (bHot ? pPenAccent2 : pPenDim2);
		int32_t cx = HALF(rClose.left + rClose.right);
		int32_t cy = HALF(rClose.top + rClose.bottom);
		UI_DrawLine(pDS, cx - 5, cy - 5, cx + 5, cy + 5, pPen);
		UI_DrawLine(pDS, cx + 5, cy - 5, cx - 5, cy + 5, pPen);
	}

	// How many, top right of the caption
	//
	SPrintf(szText, "%d saved in %s", CConnection::Count(), SZ_CONNECTIONS_FILE);
	UI_DrawText(pDS, szText, rClose.left - 10, HALF(DLGCON_CAPTION_H), DT_RIGHT | DT_VCENTER | DT_NOPREFIX, cDlgDim, CFont::pFontSmall);

	// Name: + and -, then the fields
	//
	RenderSmallButton(pDS, rAdd, TRUE);
	if (pCur)
	{
		RenderSmallButton(pDS, rDelete, FALSE);
		RenderOpenButton(pDS, rOpen);
	}
	for (n = 0; n < DLGCON_FIELDS; ++n)
		if (FieldShown(n))
			RenderField(pDS, n);

	// The Ethernet Edits under an open drop down (and their grey edge, like the fields)
	//
	if (pCur && (s32Tab == CONNECTION_ETHERNET))
	{
		for (n = 4; n < 7; ++n)
		{
			Rect_t rEdge = rEditHome[n];
			InflateRect(&rEdge, 1, 1);												// Just outside - the Edit draws over its own bounds
			UI_DrawRect(pDS, rEdge, pPenEdge);
		}
		CCtrlEdit* pEdits[3] = { pEditLocalPort, pEditRemoteAddress, pEditRemotePort };
		for (n = 0; n < 3; ++n)
			if (!pEdits[n]->IsVisible())
			{
				Rect_t rHome = rEditHome[4 + n];
				UI_FillRect(pDS, rHome, pBrushField);
				UI_DrawText(pDS, pEdits[n]->szTextBuffer, rHome.left + 6, HALF(rHome.top + rHome.bottom), DT_LEFT | DT_VCENTER | DT_NOPREFIX, cDlgText, CFont::pFontNormal);
			}
	}

	// No Connections yet / a name that wasn't taken
	//
	if (pCur == NULL)
		UI_DrawText(pDS, "No connections yet - press + to add one", rDlgField[DLGCON_FIELD_NAME].left + 6, HALF(rDlgField[DLGCON_FIELD_NAME].top + rDlgField[DLGCON_FIELD_NAME].bottom), DT_LEFT | DT_VCENTER | DT_NOPREFIX, cDlgDim, CFont::pFontNormal);
	else if (szNameProblem[0])
		UI_DrawText(pDS, szNameProblem, rDlgField[DLGCON_FIELD_NAME].left, 124, DT_LEFT | DT_TOP | DT_NOPREFIX, cDlgProblem, CFont::pFontSmall);
	else if (szOpenProblem[0])
		UI_DrawText(pDS, szOpenProblem, rDlgField[DLGCON_FIELD_NAME].left, 120, DT_LEFT | DT_TOP | DT_NOPREFIX, cDlgProblem, CFont::pFontSmall);

	// Labels the art doesn't have (the Options)
	//
	if (pCur)
	{
		if (s32Tab == CONNECTION_SERIAL)
			UI_DrawText(pDS, "Flow", 24, 299, DT_LEFT | DT_VCENTER | DT_NOPREFIX, cDlgText, CFont::pFontNormal);
		if (s32Tab == CONNECTION_ETHERNET)
			UI_DrawText(pDS, "Telnet", rCheckTelnet.right + 4, 299, DT_LEFT | DT_VCENTER | DT_NOPREFIX, cDlgText, CFont::pFontNormal);
		UI_DrawText(pDS, "Highlight", FieldRect(DLGCON_FIELD_HIGHLIGHT).left - 8, 299, DT_RIGHT | DT_VCENTER | DT_NOPREFIX, cDlgText, CFont::pFontNormal);
	}

	// Bluetooth has nothing of its own yet
	//
	if (pCur && (s32Tab == CONNECTION_BLUETOOTH))
		UI_DrawText(pDS, "Bluetooth devices aren't listed yet - name it now, pick the device later", HALF(DLGCON_W - 15), 195, DT_CENTER | DT_VCENTER | DT_NOPREFIX, cDlgDim, CFont::pFontNormal);

	// The open drop down, over everything of the Dialog's own
	//
	RenderPick(pDS);

	PostRender(pDS);

	return TRUE;
}
// Render()


// ************************************************************************************************
//
//	Function:	RenderField
//
//	Usage:		A drop down field: its value (if it has no Edit, or the Edit is hidden) and arrow
//
// ************************************************************************************************
//
void CDialogConnections::RenderField(CSurface* pDS, int32_t s32Field)
{
	Rect_t		r = FieldRect(s32Field);
	Rect_t		rArrow = ArrowRect(s32Field);
	CCtrlEdit*	pEdit = FieldEdit(s32Field);
	BOOL		bOpen = (s32PickField == s32Field);
	BOOL		bHot = bOpen || UI_PtInRect(pEdit ? rArrow : r, ptMouseCtrl);
	char		szValue[CONNECTION_ADDRESS_MAX];
	POINT		pts[3];
	int32_t		cx = HALF(rArrow.left + rArrow.right);
	int32_t		cy = HALF(rArrow.top + rArrow.bottom);

	if ((pEdit == NULL) || !pEdit->IsVisible())
	{
		UI_FillRect(pDS, pEdit ? UI_RectSet(r.left, r.top, rArrow.left - 2, r.bottom) : r, pBrushField);
		UI_DrawText(pDS, FieldValue(s32Field, szValue), r.left + 6, HALF(r.top + r.bottom), DT_LEFT | DT_VCENTER | DT_NOPREFIX, cDlgText, CFont::pFontNormal);
	}

	// Arrow
	//
	UI_FillRect(pDS, rArrow, (bHot ? pBrushFieldHot : pBrushField));
	pts[0] = { cx - 5, cy - 2 };
	pts[1] = { cx + 5, cy - 2 };
	pts[2] = { cx, cy + 4 };
	if (bOpen)
	{
		pts[0] = { cx - 5, cy + 3 };
		pts[1] = { cx + 5, cy + 3 };
		pts[2] = { cx, cy - 3 };
	}
	UI_Polygon(pDS, pts, 3, (bHot ? pBrushAccent : pBrushDim));
	InflateRect(&r, 1, 1);															// Just outside - an Edit draws over its own bounds
	UI_DrawRect(pDS, r, bHot ? pPenAccent : pPenEdge);								// The Check's grey edge, orange when it'll open
}
// RenderField()


// ************************************************************************************************
//
//	Function:	RenderPick
//
//	Usage:		The open drop down - items, the one under the mouse lit, the current one marked
//
// ************************************************************************************************
//
void CDialogConnections::RenderPick(CSurface* pDS)
{
	Rect_t	r = PickRect();
	Rect_t	rRow;
	char	szValue[CONNECTION_ADDRESS_MAX];
	int32_t	s32Hot = PickAt(ptMouseCtrl);
	int32_t	n;
	int32_t	y;
	BOOL	bCurrent;

	if (s32PickField == DLGCON_FIELD_NONE)
		return;

	FieldValue(s32PickField, szValue);

	UI_FillRect(pDS, r, pBrushPick);
	UI_DrawRect(pDS, r, pPenAccent);

	for (n = s32PickTop; (n < s32PickItems) && (n < s32PickTop + PickRows()); ++n)
	{
		y = r.top + 1 + (n - s32PickTop) * DLGCON_PICK_ROW_H;
		rRow = UI_RectSet(r.left + 1, y, r.right - 1, y + DLGCON_PICK_ROW_H);
		bCurrent = (_stricmp(szPickText[n], szValue) == 0);
		if (n == s32Hot)
			UI_FillRect(pDS, rRow, pBrushPickHot);
		if (bCurrent)
			UI_FillRect(pDS, rRow.left, rRow.top + 4, 3, DLGCON_PICK_ROW_H - 8, pBrushAccent);
		UI_DrawText(pDS, szPickText[n], rRow.left + 10, HALF(rRow.top + rRow.bottom), DT_LEFT | DT_VCENTER | DT_NOPREFIX, (n == s32Hot || bCurrent) ? cDlgAccent : cDlgText, CFont::pFontNormal);
		if (szPickNote[n][0])
			UI_DrawText(pDS, szPickNote[n], rRow.right - 8, HALF(rRow.top + rRow.bottom), DT_RIGHT | DT_VCENTER | DT_NOPREFIX, cDlgDim, CFont::pFontSmall);
	}

	// More than fit - a thin scroll mark down the right
	//
	if (s32PickItems > PickRows())
	{
		int32_t s32H = HEIGHT(r) - 2;
		int32_t s32Thumb = MAX(12, s32H * PickRows() / s32PickItems);
		int32_t s32Y = r.top + 1 + (s32H - s32Thumb) * s32PickTop / MAX(1, s32PickItems - PickRows());
		UI_FillRect(pDS, r.right - 4, s32Y, 3, s32Thumb, pBrushDim);
	}
}
// RenderPick()


// ************************************************************************************************
//
//	Function:	RenderSmallButton
//
//	Usage:		The + / - beside the Connection Name
//
// ************************************************************************************************
//
void CDialogConnections::RenderSmallButton(CSurface* pDS, Rect_t r, BOOL bPlus)
{
	BOOL	bHot = UI_PtInRect(r, ptMouseCtrl) && (s32PickField == DLGCON_FIELD_NONE);
	CPen*	pPen = (bHot ? pPenAccent2 : pPenText2);
	int32_t	cx = HALF(r.left + r.right);
	int32_t	cy = HALF(r.top + r.bottom);

	UI_FillRect(pDS, r, (bHot ? pBrushFieldHot : pBrushField));
	UI_DrawRect(pDS, r, (bHot ? pPenAccent : pPenEdge));
	UI_DrawLine(pDS, cx - 6, cy, cx + 6, cy, pPen);
	if (bPlus)
		UI_DrawLine(pDS, cx, cy - 6, cx, cy + 6, pPen);
}
// RenderSmallButton()

// ************************************************************************************************
//
//	Function:	OpenSession
//
//	Usage:		Open a Session (a window on the Canvas) on the Connection showing - the Open (>) button, Ctrl+O
//
//	Notes:		Serial: a COM port with the Connection's settings. Ethernet: a socket of its Type.
//				The Dialog closes when it opens; when it can't, it stays and says why (and nothing
//				is left behind).
//
// ************************************************************************************************
//
void CDialogConnections::OpenSession(void)
{
	szOpenProblem[0] = 0;
	FromControls();
	if ((pCur == NULL) || szNameProblem[0])
		return;

	OpenCurrent();
}
// OpenSession()


// ************************************************************************************************
//
//	Function:	OpenConnection
//
//	Usage:		Open a Session on a Connection without the Dialog (the Canvas's Recent Connections)
//
//	Returns:	FALSE - it didn't open (szOpenProblem says why)
//
// ************************************************************************************************
//
BOOL CDialogConnections::OpenConnection(CConnection* pConnection)
{
	if ((pConnection == NULL) || IsVisible())
		return FALSE;

	pCur = pConnection;
	szOpenProblem[0] = 0;
	OpenCurrent();
	if (szOpenProblem[0])
		LogPrintf(LOG_WARN, "Connections: '%s' - %s", pConnection->szName, szOpenProblem);
	return (szOpenProblem[0] == 0);
}
// OpenConnection()


// ************************************************************************************************
//
//	Function:	OpenCurrent
//
//	Usage:		OpenSession() / OpenConnection() - a Session on pCur as it stands
//
// ************************************************************************************************
//
void CDialogConnections::OpenCurrent(void)
{
	CSession*	pSession;
	CSession**	ppS;
	CPort*		pPort = NULL;
	CPort**		ppP;
	char		szWhat[MAX_PATH];

	switch (pCur->u8Type)
	{
		case CONNECTION_SERIAL:
			pPort = CPort::CreateSerialPort(pCur->szPort, pCur->u32Baud, pCur->cParity, pCur->u8DataBits, pCur->u8StopBits);
			if (pPort && pPort->pSerial)
				pPort->pSerial->tsConfig.u8Flow = (pCur->u8Flow == CONNECTION_FLOW_RTS_CTS) ? SERIAL_FLOW_RTS_CTS : ((pCur->u8Flow == CONNECTION_FLOW_XON_XOFF) ? SERIAL_FLOW_XON_XOFF : SERIAL_FLOW_NONE);
			SPrintf(szWhat, "%s at %u", pCur->szPort, (unsigned)pCur->u32Baud);
			break;

		case CONNECTION_ETHERNET:
			pPort = CPort::CreateSocketPort(pCur->u8SokType, pCur->szAdapter, pCur->u16LocalPort, pCur->szRemoteAddress, pCur->u16RemotePort);
			if (pPort)
				pPort->EnableTelnet(pCur->bTelnet);											// Before it opens - it announces us
			SPrintf(szWhat, "the %s socket", CSocket::TypeName(pCur->u8SokType));
			break;

		default:
			StringCopy(szOpenProblem, "Bluetooth sessions can't be opened yet");
			return;
	}
	if (pPort == NULL)
	{
		StringCopy(szOpenProblem, "Couldn't make the port");
		return;
	}

	// A Session already on this Connection (same name) is reopened with the new settings: its old
	// port closes first (a COM port can only be open once), the window stays and reads the new one
	//
	for (pSession = CSession::pSessions; pSession; pSession = pSession->pNext)
		if (_stricmp(pSession->szConnection, pCur->szName) == 0)
			break;
	if (pSession)
	{
		CPort*		pOld = pSession->pPort;
		CSession*	pS;
		BOOL		bShared = FALSE;

		if (pOld)
			pOld->Close();
		if (pPort->Open())
		{
			pSession->pPort = pPort;
			pSession->u32Flags |= SESSION_FLAG_OPEN;
			if (g_pPanelCanvas)
				g_pPanelCanvas->PortChanged(pSession);								// Before the old port goes - the window points into its RX list

			for (pS = CSession::pSessions; pS; pS = pS->pNext)
				bShared |= (pS->pPort == pOld);
			if (pOld && !bShared)
			{
				for (ppP = &CPort::pPorts; *ppP; ppP = &(*ppP)->pNext)
					if (*ppP == pOld)
					{
						*ppP = pOld->pNext;
						break;
					}
				delete pOld;
			}
			LogPrintf(LOG_INFO, "Session reopened on '%s'", pCur->szName);
			if (IsVisible()) Close();
			return;
		}

		// The new settings didn't open - put the old port back
		//
		for (ppP = &CPort::pPorts; *ppP; ppP = &(*ppP)->pNext)
			if (*ppP == pPort)
			{
				*ppP = pPort->pNext;
				break;
			}
		delete pPort;
		if (pOld)
			pOld->Open();
		SPrintf(szOpenProblem, "Couldn't reopen on %s - in use, or not there? (see the log)", szWhat);
		return;
	}
	pSession = new CSession();
	pSession->pPort = pPort;
	strncpy_s(pSession->szConnection, sizeof(pSession->szConnection), pCur->szName, _TRUNCATE);

	if (pSession->Open())
	{
		LogPrintf(LOG_INFO, "Session opened on '%s'", pCur->szName);
		if (IsVisible()) Close();																	// The new window is on the Canvas
		return;
	}

	// Didn't open - take it all back off the lists (the Canvas and the Dialog share this Thread)
	//
	for (ppS = &CSession::pSessions; *ppS; ppS = &(*ppS)->pNext)
		if (*ppS == pSession)
		{
			*ppS = pSession->pNext;
			break;
		}
	for (ppP = &CPort::pPorts; *ppP; ppP = &(*ppP)->pNext)
		if (*ppP == pPort)
		{
			*ppP = pPort->pNext;
			break;
		}
	delete pSession;
	delete pPort;

	SPrintf(szOpenProblem, "Couldn't open %s - in use, or not there? (see the log)", szWhat);
}
// OpenCurrent()


// ************************************************************************************************
//
//	Function:	RenderOpenButton
//
//	Usage:		The Open (>) beside + and -, opens a Session on the Connection
//
// ************************************************************************************************
//
void CDialogConnections::RenderOpenButton(CSurface* pDS, Rect_t r)
{
	BOOL	bHot = UI_PtInRect(r, ptMouseCtrl) && (s32PickField == DLGCON_FIELD_NONE);
	POINT	pts[3];
	int32_t	cx = HALF(r.left + r.right);
	int32_t	cy = HALF(r.top + r.bottom);

	UI_FillRect(pDS, r, bHot ? pBrushFieldHot : pBrushField);
	UI_DrawRect(pDS, r, bHot ? pPenAccent : pPenEdge);
	pts[0] = { cx - 4, cy - 6 };
	pts[1] = { cx + 6, cy };
	pts[2] = { cx - 4, cy + 6 };
	UI_Polygon(pDS, pts, 3, bHot ? pBrushAccent : pBrushOpen);
}
// RenderOpenButton()

// DialogConnections.cpp
