// ************************************************************************************************
//
//	Copyright (C) 2026 - ChimeraTekk (Syntactics)
//
//	File:		DialogConnections.hpp
//
//	Author:		A. Jones
//
//	Date:		28 Nov/2026
//
//	Brief:		Connections - add, delete and change the named Connections
//
//	Notes:		Three tabs (Serial, Ethernet, Bluetooth) on Andrew's art. The Connection Name at
//				the top is common to all three: a drop down of every Connection, with + (Add)
//				and - (Delete) beside it. The tab shows the picked Connection's Type; clicking
//				another tab changes its Type (nothing it had is lost).
//
//				Changes apply as they are made; closing (X or Esc) saves the .terminus file.
//
// ************************************************************************************************

#pragma once

// *** I N C L U D E S ****************************************************************************

extern "C" {
	#include "Base.h"
};

#include "UI.hpp"
#include "Dialog.hpp"
#include "CtrlEdit.hpp"
#include "CtrlCheck.hpp"
#include "Connection.hpp"


// *** D E F I N E S ******************************************************************************

#define DLGCON_PICK_MAX					64				// Most items a drop down shows

#define DLGCON_FIELD_NONE				-1
#define DLGCON_FIELD_NAME				0				// The drop downs (an Edit + arrow, or just a value + arrow)
#define DLGCON_FIELD_PORT				1
#define DLGCON_FIELD_BAUD				2
#define DLGCON_FIELD_PARITY				3
#define DLGCON_FIELD_DATABITS			4
#define DLGCON_FIELD_STOPBITS			5
#define DLGCON_FIELD_FLOW				6
#define DLGCON_FIELD_ADAPTER			7
#define DLGCON_FIELD_SOKTYPE			8
#define DLGCON_FIELD_HIGHLIGHT			9				// Options, every tab
#define DLGCON_FIELDS					10


// *** F O R E C A S T ****************************************************************************

class CConnection;


// ************************************************************************************************
// ***                                   CDialogConnections                                     ***
// ************************************************************************************************

class CDialogConnections : public CDialog
{
public:		// Public Virtual Functions

							CDialogConnections(CCtrl* pMyParent);
	virtual				   ~CDialogConnections();

private:	// Private Virtual Functions

	virtual int32_t			_CursorHitTest(void);

public:		// Public Functions

	BOOL					HandleMouseLDown(POINT ptMonitor);
	BOOL					HandleMouseLUp(POINT ptMonitor);
	BOOL					HandleMouseRUp(POINT ptMonitor);
	BOOL					HandleMouseLDoubleClick(POINT ptMonitor);
	BOOL					HandleMouseMove(POINT ptMonitor);
	BOOL					HandleMouseWheel(POINT ptMonitor, int16_t s16Delta);
	BOOL					HandleKeyDown(KeyTranslation_t tsKey);

	BOOL					Open(void);
	BOOL					OpenFor(class CSession* pSession);					// On that Session's Connection (the Setup button)
	void					OpenSession(void);
	BOOL					OpenConnection(class CConnection* pConnection);		// A Session on it, without the Dialog (the Canvas's Recent Connections)
	BOOL					Close(void);
	BOOL					Render(CSurface* pDS);

private:	// Private Functions

	void					OpenCurrent(void);									// OpenSession() / OpenConnection()

	void					Select(CConnection* pConnection);
	void					SetTab(int32_t s32NewTab);
	void					Layout(void);
	void					ToControls(void);
	void					FromControls(void);
	void					AddConnection(void);
	void					DeleteConnection(void);

	BOOL					FieldShown(int32_t s32Field);
	Rect_t					FieldRect(int32_t s32Field);
	Rect_t					ArrowRect(int32_t s32Field);
	CCtrlEdit*				FieldEdit(int32_t s32Field);
	const char*				FieldValue(int32_t s32Field, char* szDest);
	int32_t					FieldAt(POINT pt);
	void					OpenPick(int32_t s32Field);
	void					Pick(int32_t s32Item);
	Rect_t					PickRect(void);
	int32_t					PickRows(void);
	int32_t					PickAt(POINT pt);

	void					RenderField(CSurface* pDS, int32_t s32Field);
	void					RenderPick(CSurface* pDS);
	void					RenderSmallButton(CSurface* pDS, Rect_t r, BOOL bPlus);
	void					RenderOpenButton(CSurface* pDS, Rect_t r);

	CCtrlEdit*				NewEdit(const char* szName, Rect_t r);
	CCtrlCheck*				NewCheck(const char* szName, int32_t x, int32_t y);

public:		// Public Variables

	CConnection*			pCur;								// The one being edited (NULL - none yet)
	int32_t					s32Tab;								// CONNECTION_SERIAL / ETHERNET / BLUETOOTH

private:	// Private Variables

	Rect_t					rClose;
	Rect_t					rTab[3];
	Rect_t					rAdd;
	Rect_t					rDelete;
	Rect_t					rOpen;													// Open (>) - open a Session on it
	RECT					rBoundsDragStart;
	POINT					ptDragStart;
	int32_t					s32Drag;
	char					szNameProblem[MAX_PATH];			// Why the typed name wasn't taken
	char					szOpenProblem[MAX_PATH];			// Why Open (>) didn't open a Session

	CCtrlEdit*				pEditName;
	CCtrlEdit*				pEditPort;
	CCtrlEdit*				pEditBaud;
	CCtrlEdit*				pEditAdapter;
	CCtrlEdit*				pEditLocalPort;
	CCtrlEdit*				pEditRemoteAddress;
	CCtrlEdit*				pEditRemotePort;
	CCtrlCheck*				pCheckTelnet;
	RECT					rEditHome[7];						// Name, Port, Baud, Adapter, Local Port, Remote Address, Remote Port
	RECT					rCheckTelnet;						// Where the Telnet Check sits

	int32_t					s32PickField;						// The drop down that's open (DLGCON_FIELD_NONE - none)
	int32_t					s32PickItems;
	int32_t					s32PickTop;							// First item showing (scrolled)
	char					szPickText[DLGCON_PICK_MAX][CONNECTION_ADDRESS_MAX];	// What each item says
	char					szPickValue[DLGCON_PICK_MAX][CONNECTION_ADDRESS_MAX];	// What picking it sets
	char					szPickNote[DLGCON_PICK_MAX][32];		// Dim, on the right (eg. the Type)

	CBrush*					pBrushField;
	CBrush*					pBrushFieldHot;
	CBrush*					pBrushPick;
	CBrush*					pBrushPickHot;
	CBrush*					pBrushAccent;
	CBrush*					pBrushDim;
	CPen*					pPenAccent;
	CPen*					pPenEdge;
	CPen*					pPenAccent2;
	CPen*					pPenText2;
	CPen*					pPenDim2;
	CBrush*					pBrushOpen;
};
// class CDialogConnections

// DialogConnections.hpp
