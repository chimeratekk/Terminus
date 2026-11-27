// ************************************************************************************************
//
//	Copyright @ 2023 - Syntactics
//
//	File:		Device.h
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

#ifndef _DEVICE_H_
#define _DEVICE_H_

// *** I N C L U D E S ****************************************************************************

#include "Base.h"

#ifdef USE_GPS
	#include "M_GPS.h"
#endif

#ifdef USE_YOCTO
	#include "M_YOCTO.h"
#endif

#ifdef USE_SYNC
	#include "M_SYNC.h"
#endif


// *** D E F I N E S ******************************************************************************

#define DEV_ID_RIVAL		0
#define DEV_ID_US			DEV_ID_RIVAL		// Terminus itself (SLIP address)
#define DEV_ID_CLIENT		1


// *** E X T E R N S ******************************************************************************

extern BOOL					DEVICE_Install(void);
extern BOOL					DEVICE_Init(void);

#endif // _DEVICE_H_

// Device.h