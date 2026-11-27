// ************************************************************************************************
//
//	Copyright @ 2023 - Syntactics
//
//	File:		Device.c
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

// *** I N C L U D E S ****************************************************************************

#include "Device.h"


// ************************************************************************************************
//
//	Function:	DEVICE_Install
//
//	Usage:		Called from App_Install() during startup.  Install Tasks specific
//				to this Device.
//
//	Params:		None
//
//	Returns:	None
//
//	Notes:
//
// ************************************************************************************************
//
BOOL DEVICE_Install(void)
{
	return TRUE;
}
// DEVICE_Install()


// ************************************************************************************************
//
//	Function:	DEVICE_Init
//
//	Usage:		Called from App_Init() after Configuration is Loaded. This
//				function is called just prior to starting the Scheduler.
//
//	Params:		None
//
//	Returns:	None
//
//	Notes:
//
// ************************************************************************************************
//
BOOL DEVICE_Init(void)
{
	return TRUE;
}
// DEVICE_Init()


// Device.c
