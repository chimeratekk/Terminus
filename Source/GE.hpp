// ************************************************************************************************
//
//	Copyright (C) 2024 - Syntactics
//
//	File:		GE.hpp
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

#pragma once

// *** I N C L U D E S ****************************************************************************

extern "C" {
	#include "Base.h"
};

#include "UI.hpp"
#include "Panel.hpp"


// *** D E F I N E S ******************************************************************************

#define GE_TYPE_NONE					0x00
#define GE_TYPE_BUBBLE					0x01
#define GE_TYPE_LILBUBBLE				0x02
#define GE_TYPE_CLOUD					0x03
#define GE_TYPE_LEVELUP					0x04
#define GE_TYPE_SPRITE					0x05

#define GE_STATE_CLOUD_IDLE				0x00
#define GE_STATE_CLOUD_EXPAND			0x01
#define GE_STATE_CLOUD_FADE				0x02


// *** F O R E C A S T ****************************************************************************

class CGE;


// ************************************************************************************************
// ***                                       CGELayer                                           ***
// ************************************************************************************************

class CGELayer
{
public:		// Public Virtual Functions

                        CGELayer();
    virtual			    ~CGELayer();

public:		// Public Variables

	CGE*                pElements;
    uint16_t            u16Count;


public:		// Public Functions

    CGE*                Add(CGE* pGE);
    void                Delete(CGE* pGE);
    uint16_t            Count(void);
    void                Animate(void);    
    BOOL				Render(CSurface* pDS);
	BOOL				Service(void);  

};
// class CGELayer


// ************************************************************************************************
// ***                                          CGE                                             ***
// ************************************************************************************************

class CGE
{
public:		// Public Virtual Functions

						CGE(uint8_t u8MyType);
	virtual			   ~CGE();

public:		// Public Variables

    uint8_t             u8Type;                                 // GE_TYPE_SPINDLE
    uint8_t             u8Color;                                // BUBBLE_COLOR_WHITE
    uint16_t            u16State;                               // GE_STATE_CLOUD_EXPAND
    CResource*          pRes;                                   // If not provided externally
    uint32_t            u32StateLife_ms;                        // When to exit State
    uint32_t            u32StateInterval_ms;                    // Duration of each State
    uint32_t            u32LastGravity_ms;                      // When was last Gravity Applied
    uint32_t            u32LastAnimate_ms;                      // When was last Animated
    uint32_t            u32TTL_ms;                              // Time to Live thru all states
    int32_t             sx;                                     // Source X
    int32_t             sy;                                     // Source Y
    float               fAlpha;                                 // Alpha (0..255)
    float               fDeltaAlpha;                            // Alpha Delta
    float               x;                                      // X Position
    float               fDeltaX;                                // X Velocity
    float               y;                                      // Y Position
    float               fDeltaY;                                // Y Velocity
    float               fScale;                                 // Scale
    float               fDeltaScale;                            // Delta Scale
    float               fDestScale;                             // Destination Scale
    float               fRotation_deg;                          // Rotation (Degrees)
    float               fDeltaRotation_deg;                     // Delta Rotation (Degrees)
    float               fHeading_deg;                           // Heading (Degrees)
    float               fSpeed_pxms;                            // Speed (Pixels per ms)
    float               fRadius;                                // Radius (Pixels)
    float               fArea;                                  // Area (Pixels)
    float               fDistance;                              // Distance (Pixels) (Volatile - May only be valid for an instant)
    BOOL                bDeleteMe;                              // Delete outside Rendering loop

    CGE*                pPrev;
    CGE*                pNext;

public:		// Public Functions

    void                Animate(void);
	BOOL				Render(CSurface* pDS);

};
// class CGE

// GE.hpp

