// ************************************************************************************************
//
//	Copyright (C) 2026 - ChimeraTekk (Syntactics)
//
//	File:		Connection.cpp
//
//	Author:		A. Jones
//
//	Date:		28 Nov/2026
//
//	Brief:		The named Connections, and their .terminus file (plain XML)
//
//	Notes:		See Connection.hpp. The list is only touched on the process Thread (the
//				Connections dialog and start-up), so it has no lock.
//
// ************************************************************************************************

// *** I N C L U D E S ****************************************************************************

#include "Project.hpp"
#include "Connection.hpp"
#include "XML.hpp"

extern "C" {
	#include "Strings.h"
	#include "Log.h"
}


// *** S T A T I C - F U N C T I O N S ************************************************************

static void								ConnectionWriteText(FILE* pFile, const char* szTag, const char* szText);
static void								ConnectionUnescape(char* szText);
static void								ConnectionWriteFields(FILE* pFile, CConnection* pC);


// ************************************************************************************************
// ***                                       CConnection                                        ***
// ************************************************************************************************

CConnection* CConnection::pConnections = NULL;
SavedSession_t CConnection::tsSessions[CONNECTION_SESSIONS_MAX] = { 0 };
int32_t CConnection::s32Sessions = 0;
BOOL CConnection::bTiled = FALSE;
void (*CConnection::pfnCollectSessions)(void) = NULL;


// ************************************************************************************************
//
//	Function:	Constructor
//
//	Notes:		A Serial 115200 8N1 on COM1, an Ethernet UDP on any adapter
//
// ************************************************************************************************
//
CConnection::CConnection()
{
	this->szName[0] = 0;
	this->u8Type = CONNECTION_SERIAL;

	StringCopy(this->szPort, "COM1");
	this->u32Baud = 115200;
	this->cParity = 'N';
	this->u8DataBits = 8;
	this->u8StopBits = 1;
	this->u8Flow = CONNECTION_FLOW_NONE;

	StringCopy(this->szAdapter, "0.0.0.0");
	this->u16LocalPort = 0;
	StringCopy(this->szRemoteAddress, "127.0.0.1");
	this->u16RemotePort = 2000;
	this->u8SokType = CONNECTION_SOK_UDP;
	this->bTelnet = FALSE;

	this->szDevice[0] = 0;

	this->u8Highlight = CONNECTION_HIGHLIGHT_NONE;

	this->pNext = NULL;
}
// CConnection()


CConnection::~CConnection()
{
}
// ~CConnection()


// ************************************************************************************************
//
//	Function:	Add / Remove / RemoveAll / Find / Count / At / IndexOf
//
// ************************************************************************************************
//
CConnection* CConnection::Add(const char* szName, uint8_t u8Type)
{
	CConnection*	pNew = new CConnection();
	CConnection*	pC;

	UniqueName(pNew->szName, (szName && szName[0]) ? szName : "Connection", NULL);
	pNew->u8Type = (u8Type < CONNECTION_TYPES) ? u8Type : CONNECTION_SERIAL;

	if (pConnections == NULL)
		pConnections = pNew;
	else
	{
		for (pC = pConnections; pC->pNext; pC = pC->pNext)
			;
		pC->pNext = pNew;
	}

	return pNew;
}
// Add()


void CConnection::Remove(CConnection* pConnection)
{
	CConnection**	ppC;

	for (ppC = &pConnections; *ppC; ppC = &(*ppC)->pNext)
	{
		if (*ppC == pConnection)
		{
			*ppC = pConnection->pNext;
			delete pConnection;
			return;
		}
	}
}
// Remove()


void CConnection::RemoveAll(void)
{
	CConnection*	pNext;

	while (pConnections)
	{
		pNext = pConnections->pNext;
		delete pConnections;
		pConnections = pNext;
	}
}
// RemoveAll()


CConnection* CConnection::Find(const char* szName)
{
	CConnection*	pC;

	for (pC = pConnections; pC; pC = pC->pNext)
		if (szName && (_stricmp(pC->szName, szName) == 0))
			return pC;

	return NULL;
}
// Find()


