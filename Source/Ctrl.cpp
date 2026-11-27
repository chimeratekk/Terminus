// ************************************************************************************************
//
//	Copyright @ 2023 - ChimeraTekk (Syntactics)
//
//	File:		Ctrl.cpp
//
//	Author:		A. Jones
//
//	Date:		25 Dec/2018
//
//	Brief:		
//
//	Notes:		
//
// ************************************************************************************************

// *** I N C L U D E S ****************************************************************************

#include "Ctrl.hpp"

#include "UI.hpp"
#include "Monitor.hpp"
#include "Panel.hpp"


// ************************************************************************************************
//
//	Function:	CCtrl
//
//	Usage:		Constructor
//
//	Params:		
//
//	Returns:	
//
//	Notes:
//
// ************************************************************************************************
//
CCtrl::CCtrl(CCtrl* pMyParent, uint8_t u8MyType, char* szMyName) : CSurface(pMyParent)
{
	CCtrl* pC;

	this->u32Signature = CTRL_SIGNATURE;
	this->u8Type = u8MyType;
	this->pMonitor = NULL;
	this->u32Attrs = CTRL_ATTR_ENABLED | CTRL_ATTR_VISIBLE;
	this->u64Format = 0;
	this->u32Behaviour = 0;
	this->szName = NULL;

	this->pPanel = NULL;
	this->pParent = pParent;
	this->pPrev = NULL;
	this->pNext = NULL;
	this->pChildren = NULL;

	this->ptMouseCtrl = { -1, -1 };
	this->ptMouseDownCtrl = { -1, -1 };

	// Monitor
	//
	if (pMyParent)
		this->pMonitor = pMyParent->pMonitor;
	if (this->pMonitor == NULL)
		this->pMonitor = CMonitor::pPrimary;

	SetName(szMyName);

	// Link In
	//
	if (pMyParent)
	{
		this->pParent = pMyParent;

		if (pMyParent->pChildren)
		{
			pC = pMyParent->pChildren;
			while (pC->pNext)
			{
				pC = pC->pNext;
			}
			pC->pNext = this;
			pPrev = pC;
		}
		else
		{
			pMyParent->pChildren = this;
		}
	}

	// Resolve Panel
	//
	pC = this;
	while (pC)
	{
		if (pC->u8Type == CTRL_TYPE_PANEL)
			this->pPanel = pC;
		pC = pC->pParent;
	}
}
// CCtrl()


// ************************************************************************************************
//
//	Function:	~CCtrl
//
//	Usage:		Destructor
//
//	Params:		
//
//	Returns:	
//
//	Notes:
//
// ************************************************************************************************
//
CCtrl::~CCtrl()
{
	this->szName = StringFree(this->szName);
}
// ~CCtrl()


// ************************************************************************************************
//
//	Function:	SetName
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
BOOL CCtrl::SetName(char* szCtrlName)
{
	this->szName = StringFree(this->szName);
	this->szName = StringMalloc(szCtrlName);

	return (this->szName != NULL);
}
// SetName()


// ************************************************************************************************
//
//	Function:	SetAttrs
//
//	Usage:		Set and Clear Bits in Status Attrs
//
//	Params:		u32On		- Bits to Set
//				u32Off		- Bits to Clear (Before On Bits)
//
//	Returns:	Latest set of Attrs
//
//	Notes:
//
// ************************************************************************************************
//
uint32_t CCtrl::SetAttrs(uint32_t u32On, uint32_t u32Off)
{
	u32Attrs = (u32Attrs & ~u32Off) | u32On;
	return u32Attrs;
}
// SetAttrs()


// ************************************************************************************************
//
//	Function:	GetAttrs
//
//	Usage:		Return the Status Attrs Masked by the given Mask
//
//	Params:		u32Mask		- Bits to Return
//
//	Returns:	Masked Attrs
//
//	Notes:
//
// ************************************************************************************************
//
uint32_t CCtrl::GetAttrs(uint32_t u32Mask)
{
	return (u32Attrs & u32Mask);
}
// GetAttrs()


// ************************************************************************************************
//
//	Function:	TestAttrs
//
//	Usage:		Return TRUE if ALL the Attrs in the mask are set
//
//	Params:		u32Mask		- Bits to Test
//
//	Returns:	TRUE is All Masked Attrs are set
//
//	Notes:
//
// ************************************************************************************************
//
BOOL CCtrl::TestAttrs(uint32_t u32Mask)
{
	return (((u32Attrs & u32Mask) == u32Mask));
}
// TestAttrs()


