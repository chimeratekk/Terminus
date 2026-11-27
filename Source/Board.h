// ************************************************************************************************
//
//	Copyright (C) 2026 - ChimeraTekk (Syntactics)
//
//	File:		Board.h
//
//	Author:		A. Jones
//
//	Date:		28 Aug/2015
//
//	Brief:		Terminus - Serial Protocol Analysis
//
//	Notes:
//
// ************************************************************************************************

#ifndef BOARD_H_
#define BOARD_H_

// *** D E F I N E S ******************************************************************************

#define REG_VERSION						0x00000001
#define SZ_COPYRIGHT					"Copyright - ChimeraTekk @ 2026"
#define SZ_BUILD_SUITE					"Terminus"
#define SZ_BUILD_NAME  					"Terminus"
#define SZ_BUILD_FOLDER					"Terminus"
#define SZ_REG_KEY						"Software\\Terminus"
#define SZ_WEBSITE						"https://www.ChimeraTekk.com/"

#define DEVICE_ID						DEV_ID_US

// Modules
//
	#define USE_SERIAL												// Board supports UARTs
	#define USE_SOK													// Board supports Ethernet Sockets
	#define USE_SHELL												// Use the Shell
	#define USE_FILES												// Hardware Abstracted Files
	#define USE_TOKENS												// Token Support
	#define USE_THREADS												// Thread Support
	#define USE_LOG													// Log Support
	#define USE_SLIP												// SLIP Support
	#define USE_SCHEDULER											// Scheduler Support
	#define USE_BUFF												// Binary Buffers
//	#define USE_AES													// AES Encryption

// Log
//
#ifdef USE_LOG
	#define LOG_MSG_SIZE 				(120-15)					// Max Size of Message in Log Entry (15 is the Entry Overhead)
	#define LOG_BUFFER_SIZE				(ONE_MEG*2)					// Overall size of Log
#endif

// Scheduler
//
#ifdef USE_SCHEDULER
	#define SCHED_TICK_INTERVAL			1000						// Microseconds (ie. not Milliseconds)
	#define TASK_MAX					50							// Maximum number of Tasks
#endif

// SLIP
//
#ifdef USE_SLIP
	#define	BOARD_MAX_SOK_SLIP_FRAME	2048
	#define	BOARD_MAX_COM_SLIP_FRAME	1024
#endif

// UARTs
//
#ifdef USE_SERIAL
	#define	UART_MAX					2
	#define	UART_BUFFER_SIZE			(1024 * 4)
#endif

// Sockets
//
#ifdef USE_SOK
	#define	SOK_MAX						4							// Buffer Sizes are determined thru MTU size flags
#endif

// Ports
//
#define PORT_MAX						(UART_MAX+SOK_MAX)			// Max Number of Ports (COM + SOK)

#endif // BOARD_H_

// Board.h
