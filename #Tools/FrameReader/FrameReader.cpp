// ************************************************************************************************
//
//	Copyright (C) 2021 - Syntactics
//
//	File:		FrameReader.cpp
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

// *** I N C L U D E S ****************************************************************************

#include "stdafx.h"

#include <conio.h>
#include <windows.h>
#include <shlwapi.h>

extern "C" {
	#include "Base.h"
	#include "CRC.h"
	#include "DataItem.h"
	#include "StringList.h"
	#include "Strings.h"
	#include "SPrintf.h"
	#include "UtilTCHAR.h"
	#include "Utils.h"
	#include "FooterRead.h"

	#include "M_GPS.h"
	#include "M_SENSOR.h"
};


// *** D E F I N E S ******************************************************************************

#define	SZ_VERSION			"v1.01"
#define SZ_COPYRIGHT		"Copyright (C) 2022 - Syntactics Software."
#define SZ_EXE_FILE			"FrameReader.exe"

#define EXT_FIRST			TRUE
#define EXT_LAST			FALSE


// *** L O C A L S ********************************************************************************

static BOOL					bHelp = FALSE;
static int16_t				s16ExitCode = 0;


// ************************************************************************************************
//
//	Function:	FileGetInfo
//
//	Usage:		Obtain Attributes, Size, TimeStamps on a File
//
//	Params:		
//
//	Returns:	TRUE	- On EOF
//
//	Notes:
//
// ************************************************************************************************
//
BOOL FileGetInfo(char* szFileName, uint32_t* pu32Attributes, uint64_t* pu64Time_us, uint64_t* pu64Size)
{
	WIN32_FIND_DATAA	fd;
	HANDLE				hFile;
	FILETIME			ftFileTime;

	if ((szFileName == NULL) || (szFileName[0] == 0))
		return FALSE;

	ZeroMemory(&fd, sizeof(WIN32_FIND_DATAA));
	hFile = FindFirstFileA(szFileName, &fd);
	if (hFile == INVALID_HANDLE_VALUE)
		return FALSE;

	FindClose(hFile);

	if (pu32Attributes)
		*pu32Attributes = fd.dwFileAttributes;

	if (pu64Time_us)
	{
		ftFileTime.dwHighDateTime = fd.ftLastWriteTime.dwHighDateTime;
		ftFileTime.dwLowDateTime = fd.ftLastWriteTime.dwLowDateTime;
		*pu64Time_us = FileTimeToUnixTime((LPFILETIME)&ftFileTime);
	}

	if (pu64Size)
		*pu64Size = ((uint64_t)fd.nFileSizeHigh << 32) | (uint64_t)fd.nFileSizeLow;

	return TRUE;
}
// FILE_GetInfo()