// ************************************************************************************************
//
//	Function:	SetFormat
//
//	Usage:		Set and Clear Bits in Format
//
//	Params:		u32On		- Bits to Set
//				u32Off		- Bits to Clear (Before On Bits)
//
//	Returns:	Latest set of Attrs
//
//	Notes:
//
// ************************************************************************************************
//
uint64_t CCtrl::SetFormat(uint64_t u64On, uint64_t u64Off)
{
	u64Format = (u64Format & ~u64Off) | u64On;
	return u64Format;
}
// SetFormat()


// ************************************************************************************************
//
//	Function:	SetBehaviour
//
//	Usage:		Set and Clear Bits in Behaviour
//
//	Params:		u32On		- Bits to Set
//				u32Off		- Bits to Clear (Before On Bits)
//
//	Returns:	Latest set 
//
//	Notes:
//
// ************************************************************************************************
//
uint32_t CCtrl::SetBehaviour(uint32_t u32On, uint32_t u32Off)
{
	u32Behaviour = (u32Behaviour & ~u32Off) | u32On;
	return u32Behaviour;
}
// SetBehaviour()


// ************************************************************************************************
//
//	Function:	HasBehaviour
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
BOOL CCtrl::HasBehaviour(uint32_t u32Mask)
{
	return ((u32Behaviour & u32Mask) != 0);
}
// HasBehaviour()


// ************************************************************************************************
//
//	Function:	SetVisible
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
BOOL CCtrl::SetVisible(BOOL bState)
{
	bState ? SetAttrs(CTRL_ATTR_VISIBLE, 0)	: SetAttrs(0, CTRL_ATTR_VISIBLE);

	return TRUE;
}
// SetVisible()


// ************************************************************************************************
//
//	Function:	IsVisible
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
BOOL CCtrl::IsVisible(void)
{
	CCtrl* pC = this;
	while (pC && pC->TestAttrs(CTRL_ATTR_VISIBLE))
		pC = pC->pParent;

	return (pC == NULL);
}
// IsVisible()


// ************************************************************************************************
//
//	Function:	SetEnabled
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
BOOL CCtrl::SetEnabled(BOOL bState)
{
	bState ? SetAttrs(CTRL_ATTR_ENABLED, 0) : SetAttrs(0, CTRL_ATTR_ENABLED);

	return TRUE;
}
// SetEnabled()


// ************************************************************************************************
//
//	Function:	IsEnabled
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
BOOL CCtrl::IsEnabled(void)
{
	CCtrl* pC = this;
	while (pC && pC->TestAttrs(CTRL_ATTR_ENABLED))
		pC = pC->pParent;
	return (pC == NULL);
}
// IsEnabled()


// ************************************************************************************************
//
//	Function:	IsAccessible
//
//	Usage:		Combines IsVisible and IsEnabled into one pass
//
//	Params:		
//
//	Returns:	
//
//	Notes:
//
// ************************************************************************************************
//
BOOL CCtrl::IsAccessible(void)
{
	CCtrl* pC = this;
	while (pC && ((pC->u32Attrs & CTRL_ATTR_VISIBLE_ENABLED) == CTRL_ATTR_VISIBLE_ENABLED))
		pC = pC->pParent;
	return (pC == NULL);
}
// IsAccessible()


// ************************************************************************************************
//
//	Function:	SetBounds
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
BOOL CCtrl::SetBounds(RECT* pBounds)
{
	POINT pt;

	if ((WIDTH(*pBounds) == 0) || (HEIGHT(*pBounds) == 0))
		RETURN_SILENTFAIL(FALSE);

	// rBounds / rSurface
	//
	CSurface::SetBounds(pBounds);

	// rMonitor
	//
	pt.x = pBounds->left;
	pt.y = pBounds->top;
	BoundsToMonitor(&pt);

	// Notify Children
	//
	CCtrl* pC = pChildren;
	while (pC)
	{
		pC->OnSizeChanged();
		pC = pC->pNext;
	}

	return TRUE;
}
// SetBounds()


