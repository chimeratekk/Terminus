// ************************************************************************************************
//
//	Copyright (C) 2024 - Syntactics
//
//	File:		GE.cpp
//
//	Author:		A. Jones
//
//	Date:		1 Sep/2026
//
//	Brief:		
//
//	Notes:		
//
// ************************************************************************************************

// *** I N C L U D E S ****************************************************************************

extern "C" {
    #include "Scheduler_Types.h"
}

#include "Project.hpp"
#include "GE.hpp"


// ************************************************************************************************
// ***                                       CGELayer                                           ***
// ************************************************************************************************

// ************************************************************************************************
//
//	Function:	Constructor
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
CGELayer::CGELayer()
{
    this->pElements = NULL;
    this->u16Count = 0;
}
// CGELayer()


// ************************************************************************************************
//
//	Function:	Destructor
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
CGELayer::~CGELayer()
{
    while (pElements)
        Delete(pElements);
}
// ~CGELayer()


// ************************************************************************************************
//
//	Function:	Add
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
CGE* CGELayer::Add(CGE* pGE)
{
    if (pElements)
    {
        CGE* pG = pElements;
        while (pG->pNext)
            pG = pG->pNext;
        pG->pNext = pGE;
        pGE->pPrev = pG;
    }
    else
    {
        pElements = pGE;
    }

    ++u16Count;

    return pGE;
}
// Add()


// ************************************************************************************************
//
//	Function:	Delete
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
void CGELayer::Delete(CGE* pGE)
{
    if (pGE == NULL)
        return;

    if (pGE == pElements)
    {
        pElements = pElements->pNext;
        if (pElements)
            pElements->pPrev = NULL;
    }
    else
    {
        if (pGE->pPrev)
            pGE->pPrev->pNext = pGE->pNext;
        if (pGE->pNext)
            pGE->pNext->pPrev = pGE->pPrev;
    }

    --u16Count;

    delete(pGE);
}
// Add()


// ************************************************************************************************
//
//	Function:	Count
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
uint16_t  CGELayer::Count(void)
{
    return u16Count;
}
// Count()


// ************************************************************************************************
//
//	Function:	Animate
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
void CGELayer::Animate(void)
{
    CGE* pGE = pElements;
    while (pGE)
    {
        pGE->Animate();
        pGE = pGE->pNext;
    }
}
// Animate()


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
BOOL CGELayer::Render(CSurface* pDS)
{
    CGE* pGE = pElements;
    while (pGE)
    {
        pGE->Render(pDS);
        pGE = pGE->pNext;
    }
    return TRUE;
}
// Render()


// ************************************************************************************************
//
//	Function:	Service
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
BOOL CGELayer::Service(void)
{
    // Delete Dead Elements
    //
    CGE* pGE = pElements;
    while (pGE)
    {
        if (pGE->bDeleteMe)
        {
            Delete(pGE);
			pGE = pElements;  // Restart from the head since we modified the list
        }
        if (pGE)
            pGE = pGE->pNext;
    }

    // Start endering

    return TRUE;
}
// Service()


// ************************************************************************************************
// ***                                          CGE                                             ***
// ************************************************************************************************

// ************************************************************************************************
//
//	Function:	Constructor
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
CGE::CGE(uint8_t u8MyType)
{
    this->u8Type = u8MyType;
    this->u8Color = 0;
    this->u16State = 0;
    this->pRes = NULL;
    this->u32StateLife_ms = 0;
    this->u32StateInterval_ms = 0;
    this->u32LastGravity_ms = 0;
    this->u32LastAnimate_ms = 0;
    this->u32TTL_ms = 0;
    this->sx = 0;
    this->sy = 0;
    this->fAlpha = 255.0f;
    this->fDeltaAlpha = 0.0f;
    this->x = 0.0f;
    this->fDeltaX = 0.0f;
    this->y = 0.0f;
    this->fDeltaY = 0.0f;
    this->fScale = 1.0f;
    this->fDeltaScale = 1.0f;
    this->fDestScale = 0.0f;
    this->fRotation_deg = 0.0f;
    this->fDeltaRotation_deg = 0.0f;
    this->fHeading_deg = 0.0f;
    this->fSpeed_pxms = 0.0f;
    this->fRadius = 0.0f;
    this->fArea = 0.0f;
    this->fDistance = 0.0f;
    this->bDeleteMe = FALSE;
    this->pPrev = NULL;
    this->pNext = NULL;
}
// CGE()


// ************************************************************************************************
//
//	Function:	Destructor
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
CGE::~CGE()
{
}
// ~CGE()