// ************************************************************************************************
//
//	Function:	main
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
int main(int argc, char* argv[])
{
	char				szFileName[MAX_PATH] = "";
	char				szTemp[MAX_PATH] = "";
	char				szQuality[MAX_PATH] = "";
	char				szAlign[MAX_PATH] = "";
	char				szDate[MAX_PATH] = "";
	char				szTime[MAX_PATH] = "";
	VideoFooterDEF		tsFooter = { 0 };
	SYSTEMTIME			ltArrived;
	SYSTEMTIME			ltProcessed;

	// Salutations
	//
	fprintf(stdout, "\nFrameReader %s - Copyright (C) 2022 - Syntactics\n\n", SZ_VERSION);

	// Arg(0) - Executable
	// Arg(1) - Frame
	//
	if (argc != 2)
		bHelp = TRUE;

	StringCopy(szFileName, argv[1], MAX_PATH);
	StringToWindows(szFileName);

	// -- Processing -----------------------------

	// Verify FileName
	//
	if (!bHelp)
	{
		if (FILE_FileExists(szFileName) == FALSE)
			bHelp = TRUE;
	}

	// Get Footer
	//
	if (!bHelp)
	{
		if (FooterRead(szFileName, &tsFooter) == FALSE)
			bHelp = TRUE;
	}

	// Process
	//
	if (!bHelp)
	{
		// Translate Quality
		//
		//	0: Fix not valid
		//	1: GPS fix
		//	2: Differential GPS fix, OmniSTAR VBS
		//	4: Real-Time Kinematic, fixed integers
		//	5: Real-Time Kinematic, float integers, OmniSTAR XP/HP or Location RTK
		//
		switch (tsFooter.u8GPSQuality)
		{
			case 1:		// 1 = GPS fix (2D)
				StringCopy(szQuality, "2D", MAX_PATH);
				break;

			case 2:		// 2 = DGPS fix
				StringCopy(szQuality, "3D", MAX_PATH);
				break;

			default:	// 0 = Invalid/Unsupported
				StringCopy(szQuality, "NA", MAX_PATH);
				break;
		}

		// Translate Align
		//
		switch (tsFooter.u8GPSAlign)
		{
			case GPS_QUAL_FIX:
				StringCopy(szAlign, "Coarse", MAX_PATH);
				break;

			case GPS_QUAL_3D:
				StringCopy(szAlign, "Full", MAX_PATH);
				break;

			default:
				StringCopy(szAlign, "NA", MAX_PATH);
				break;
		}

		SystemTimeToTzSpecificLocalTime(NULL, &tsFooter.stArrived, &ltArrived);
		SystemTimeToTzSpecificLocalTime(NULL, &tsFooter.stProcessed, &ltProcessed);

		fprintf(stdout, "            FileName: '%s'\n", tsFooter.szFrameName);
		fprintf(stdout, "   Orignal File Size: %llu Bytes\n", tsFooter.u64FileSize);
		fprintf(stdout, "      Footer Version: %04X\n", tsFooter.u16Version);
		fprintf(stdout, "         Footer Size: %d Bytes\n", (uint32_t)sizeof(VideoFooterDEF));
		fprintf(stdout, "                 Run: %03d\n", tsFooter.u16Run);
		fprintf(stdout, "\n");
		StringFormatDate(szDate, tsFooter.stArrived);
		StringFormatTime(szTime, tsFooter.stArrived);
		fprintf(stdout, "            UTC Time: %s %s\n", szDate, szTime);
		StringFormatDate(szDate, ltArrived);
		StringFormatTime(szTime, ltArrived);
		fprintf(stdout, "     (Local) Arrived: %s %s\n", szDate, szTime);
		StringFormatDate(szDate, ltProcessed);
		StringFormatTime(szTime, ltProcessed);
		fprintf(stdout, "   (Local) Processed: %s %s\n", szDate, szTime);
		fprintf(stdout, "        Process Time: %llu us\n", tsFooter.u64ProcessTime_us);
		fprintf(stdout, "\n");
		fprintf(stdout, "             Airport: '%s'\n", tsFooter.szAirportName);
		fprintf(stdout, "              Runway: '%s'\n", tsFooter.szRunwayName);
		fprintf(stdout, "\n");
		fprintf(stdout, "         Frame Width: %d\n", tsFooter.u32FrameWidth);
		fprintf(stdout, "        Frame Height: %d\n", tsFooter.u32FrameHeight);
		fprintf(stdout, "           Frame Bpp: %d\n", tsFooter.u8FrameBpp);
		fprintf(stdout, "\n");
		fprintf(stdout, "            Latitude: %1.6f\n", tsFooter.dGPSLat);
		fprintf(stdout, "           Longitude: %1.6f\n", tsFooter.dGPSLng);
		fprintf(stdout, "            Altitude: %1.1fm (MSL)\n", tsFooter.dGPSAltMSL);
		fprintf(stdout, "            HeadingT: %1.2f\n", tsFooter.fGPSHeadingT);
		fprintf(stdout, "               Speed: %1.2fm/s\n", tsFooter.fGPSSpeed);
		fprintf(stdout, "                SatV: %d\n", tsFooter.u8GPSSatV);
		fprintf(stdout, "                SatT: %d\n", tsFooter.u8GPSSatT);
		fprintf(stdout, "             Quality: '%s'\n", szQuality);
		fprintf(stdout, "               Align: '%s'\n", szAlign);
		fprintf(stdout, "                PDOP: %1.1f\n", tsFooter.fGPSPDOP);
		fprintf(stdout, "                HDOP: %1.1f\n", tsFooter.fGPSHDOP);
		fprintf(stdout, "                VDOP: %1.1f\n", tsFooter.fGPSVDOP);
		fprintf(stdout, "\n");
		fprintf(stdout, "         Sensor Type: %04X\n", tsFooter.u16SensorType);
		fprintf(stdout, "              Sensor: %d\n", tsFooter.u8SensorIndex);
		fprintf(stdout, "         Sensor Name: %s\n", tsFooter.szSensorName);
		fprintf(stdout, "        Sensor Frame: %d\n", tsFooter.u32SensorFrame);
		fprintf(stdout, "         Temperature: %1.1fC\n", tsFooter.fSensorTemp);
		fprintf(stdout, "            Exposure: %llu us\n", tsFooter.u64SensorExposure);
		fprintf(stdout, "                Gain: %1.1f\n", tsFooter.dSensorGainAnal);
		fprintf(stdout, "\n");
		fprintf(stdout, "     Raw Light Level: %d\n", tsFooter.u32LightLevelRaw);
		fprintf(stdout, "     Cal Light Level: %d\n", tsFooter.u8LightLevelCal);
		fprintf(stdout, "\n");
	}

	// Help
	//
	if (bHelp)
	{
		fprintf(stdout, "  Usage: FrameReader.exe <FileName>\n");
		fprintf(stdout, "\n");
	}

	fflush(stderr);
	fflush(stdout);

	return 0;
}
// main()

// FileReader.cpp