int32_t CConnection::Count(void)
{
	int32_t			s32Count = 0;
	CConnection*	pC;

	for (pC = pConnections; pC; pC = pC->pNext)
		++s32Count;

	return s32Count;
}
// Count()


CConnection* CConnection::At(int32_t s32Index)
{
	CConnection*	pC = pConnections;

	while (pC && (s32Index-- > 0))
		pC = pC->pNext;

	return (s32Index < 0) ? pC : NULL;
}
// At()


int32_t CConnection::IndexOf(CConnection* pConnection)
{
	int32_t			n = 0;
	CConnection*	pC;

	for (pC = pConnections; pC; pC = pC->pNext, ++n)
		if (pC == pConnection)
			return n;

	return -1;
}
// IndexOf()


// ************************************************************************************************
//
//	Function:	UniqueName
//
//	Usage:		szWanted, or "szWanted 2", "szWanted 3" ... - whichever no other Connection has
//
//	Params:		szDest		- The name (CONNECTION_NAME_MAX)
//				szWanted	- What it would like to be
//				pExcept		- Ignore this one (itself, when renaming)
//
// ************************************************************************************************
//
void CConnection::UniqueName(char* szDest, const char* szWanted, CConnection* pExcept)
{
	char			szTry[CONNECTION_NAME_MAX];
	CConnection*	pC;
	int32_t			n = 1;
	BOOL			bTaken;

	strncpy_s(szTry, sizeof(szTry), szWanted, _TRUNCATE);
	for (;;)
	{
		bTaken = FALSE;
		for (pC = pConnections; pC && !bTaken; pC = pC->pNext)
			bTaken = (pC != pExcept) && (_stricmp(pC->szName, szTry) == 0);
		if (!bTaken)
			break;
		++n;
		sprintf_s(szTry, sizeof(szTry), "%.*s %d", (int)(CONNECTION_NAME_MAX - 8), szWanted, (int)n);
	}

	strncpy_s(szDest, CONNECTION_NAME_MAX, szTry, _TRUNCATE);
}
// UniqueName()


// ************************************************************************************************
//
//	Function:	TypeName
//
// ************************************************************************************************
//
const char* CConnection::TypeName(uint8_t u8Type)
{
	switch (u8Type)
	{
		case CONNECTION_ETHERNET:	return "Ethernet";
		case CONNECTION_BLUETOOTH:	return "Bluetooth";
		default:					return "Serial";
	}
}
// TypeName()


// ************************************************************************************************
//
//	Function:	HighlightName / FindByPort
//
// ************************************************************************************************
//
const char* CConnection::HighlightName(uint8_t u8Highlight)
{
	switch (u8Highlight)
	{
		case CONNECTION_HIGHLIGHT_NMEA:	return "NMEA 0183";
		default:						return "None";
	}
}
// HighlightName()


CConnection* CConnection::FindByPort(const char* szPort)
{
	CConnection*	pC;
	const char*		p;

	if ((szPort == NULL) || (szPort[0] == 0))
		return NULL;
	p = (strncmp(szPort, "\\\\.\\", 4) == 0) ? szPort + 4 : szPort;					// "\\.\COM12" is COM12

	for (pC = pConnections; pC; pC = pC->pNext)
		if ((pC->u8Type == CONNECTION_SERIAL) && (_stricmp(pC->szPort, p) == 0))
			return pC;

	return NULL;
}
// FindByPort()