// ************************************************************************************************
//
//	Function:	SetPos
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
BOOL CCtrl::SetPos(int32_t x, int32_t y)
{
	RECT rect;

	rect.left = x;
	rect.top = y;
	rect.right = rect.left + W;
	rect.bottom = rect.top + H;

	return SetBounds(&rect);
}
// SetPos()


// ************************************************************************************************
//
//	Function:	BoundsToMonitor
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
BOOL CCtrl::BoundsToMonitor(POINT* pPt)
{
	CCtrl*	_pCtrl = pParent;
	POINT	pt;

	if (pPt == NULL)
		RETURN_SILENTFAIL(FALSE);

	pt = *pPt;

	while (_pCtrl && _pCtrl->pParent)
	{
		pt.x = pt.x + _pCtrl->rBounds.left;
		pt.y = pt.y + _pCtrl->rBounds.top;
		_pCtrl = _pCtrl->pParent;
	}

	*pPt = pt;

	return TRUE;
}
// BoundsToMonitor()


// ************************************************************************************************
//
//	Function:	PtOnSurface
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
BOOL CCtrl::PtOnSurface(POINT pt)
{
	return ( W && H && (pt.x >= 0) && (pt.x < W) && (pt.y >= 0) && (pt.y < H) );
}
// PtOnSurface()


// ************************************************************************************************
//
//	Function:	PtOnSurface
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
BOOL CCtrl::PtOnSurface(int32_t x, int32_t y)
{
	return ( W && H &&  (x >= 0) && (x < W) && (y >= 0) && (y < H) );
}
// PtOnSurface()


// ************************************************************************************************
//
//	Function:	MonitorToCtrl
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
POINT CCtrl::MonitorToCtrl(POINT ptMonitor)
{
	CCtrl* pC = this;
	ptMouseCtrl = ptMonitor;
	while (pC)
	{
		ptMouseCtrl.x -= pC->rBounds.left;
		ptMouseCtrl.y -= pC->rBounds.top;
		pC = pC->pParent;
	}

	return ptMouseCtrl;
}
// MonitorToCtrl()


// ************************************************************************************************
//
//	Function:	HandleMouseEnter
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
BOOL CCtrl::HandleMouseEnter(void)
{
	BOOL bHandled = FALSE;

	if (!bHandled && PtOnSurface(ptMouseCtrl) && IsAccessible())
	{
		CCtrl* pC = pChildren;
		while (pC && !bHandled)
		{
			bHandled = pC->HandleMouseEnter();
			pC = pC->pNext;
		}
	}

	return bHandled;
}
// HandleMouseEnter()


