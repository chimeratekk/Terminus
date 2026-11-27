// stdafx.h : include file for standard system include files,
// or project specific include files that are used frequently, but
// are changed infrequently
//

#pragma once

#include "targetver.h"

#define _WINSOCKAPI_ 

#include <WinSock2.h>			//
#include <Ws2tcpip.h>			// Must be in before <windows.h>
#include <mswsock.h>			//
#include <windows.h>
#include <windowsx.h>
#include <wininet.h>
#include <winerror.h>
#include <Iphlpapi.h>
#include <iptypes.h>
#include <memory.h>
#include <tchar.h>
#include <commctrl.h>
#include <Shlobj.h>
#include <winioctl.h>
#include <shellscalingapi.h>
#include <shobjidl_core.h>
