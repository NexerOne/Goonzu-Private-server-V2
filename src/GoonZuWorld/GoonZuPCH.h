// GoonZuPCH.h - precompiled header for GoonZuWorld_Server / GoonZuWorld_Client.
//
// Force-included into every translation unit via /FI (ForcedIncludeFiles) and
// precompiled once via GoonZuPCH.cpp (/Yc). Contains ONLY system / SDK headers,
// mirroring the includes (and the macros set before them) at the top of
// Common/CommonHeader.h, Lib/Directives.h and NLib/NDataTypes.h, so the
// preprocessing context of existing sources is unchanged.
//
// Do not add project headers here: every source file is rebuilt when this
// file changes, and project headers change far more often than the SDK.
#ifndef _GOONZUPCH_H
#define _GOONZUPCH_H

// winsock2.h must come before windows.h (otherwise windows.h pulls in the old
// winsock.h and the WSA* / overlapped socket APIs used by ITZNetLib vanish).
// This mirrors NetworkLib/ITZNetLib/ITZBase.h.
#include <winsock2.h>
#include <windows.h>

#define STRSAFE_NO_DEPRECATE
#define STRSAFE_NO_CB_FUNCTIONS
#include <strsafe.h>
#include <tchar.h>

#include <stdio.h>
#include <stdlib.h>
#include <stdarg.h>
#include <string.h>
#include <time.h>
#include <assert.h>
#include <io.h>
#include <math.h>
#include <crtdbg.h>

#include <mmsystem.h>
#include <wingdi.h>
#include <commctrl.h>
#include <windowsx.h>
#include <commdlg.h>
#include <shellapi.h>
#include <ddraw.h>
#include <dsound.h>

#include <vector>
#include <string>
#include <map>
#include <list>

#endif // _GOONZUPCH_H