// ************************************************************************************************
//
//	Function:	ClearSessions
//
//	Usage:		Forget the saved Sessions (frees their settings)
//
// ************************************************************************************************
//
void CConnection::ClearSessions(void)
{
	for (int32_t n = 0; n < s32Sessions; ++n)
	{
		delete tsSessions[n].pSettings;
		tsSessions[n].pSettings = NULL;
	}
	s32Sessions = 0;
}
// ClearSessions()
// ************************************************************************************************
//
//	Function:	DefaultSpec
//
//	Usage:		Where the Connections live until File > Open / Save say otherwise
//
//	Returns:	'<Root>\_Config\Default.terminus'
//
// ************************************************************************************************
//
const char* CConnection::DefaultSpec(void)
{
	static char	szSpec[MAX_PATH];

	StringCopy(szSpec, szRegRootFolder);
	StringAppendSlash(szSpec);
	StringCat(szSpec, SZ_CONFIG_FOLDER);
	StringAppendSlash(szSpec);
	StringCat(szSpec, SZ_CONNECTIONS_FILE);
	StringToWindows(szSpec);

	return szSpec;
}
// DefaultSpec()


// ************************************************************************************************
//
//	Function:	Save
//
//	Usage:		Write every Connection to a .terminus file (plain XML)
//
//	Params:		szSpec		- The file
//
//	Returns:	TRUE if it was written
//
//	Notes:		Writes a .tmp and swaps it in, so a failure never leaves half a file
//
// ************************************************************************************************
//
BOOL CConnection::Save(const char* szSpec)
{
	char			szTmp[MAX_PATH + 8];
	FILE*			pFile = NULL;
	CConnection*	pC;

	if ((szSpec == NULL) || (szSpec[0] == 0))
		return FALSE;

	sprintf_s(szTmp, sizeof(szTmp), "%s.tmp", szSpec);
	if ((fopen_s(&pFile, szTmp, "wb") != 0) || (pFile == NULL))
	{
		LogPrintf(LOG_FAIL, "Connections: unable to write '%s'", szTmp);
		return FALSE;
	}

	fprintf(pFile, "<?xml version=\"1.0\" encoding=\"windows-1252\"?>\r\n");
	fprintf(pFile, "<Terminus>\r\n");
	for (pC = pConnections; pC; pC = pC->pNext)
	{
		fprintf(pFile, "\t<Connection>\r\n");
		ConnectionWriteFields(pFile, pC);
		fprintf(pFile, "\t</Connection>\r\n");
	}
	// The Sessions open now (they reopen at the next start)
	//
	if (pfnCollectSessions)
		pfnCollectSessions();
	fprintf(pFile, "\t<Tiled>%s</Tiled>\r\n", bTiled ? "1" : "0");
	for (int32_t n = 0; n < s32Sessions; ++n)
	{
		SavedSession_t* pS = &tsSessions[n];
		if (pS->pSettings == NULL)
			continue;
		fprintf(pFile, "\t<Session>\r\n");
		ConnectionWriteFields(pFile, pS->pSettings);
		fprintf(pFile, "\t\t<Window>%d,%d,%d,%d</Window>\r\n", (int)pS->x, (int)pS->y, (int)pS->w, (int)pS->h);
		fprintf(pFile, "\t\t<View>%s</View>\r\n", pS->u8View ? "HEX" : "TERM");
		if (pS->szTitle[0])
			ConnectionWriteText(pFile, "Title", pS->szTitle);
		fprintf(pFile, "\t</Session>\r\n");
	}

	fprintf(pFile, "</Terminus>\r\n");

	if (fclose(pFile) != 0)
	{
		DeleteFileA(szTmp);
		LogPrintf(LOG_FAIL, "Connections: unable to finish '%s'", szTmp);
		return FALSE;
	}

	if (MoveFileExA(szTmp, szSpec, MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH) == FALSE)
	{
		DeleteFileA(szTmp);
		LogPrintf(LOG_FAIL, "Connections: unable to replace '%s' (%u)", szSpec, GetLastError());
		return FALSE;
	}

	LogPrintf(LOG_INFO, "Connections: %d saved to '%s'", Count(), szSpec);

	return TRUE;
}
// Save()