// ************************************************************************************************
//
//	Function:	HandleMouseLeave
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
BOOL CCtrl::HandleMouseLeave(void)
{
	BOOL bHandled = FALSE;

	ptMouseCtrl = { -1, -1 };
	ptMouseDownCtrl = { -1, -1 };

	CCtrl* pC = pChildren;
	while (pC && !bHandled)
	{
		bHandled = pC->HandleMouseLeave();
		pC = pC->pNext;
	}

	return bHandled;
}
// HandleMouseLeave()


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
BOOL CCtrl::HandleMouseLDown(POINT ptMonitor)
{
	BOOL bHandled = FALSE;

	if (!bHandled && PtOnSurface(ptMonitor) && IsAccessible())
	{
		CCtrl* pC = pChildren;
		while (pC && !bHandled)
		{
			bHandled = pC->HandleMouseLDown(ptMonitor);
			pC = pC->pNext;
		}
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
BOOL CCtrl::HandleMouseLUp(POINT ptMonitor)
{
	BOOL	bHandled = FALSE;
	CCtrl*	pC;

	pMonitor->MouseCapture(NULL);

	if (!bHandled && IsAccessible())
	{
		pC = pChildren;
		while (pC && !bHandled)
		{
			bHandled = pC->HandleMouseLUp(ptMonitor);
			pC = pC->pNext;
		}
	}

	return bHandled;
}
// HandleMouseLUp()


// ************************************************************************************************
//
//	Function:	HandleMouseLDoubleClick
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
BOOL CCtrl::HandleMouseLDoubleClick(POINT ptMonitor)
{
	BOOL	bHandled = FALSE;
	CCtrl*	pC;

	if (!bHandled && PtOnSurface(ptMouseCtrl) && IsAccessible())
	{
		pC = pChildren;
		while (pC && !bHandled)
		{
			bHandled = pC->HandleMouseLDoubleClick(ptMonitor);
			pC = pC->pNext;
		}
	}

	return bHandled;
}
// HandleMouseLDoubleClick()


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
BOOL CCtrl::HandleMouseRDown(POINT ptMonitor)
{
	BOOL		bHandled = FALSE;
	CCtrl*		pC;

	if (!bHandled && PtOnSurface(ptMouseCtrl) && IsAccessible())
	{
		pC = pChildren;
		while (pC && !bHandled)
		{
			bHandled = pC->HandleMouseRDown(ptMonitor);
			pC = pC->pNext;
		}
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
BOOL CCtrl::HandleMouseRUp(POINT ptMonitor)
{
	BOOL	bHandled = FALSE;
	CCtrl*	pC;

	if (!bHandled && IsAccessible())
	{
		pC = pChildren;
		while (pC && !bHandled)
		{		
			bHandled = pC->HandleMouseRUp(ptMonitor);
			pC = pC->pNext;
		}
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
BOOL CCtrl::HandleMouseMove(POINT ptMonitor)
{
	BOOL	bHandled = FALSE;
	CCtrl*	pC;

	ptMouseCtrl = MonitorToCtrl(ptMonitor);

	if (!bHandled && (PtOnSurface(ptMouseCtrl) || pMonitor->IsCapture(this)) && IsAccessible())
	{
		if (ptMonitor.x >= 0)
			HandleMouseEnter();

		pC = pChildren;
		while (pC && !bHandled)
		{
			pC->HandleMouseMove(ptMonitor);		// bHandled =  Intentionally removed
			pC = pC->pNext;
		}
	}
	else
	{
		if ((ptMonitor.x >= 0) && (g_bLMouseDown == FALSE))
			HandleMouseLeave();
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
BOOL CCtrl::HandleMouseWheel(POINT ptMonitor, int16_t s16Delta)
{
	BOOL	bHandled = FALSE;
	CCtrl*	pC;

	ptMouseCtrl = MonitorToCtrl(ptMonitor);

	if (!bHandled && (PtOnSurface(ptMouseCtrl) || (pMonitor->pCtrlCapture == this)) && IsAccessible())
	{
		pC = pChildren;
		while (pC)			// bHandled =  Intentionally removed - Why?
		{
			bHandled = pC->HandleMouseWheel(ptMonitor, s16Delta);
			pC = pC->pNext;
		}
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
//	Notes:
//
// ************************************************************************************************
//
BOOL CCtrl::HandleKeyDown(KeyTranslation_t tsKey)
{
	BOOL	bHandled = FALSE;
	CCtrl*	pC;

	if (!bHandled && IsAccessible())
	{
		pC = pChildren;
		while (pC && !bHandled)
		{
			bHandled = pC->HandleKeyDown(tsKey);
			pC = pC->pNext;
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
BOOL CCtrl::HandleChar(KeyTranslation_t tsKey)
{
	BOOL	bHandled = FALSE;
	CCtrl*	pC;

	if (!bHandled && IsAccessible())
	{
		pC = pChildren;
		while (pC && !bHandled)
		{
			bHandled = pC->HandleChar(tsKey);
			pC = pC->pNext;
		}
	}

	return bHandled;
}
// HandleChar()


// ************************************************************************************************
//
//	Function:	OnSizeChanged
//
//	Usage:		Called from SetBounds() of Parent
//
//	Params:		
//
//	Returns:	
//
//	Notes:
//
// ************************************************************************************************
//
BOOL CCtrl::OnSizeChanged(void)
{
	// Override and do something, then return this...

	DestroyBuffers();

	// Notify Children
	//
	CCtrl* pC = pChildren;
	while (pC)
	{
		pC->OnSizeChanged();
		pC = pC->pNext;
	}

	return FALSE;
}
// OnSizeChanged()


// ************************************************************************************************
//
//	Function:	Finalize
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
BOOL CCtrl::Finalize(void)
{
	CCtrl* pC = pChildren;
	while (pC)
	{
		pC->Finalize();
		pC = pC->pNext;
	}

	return TRUE;
}
// Finalize()


// ************************************************************************************************
//
//	Function:	Render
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
BOOL CCtrl::Render(CSurface* pDS)
{
	UNUSED(pDS);

	if (pDS)
		pDS->Prep();

	// Overridden

	return FALSE;
}
// Render()


// Ctrl.cpp