// ************************************************************************************************
//
//	Function:	Animate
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
void CGE::Animate(void)
{
    uint32_t u32Now_ms = Now_ms();

    switch (u8Type)
    {
        case GE_TYPE_NONE:
            break;

        case GE_TYPE_BUBBLE:
            break;

        case GE_TYPE_LILBUBBLE:
            break;

        case GE_TYPE_CLOUD:
            switch (u16State)
            {
                case GE_STATE_CLOUD_EXPAND:
                    if (u32Now_ms > u32StateLife_ms)
                    {
                        u16State = GE_STATE_CLOUD_FADE;
                        u32StateLife_ms = u32Now_ms + 1500 + (int)(500 * rand());
                        fDeltaScale = -0.05f;
                        fDeltaAlpha = -(5.0f + (int)(5.0f * rand()));
                    }
                    else
                    {
                        fScale += fDeltaScale;
                    }
                    break;

                case GE_STATE_CLOUD_FADE:
                    if (u32Now_ms > u32StateLife_ms)
                    {
                        u16State = GE_STATE_CLOUD_IDLE;
                        u32StateLife_ms = 0;
                        fDeltaAlpha = 0.0f;
                        bDeleteMe = true;
                    }
                    else
                    {
                        fAlpha += fDeltaAlpha;
                        if (fAlpha < 0)
                            bDeleteMe = true;
                    }
                    break;
            }
            fRotation_deg += fDeltaRotation_deg;
            x += fDeltaX;
            y += fDeltaY;
            break;

        case GE_TYPE_LEVELUP:
            if (u32Now_ms > u32StateLife_ms)
            {
                u32StateLife_ms = 0;
                bDeleteMe = true;
            }
            else
            {
                y += fDeltaY;
                fScale += fDeltaScale;
            }
            break;

    } // switch
}
// Animate()


// ************************************************************************************************
//
//	Function:	Destructor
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
BOOL CGE::Render(CSurface* pDS)
{
    int 	    w2 = 0;
    int 	    h2 = 0;
    RectF		rDest;
    RectF		rSrc;
    REAL		rAlpha = (REAL)(this->fAlpha / 255.0);

    ColorMatrix colorMatrix = { 1.0f,	0.0f,	0.0f,	0.0f,	0.0f,
                                0.0f,	1.0f,	0.0f,	0.0f,	0.0f,
                                0.0f,	0.0f,	1.0f,	0.0f,	0.0f,
                                0.0f,	0.0f,	0.0f,	rAlpha,	0.0f,
                                0.0f,	0.0f,	0.0f,	0.0f,	1.0f };

    ImageAttributes imageAtt;

//    Prep();

    switch (u8Type)
    {
        case GE_TYPE_NONE:
            break;

        case GE_TYPE_BUBBLE:
            break;

        case GE_TYPE_LILBUBBLE:
            break;

        case GE_TYPE_CLOUD:
            /* FSCK
            bmp = PoppitApp.bmpClouds01;
            w = bmp.getWidth();
            h = bmp.getHeight() / 7;
            paintAlpha.setAlpha( (int)this.eAlpha.fValue );
             */
            break;

        case GE_TYPE_LEVELUP:
            /*
            pBmp = App.resLevelUp01.bmp;
            w = bmp.getWidth();
            h = bmp.getHeight();
            */
            break;
    }

    if (pRes)
    {
        w2 = pRes->w2;
        h2 = pRes->h2;
        if (pDS->pGraphics)
        {
            pDS->pGraphics->ResetTransform();
            pDS->pGraphics->TranslateTransform((REAL)-w2 / 2, (REAL)-h2 / 2);
            pDS->pGraphics->RotateTransform((REAL)this->fRotation_deg, MatrixOrder::MatrixOrderAppend);
            pDS->pGraphics->ScaleTransform((REAL)fScale, (REAL)fScale, MatrixOrder::MatrixOrderAppend);
            pDS->pGraphics->TranslateTransform(x, y, MatrixOrder::MatrixOrderAppend);
            rDest.X = 0;
            rDest.Y = 0;
            rDest.Width = (REAL)w2;
            rDest.Height = (REAL)h2;
            if (pRes->u8XImages > 1)
            {
                rSrc.X = this->u8Color * pRes->w;
                rSrc.Y = 0;
                rSrc.Width = (REAL)pRes->w;
                rSrc.Height = (REAL)pRes->h;
            }
            else if (pRes->u8YImages > 1)
            {
                rSrc.X = 0;
                rSrc.Y = this->u8Color * pRes->h;
                rSrc.Width = (REAL)pRes->w;
                rSrc.Height = (REAL)pRes->h;
            }
            else
            {
                rSrc.X = 0;
                rSrc.Y = 0;
                rSrc.Width = (REAL)pRes->w;
                rSrc.Height = (REAL)pRes->h;
            }
            imageAtt.SetColorMatrix(&colorMatrix, ColorMatrixFlagsDefault, ColorAdjustTypeBitmap);
            pDS->pGraphics->DrawImage(pRes->pBitmap, rDest, rSrc.X, rSrc.Y, rSrc.Width, rSrc.Height, UnitPixel, &imageAtt);
            pDS->pGraphics->ResetTransform();
        }
    }


    return TRUE;
}
// Render()

// GE.cpp