// ************************************************************************************************
//
//	Function:	Load
//
//	Usage:		Replace the list with the Connections in a .terminus file
//
//	Params:		szSpec		- The file
//
//	Returns:	TRUE if it was read (a missing file leaves the list empty, and returns FALSE)
//
//	Notes:		Unknown tags are skipped, so newer files still load
//
// ************************************************************************************************
//
BOOL CConnection::Load(const char* szSpec)
{
	CXML*			pXML;
	CConnection*	pC = NULL;
	char			szLast[MAX_XML_TAG] = "";
	char			szValue[CONNECTION_ADDRESS_MAX];
	BOOL			bTerminus = FALSE;
	SavedSession_t*	pSaved = NULL;												// Inside a <Session>

	RemoveAll();
	ClearSessions();

	if ((szSpec == NULL) || (szSpec[0] == 0) || (GetFileAttributesA(szSpec) == INVALID_FILE_ATTRIBUTES))
		return FALSE;

	pXML = new CXML();
	if (pXML->OpenFileRead((char*)szSpec) == FALSE)
	{
		delete pXML;
		LogPrintf(LOG_WARN, "Connections: unable to read '%s'", szSpec);
		return FALSE;
	}

	while (pXML->Next())
	{
		if (pXML->IsOpenTag())
		{
			StringCopy(szLast, pXML->szTag);
			if (pXML->TagIs("Terminus"))
				bTerminus = TRUE;
			else if (pXML->TagIs("Connection") && bTerminus && (pSaved == NULL))
			{
				pC = new CConnection();												// Named by <Name>, added at </Connection>
			}
			else if (pXML->TagIs("Session") && bTerminus && (s32Sessions < CONNECTION_SESSIONS_MAX))
			{
				pSaved = &tsSessions[s32Sessions];									// Its fields read into pC, kept at </Session>
				ZeroMemory(pSaved, sizeof(*pSaved));
				pC = new CConnection();
			}
		}
		else if (pXML->IsCloseTag())
		{
			if (pXML->TagIs("Session") && pSaved && pC)
			{
				pSaved->pSettings = pC;
				++s32Sessions;
				pSaved = NULL;
				pC = NULL;
			}
			else if (pXML->TagIs("Connection") && pC && (pSaved == NULL))
			{
				CConnection*	pLast;
				char			szName[CONNECTION_NAME_MAX];

				UniqueName(szName, pC->szName[0] ? pC->szName : "Connection", NULL);
				StringCopy(pC->szName, szName);
				if (pConnections == NULL)
					pConnections = pC;
				else
				{
					for (pLast = pConnections; pLast->pNext; pLast = pLast->pNext)
						;
					pLast->pNext = pC;
				}
				pC = NULL;
			}
			szLast[0] = 0;
		}
		else if ((pXML->u8TagID == XML_TAG_VALUE) && (pC == NULL) && (_stricmp(szLast, "Tiled") == 0))
			bTiled = (atoi(pXML->GetString() ? pXML->GetString() : "0") != 0);
		else if ((pXML->u8TagID == XML_TAG_VALUE) && pC)
		{
			strncpy_s(szValue, sizeof(szValue), pXML->GetString() ? pXML->GetString() : "", _TRUNCATE);
			ConnectionUnescape(szValue);

			if (pSaved && (_stricmp(szLast, "Window") == 0))
			{
				int x = 0, y = 0, w = 0, h = 0;
				if (sscanf_s(szValue, "%d,%d,%d,%d", &x, &y, &w, &h) == 4)
				{
					pSaved->x = x;
					pSaved->y = y;
					pSaved->w = w;
					pSaved->h = h;
				}
				continue;
			}
			if (pSaved && (_stricmp(szLast, "View") == 0))
			{
				pSaved->u8View = (_stricmp(szValue, "HEX") == 0) ? 1 : 0;
				continue;
			}
			if (pSaved && (_stricmp(szLast, "Title") == 0))
			{
				strncpy_s(pSaved->szTitle, sizeof(pSaved->szTitle), szValue, _TRUNCATE);
				continue;
			}

			if (_stricmp(szLast, "Name") == 0)					strncpy_s(pC->szName, sizeof(pC->szName), szValue, _TRUNCATE);
			else if (_stricmp(szLast, "Type") == 0)				pC->u8Type = (_stricmp(szValue, "Ethernet") == 0) ? CONNECTION_ETHERNET : ((_stricmp(szValue, "Bluetooth") == 0) ? CONNECTION_BLUETOOTH : CONNECTION_SERIAL);
			else if (_stricmp(szLast, "Port") == 0)				strncpy_s(pC->szPort, sizeof(pC->szPort), szValue, _TRUNCATE);
			else if (_stricmp(szLast, "Baud") == 0)				pC->u32Baud = (uint32_t)strtoul(szValue, NULL, 10);
			else if (_stricmp(szLast, "Parity") == 0)			pC->cParity = (char)toupper((unsigned char)(szValue[0] ? szValue[0] : 'N'));
			else if (_stricmp(szLast, "DataBits") == 0)			pC->u8DataBits = (uint8_t)LIMIT(atoi(szValue), 5, 8);
			else if (_stricmp(szLast, "StopBits") == 0)			pC->u8StopBits = (strcmp(szValue, "1.5") == 0) ? 15 : ((atoi(szValue) == 2) ? 2 : 1);
			else if (_stricmp(szLast, "Flow") == 0)				pC->u8Flow = (_stricmp(szValue, "RTS/CTS") == 0) ? CONNECTION_FLOW_RTS_CTS : ((_stricmp(szValue, "XON/XOFF") == 0) ? CONNECTION_FLOW_XON_XOFF : CONNECTION_FLOW_NONE);
			else if (_stricmp(szLast, "Adapter") == 0)			strncpy_s(pC->szAdapter, sizeof(pC->szAdapter), szValue, _TRUNCATE);
			else if (_stricmp(szLast, "LocalPort") == 0)		pC->u16LocalPort = (uint16_t)atoi(szValue);
			else if (_stricmp(szLast, "RemoteAddress") == 0)	strncpy_s(pC->szRemoteAddress, sizeof(pC->szRemoteAddress), szValue, _TRUNCATE);
			else if (_stricmp(szLast, "RemotePort") == 0)		pC->u16RemotePort = (uint16_t)atoi(szValue);
			else if (_stricmp(szLast, "SokType") == 0)			pC->u8SokType = (_stricmp(szValue, "TCP Client") == 0) ? CONNECTION_SOK_TCP_CLIENT : ((_stricmp(szValue, "TCP Server") == 0) ? CONNECTION_SOK_TCP_SERVER : ((_stricmp(szValue, "Multicast") == 0) ? CONNECTION_SOK_MULTICAST : CONNECTION_SOK_UDP));
			else if (_stricmp(szLast, "Telnet") == 0)			pC->bTelnet = (atoi(szValue) != 0);
			else if (_stricmp(szLast, "Device") == 0)			strncpy_s(pC->szDevice, sizeof(pC->szDevice), szValue, _TRUNCATE);
			else if (_stricmp(szLast, "Highlight") == 0)		pC->u8Highlight = (_stricmp(szValue, HighlightName(CONNECTION_HIGHLIGHT_NMEA)) == 0) ? CONNECTION_HIGHLIGHT_NMEA : CONNECTION_HIGHLIGHT_NONE;
		}
	}

	pXML->Close();
	delete pXML;
	if (pC)
		delete pC;																	// A <Connection> / <Session> that never closed

	LogPrintf(LOG_INFO, "Connections: %d loaded from '%s' (%d Sessions to reopen)", Count(), szSpec, (int)s32Sessions);

	return bTerminus;
}
// Load()


