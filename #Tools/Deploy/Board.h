// ************************************************************************************************
//
//	Copyright (C) 2020 - Syntactics
//
//	File:		Board.h
//
//	Author:		A. Jones
//
//	Date:		28 Aug/2015
//
//	Brief:		
//
//	Notes:		
//
// ************************************************************************************************

#ifndef BOARD_H_
#define BOARD_H_

// *** I N C L U D E S ****************************************************************************

#include "Base.h"


// *** D E F I N E S ******************************************************************************

//#define APPLICATION_ODIN

//	#define BUILD_HELIOS_1A			// CORE + POSAV + LIDAR			(Helios-1A)
//	#define BUILD_AIC				// Trillium Gimbal				(AIC-02)
//	#define BUILD_HELIOS_AG			// Aethon Gimbal + PhaseOne		(Helios-AG) (Deprecated)
//	#define BUILD_AIC16_A1			// M16 + PhaseOne				(AIC16-A1)
//	#define BUILD_AIC16_B1			// M16 + IO Flare				(AIC16-B1)

// Versions
//
	#define SZ_BOARD_NAME  			"Deploy"
	#define SZ_BOARD_VERSION	 	"v1.00"
	#define SZ_REG_KEY				"Software\\Aethon"

// Use Odin Kernal

//	#define USE_KERNEL												// More than just the API

// Common Libraries

//  #define USE_SCHEDULER											// Round Robin Scheduler
//	#define USE_SERIAL												// UART Support
//	#define USE_SOK													// Ethernet Socket Support
	#define USE_FILES												// Hardware Supports Files
//	#define USE_TOKENS												// Token Support
//	#define USE_THREADS												// Thread Support
//	#define USE_LOG													// Log Support
//	#define USE_LINK												// Link Support
//	#define	USE_GSTREAMER											// GStreamer Video
//	#define	USE_DNG													// .DNG Support
//	#define USE_FOLDERS												// Folder Management

// Log
//
//#define LOG_MSG_SIZE 				(140-15)						// Max Size of Message in Log Entry (15 is the Entry Overhead)
//#define LOG_BUFFER_SIZE				(ONE_MEG*2)						// Overall size of Log

// Scheduler
//
//#define TASK_MAX					50								// Maximum number of Tasks

// Ports
//
//#define PORT_MAX					1								// Max Number of Ports (COM + SOK)

// UARTs
//
#ifdef USE_SERIAL
	#define	UART_MAX				10
#endif

// Sockets
//
#ifdef USE_SOK
	#define SOK_MAX					10								// Number of Sockets Supported
#endif

// Links
//
#ifdef USE_LINK
	#define LINK_MAX				4								// Max Number of Links
	#define LINK_ENTRIES_MAX		200								// Max Number of Entries in Links
#endif


// *** G L O B A L S ******************************************************************************

extern const char					gszVersion[32];

#endif // BOARD_H_

// Board.h