// ************************************************************************************************
//
//	Function:	ConnectionWriteText
//
//	Usage:		<Tag>text</Tag> with & < > escaped
//
// ************************************************************************************************
//
void ConnectionWriteText(FILE* pFile, const char* szTag, const char* szText)
{
	const char*	p;

	fprintf(pFile, "\t\t<%s>", szTag);
	for (p = szText ? szText : ""; *p; ++p)
	{
		switch (*p)
		{
			case '&':	fputs("&amp;", pFile);	break;
			case '<':	fputs("&lt;", pFile);	break;
			case '>':	fputs("&gt;", pFile);	break;
			default:	fputc(*p, pFile);		break;
		}
	}
	fprintf(pFile, "</%s>\r\n", szTag);
}
// ConnectionWriteText()


// ************************************************************************************************
//
//	Function:	ConnectionWriteFields
//
//	Usage:		Every field of a Connection, one tag each (<Connection> and <Session> both use it)
//
// ************************************************************************************************
//
void ConnectionWriteFields(FILE* pFile, CConnection* pC)
{
		ConnectionWriteText(pFile, "Name", pC->szName);
		ConnectionWriteText(pFile, "Type", CConnection::TypeName(pC->u8Type));

		// Every field is kept, whatever the Type - switching tabs loses nothing
		//
		ConnectionWriteText(pFile, "Port", pC->szPort);
		fprintf(pFile, "\t\t<Baud>%u</Baud>\r\n", (unsigned)pC->u32Baud);
		fprintf(pFile, "\t\t<Parity>%c</Parity>\r\n", pC->cParity ? pC->cParity : 'N');
		fprintf(pFile, "\t\t<DataBits>%u</DataBits>\r\n", (unsigned)pC->u8DataBits);
		fprintf(pFile, "\t\t<StopBits>%s</StopBits>\r\n", (pC->u8StopBits == 15) ? "1.5" : ((pC->u8StopBits == 2) ? "2" : "1"));
		fprintf(pFile, "\t\t<Flow>%s</Flow>\r\n", (pC->u8Flow == CONNECTION_FLOW_RTS_CTS) ? "RTS/CTS" : ((pC->u8Flow == CONNECTION_FLOW_XON_XOFF) ? "XON/XOFF" : "None"));

		ConnectionWriteText(pFile, "Adapter", pC->szAdapter);
		fprintf(pFile, "\t\t<LocalPort>%u</LocalPort>\r\n", (unsigned)pC->u16LocalPort);
		ConnectionWriteText(pFile, "RemoteAddress", pC->szRemoteAddress);
		fprintf(pFile, "\t\t<RemotePort>%u</RemotePort>\r\n", (unsigned)pC->u16RemotePort);
		fprintf(pFile, "\t\t<SokType>%s</SokType>\r\n", (pC->u8SokType == CONNECTION_SOK_TCP_CLIENT) ? "TCP Client" : ((pC->u8SokType == CONNECTION_SOK_TCP_SERVER) ? "TCP Server" : ((pC->u8SokType == CONNECTION_SOK_MULTICAST) ? "Multicast" : "UDP")));
		fprintf(pFile, "\t\t<Telnet>%s</Telnet>\r\n", pC->bTelnet ? "1" : "0");

		ConnectionWriteText(pFile, "Device", pC->szDevice);

		ConnectionWriteText(pFile, "Highlight", CConnection::HighlightName(pC->u8Highlight));
}
// ConnectionWriteFields()


// ************************************************************************************************
//
//	Function:	ConnectionUnescape
//
//	Usage:		&amp; &lt; &gt; &quot; &apos; back to the characters, in place
//
// ************************************************************************************************
//
void ConnectionUnescape(char* szText)
{
	static const struct { const char* szEntity; char c; } tsEntities[] = { { "&amp;", '&' }, { "&lt;", '<' }, { "&gt;", '>' }, { "&quot;", '"' }, { "&apos;", '\'' } };
	char*	pS = szText;
	char*	pD = szText;
	size_t	n;
	BOOL	bDone;

	while (*pS)
	{
		bDone = FALSE;
		if (*pS == '&')
		{
			for (n = 0; (n < sizeof(tsEntities) / sizeof(tsEntities[0])) && !bDone; ++n)
			{
				size_t stLen = strlen(tsEntities[n].szEntity);
				if (strncmp(pS, tsEntities[n].szEntity, stLen) == 0)
				{
					*pD++ = tsEntities[n].c;
					pS += stLen;
					bDone = TRUE;
				}
			}
		}
		if (!bDone)
			*pD++ = *pS++;
	}
	*pD = 0;
}
// ConnectionUnescape()

// Connection.cpp
