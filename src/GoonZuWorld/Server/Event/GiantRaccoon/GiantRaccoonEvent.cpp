#include "GiantRaccoonEvent.h"

#include "CommonLogic/CommonLogic.h"
#include "Server/Server.h"
#include "Server/GameDBCore/DBMsg-Item.h"
#include "CommonLogic/MsgType-System.h"

#include <stdio.h>
#include <string.h>

extern cltCommonLogic* pclClient;

// GiantRaccoonSchedule.txt, one spawn slot per line:
//   <hour> <minute> <x> <y> [duration_minutes]
// Lines starting with '#' are ignored.
#define GIANTRACCOON_SCHEDULE_FILE		TEXT("ServerData\\GiantRaccoon\\GiantRaccoonSchedule.txt")
#define GIANTRACCOON_DROP_FILE			TEXT("ServerData\\GiantRaccoon\\GiantRaccoonDrop.txt")
#define GIANTRACCOON_DEFAULT_DURATION	(30 * 60 * 1000)	// ms

CGiantRaccoonEvent::CGiantRaccoonEvent() : cltEvent()
{
	Init();
}

CGiantRaccoonEvent::~CGiantRaccoonEvent()
{
}

void CGiantRaccoonEvent::Init()
{
	for ( SI32 i = 0; i < MAX_GIANTRACCOON_NUM; ++i )
	{
		m_siRaccoonID[i]	= 0;
		m_ptPosition[i].x	= 0;
		m_ptPosition[i].y	= 0;
	}
	m_siActiveSlot	= -1;
	m_siDuration	= 0;
}

// Called once per second from cltServer::GameAction().
void CGiantRaccoonEvent::Action()
{
	if ( true == bEventSwitch )
	{
		if ( pclClient->CurrentClock - dwStartClock > dwLeftClock )
		{
			End();
		}
		else if ( true == AllRaccoonsDead() )
		{
			End();
		}
		else if ( pclClient->CurrentClock - dwLastInfoClock >= GIANTRACCOON_LOCATION_INTERVAL )
		{
			// Re-announce where it currently is, as a world banner only.
			dwLastInfoClock = pclClient->CurrentClock;
			AnnounceLocation();
		}
		return;
	}

	// Idle: start when the wall clock reaches one of the configured slots.
	SI32 siDuration = 0;
	const SI32 siSlot = LoadActiveSlot( &siDuration );
	if ( siSlot < 0 )	return;

	m_siActiveSlot	= siSlot;
	m_siDuration	= ( siDuration > 0 ) ? siDuration : 30;
	Start();
}

// Returns the index of the slot whose hour/minute is now, else -1. The file is
// re-read every tick so the Server Manager can edit the schedule without a restart.
SI32 CGiantRaccoonEvent::LoadActiveSlot( SI32* psiDuration )
{
	FILE* fp = _tfopen( GIANTRACCOON_SCHEDULE_FILE, TEXT("rt") );
	if ( NULL == fp )	return -1;

	cltServer* pclServer = (cltServer*)pclClient;
	if ( NULL == pclServer )	{	fclose( fp );	return -1;	}

	TCHAR szLine[256];
	SI32  siIndex	= 0;
	SI32  siResult	= -1;

	while ( NULL != _fgetts( szLine, 256, fp ) && siIndex < MAX_GIANTRACCOON_NUM )
	{
		TCHAR* p = szLine;
		while ( *p == TEXT(' ') || *p == TEXT('\t') )	++p;
		if ( *p == 0 || *p == TEXT('#') || *p == TEXT('\r') || *p == TEXT('\n') )	continue;

		SI32 siHour = 0, siMinute = 0, siX = 0, siY = 0, siDur = 0;
		if ( _stscanf( p, TEXT("%d %d %d %d %d"), &siHour, &siMinute, &siX, &siY, &siDur ) < 4 )	continue;

		if ( siHour < 0 || siHour > 23 || siMinute < 0 || siMinute > 59 )	continue;
		if ( siX <= 0 || siY <= 0 )	continue;

		// Same minute is enough. The old code also required second == 0, so a tick
		// that landed at HH:MM:01 skipped the slot for the whole day.
		if ( pclServer->sTime.wHour == (WORD)siHour && pclServer->sTime.wMinute == (WORD)siMinute )
		{
			m_ptPosition[siIndex].x = siX;
			m_ptPosition[siIndex].y = siY;
			if ( psiDuration )	*psiDuration = siDur;
			siResult = siIndex;
		}

		++siIndex;
	}

	fclose( fp );
	return siResult;
}

void CGiantRaccoonEvent::Start()
{
	dwStartClock	= pclClient->CurrentClock;
	dwLastInfoClock	= dwStartClock;
	dwLeftClock		= (DWORD)m_siDuration * 60 * 1000;
	bEventSwitch	= true;

	SpawnRaccoons();

	// The initial announcement carries the spawn coordinates and goes to the chat
	// bar; later updates are world banners only.
	TCHAR szMsg[MAX_GIANTRACCOON_MESSAGE] = {0,};
	BuildLocation( szMsg, MAX_GIANTRACCOON_MESSAGE, TEXT("[Event] A Giant Raccoon has appeared at") );
	Broadcast( szMsg );
	pclClient->pclLog->FileConfigPrint( "GiantRaccoon", "Start" );
}

void CGiantRaccoonEvent::SpawnRaccoons()
{
	cltServer* pclServer = (cltServer*)pclClient;
	if ( NULL == pclServer )	return;

	const SI32 siKind = pclClient->GetUniqueFromHash( TEXT("KIND_BIGRACCOON") );
	if ( siKind <= 0 )	return;

	cltMapCommon* pclMap = pclClient->pclMapManager->pclMapArray[MAPINDEX_MAINFIELD];
	if ( NULL == pclMap )	return;

	for ( SI32 i = 0; i < MAX_GIANTRACCOON_NUM; ++i )
	{
		m_siRaccoonID[i] = 0;

		if ( m_ptPosition[i].x <= 0 || m_ptPosition[i].y <= 0 )	continue;

		SI32 siUseX = 0, siUseY = 0;
		if ( false == pclMap->FindEmptyAreaForCharLocate( siKind, m_ptPosition[i].x, m_ptPosition[i].y, 10, &siUseX, &siUseY, true ) )	continue;
		if ( siUseX <= 0 || siUseY <= 0 )	continue;

		cltInnerStatusInfo clStatus;
		clStatus.clEnemyType.Set( ENEMYTYPE_ALLPC, 0 );

		const SI32 siID = pclServer->SetNPCChar( siKind, VILLAGE_NONE, NULL, 1, 0,
			siUseX, siUseY, MAPINDEX_MAINFIELD, NPCITEMMODE_NORMAL, &clStatus );
		if ( siID <= 0 )	continue;

		m_siRaccoonID[i]	= siID;
		m_ptPosition[i].x	= siUseX;
		m_ptPosition[i].y	= siUseY;

		cltCharServer* pclChar = (cltCharServer*)pclClient->pclCM->CR[siID];
		if ( NULL != pclChar )	pclChar->siCharMode = CHARMODE_KINGGURI;

		// Keep the map display name so the announcement can print it.
		// GetTxtFromMgr(MAPINDEX_MAINFIELD) returns text slot 0, which is empty,
		// so the announcement always printed "an unknown location". The map name
		// comes from the map manager, as char.cpp and Event.cpp do.
		m_szAreaName[i][0] = 0;
		if ( NULL != pclClient->pclMapManager )
		{
			const TCHAR* pszMapName = pclClient->pclMapManager->GetMapName( pclChar->GetMapIndex() );
			if ( pszMapName && pszMapName[0] )	StringCchCopy( m_szAreaName[i], 32, pszMapName );
		}
	}
}

void CGiantRaccoonEvent::End()
{
	for ( SI32 i = 0; i < MAX_GIANTRACCOON_NUM; ++i )
	{
		if ( m_siRaccoonID[i] <= 0 )	continue;

		if ( pclClient->pclCM->IsValidID( m_siRaccoonID[i] ) )
		{
			pclClient->pclCM->DeleteChar( m_siRaccoonID[i] );
		}
		m_siRaccoonID[i] = 0;
	}

	bEventSwitch	= false;
	m_siActiveSlot	= -1;

	Broadcast( TEXT("[Event] The Giant Raccoon event has ended.") );
	pclClient->pclLog->FileConfigPrint( "GiantRaccoon", "End" );
}

bool CGiantRaccoonEvent::AllRaccoonsDead()
{
	bool bAnySpawned = false;

	for ( SI32 i = 0; i < MAX_GIANTRACCOON_NUM; ++i )
	{
		if ( m_siRaccoonID[i] <= 0 )	continue;

		bAnySpawned = true;
		if ( pclClient->pclCM->IsValidID( m_siRaccoonID[i] ) )	return false;
	}

	return bAnySpawned;
}

// Called from Server-Attack when a giant raccoon dies.
void CGiantRaccoonEvent::OnRaccoonDie( SI32 siRaccoonID, SI32 siKillerID )
{
	for ( SI32 i = 0; i < MAX_GIANTRACCOON_NUM; ++i )
	{
		if ( m_siRaccoonID[i] != siRaccoonID )	continue;

		m_siRaccoonID[i] = 0;

		// The old code announced the drop to every player on the server; a single
		// notice to the killer is enough and avoids a full char-list broadcast.
		if ( true == pclClient->pclCM->IsValidID( siKillerID ) )
		{
			cltCharServer* pclKiller = (cltCharServer*)pclClient->pclCM->CR[siKillerID];
			if ( NULL != pclKiller )
			{
				TCHAR szMsg[MAX_GIANTRACCOON_MESSAGE] = {0,};
				StringCchPrintf( szMsg, MAX_GIANTRACCOON_MESSAGE,
					TEXT("[Event] %s killed a Giant Raccoon!"), pclKiller->GetName() );
				Broadcast( szMsg );
			}
		}
		break;
	}
}

// Rolls one row of GiantRaccoonDrop.txt for a single hit.
//   <item_unique> <chance_in_10000> [min] [max]
void CGiantRaccoonEvent::RollHitDrop( cltServer* pclServer, cltCharServer* pclAttacker )
{
	if ( NULL == pclServer || NULL == pclAttacker )	return;
	if ( NULL == pclClient->pclItemManager )	return;

	FILE* fp = _tfopen( GIANTRACCOON_DROP_FILE, TEXT("rt") );
	if ( NULL == fp )	return;

	struct SDrop { SI32 siItem; SI32 siChance; SI32 siMin; SI32 siMax; };

	SDrop aDrops[MAX_GIANTRACCOON_DROPS];
	SI32  siCount = 0;
	SI32  siTotal = 0;

	TCHAR szLine[256];
	while ( NULL != _fgetts( szLine, 256, fp ) && siCount < MAX_GIANTRACCOON_DROPS )
	{
		TCHAR* p = szLine;
		while ( *p == TEXT(' ') || *p == TEXT('\t') )	++p;
		if ( *p == 0 || *p == TEXT('#') || *p == TEXT('\r') || *p == TEXT('\n') )	continue;

		SI32 siItem = 0, siChance = 0, siMin = 1, siMax = 1;
		if ( _stscanf( p, TEXT("%d %d %d %d"), &siItem, &siChance, &siMin, &siMax ) < 2 )	continue;
		if ( siItem <= 0 || siChance <= 0 )	continue;

		aDrops[siCount].siItem   = siItem;
		aDrops[siCount].siChance = siChance;
		aDrops[siCount].siMin    = ( siMin > 0 ) ? siMin : 1;
		aDrops[siCount].siMax    = ( siMax >= aDrops[siCount].siMin ) ? siMax : aDrops[siCount].siMin;
		siTotal += siChance;
		++siCount;
	}
	fclose( fp );

	if ( siTotal <= 0 )	return;

	const SI32 siRoll = rand() % 10000;
	SI32 siAcc = 0;

	for ( SI32 i = 0; i < siCount; ++i )
	{
		siAcc += aDrops[i].siChance;
		if ( siRoll >= siAcc )	continue;

		const SI32 siSpan = aDrops[i].siMax - aDrops[i].siMin + 1;
		const SI32 siNum  = aDrops[i].siMin + ( ( siSpan > 1 ) ? ( rand() % siSpan ) : 0 );

		// uiDateUseDay lives on the item info, not behind an accessor.
		SI32 siUsedate = 0;
		const SI32 siRef = pclClient->pclItemManager->FindItemRefFromUnique( aDrops[i].siItem );
		if ( siRef > 0 && NULL != pclClient->pclItemManager->pclItemInfo[siRef] )
		{
			siUsedate = (SI32)pclClient->pclItemManager->pclItemInfo[siRef]->clItem.uiDateUseDay;
		}

		pclAttacker->GiveItem( aDrops[i].siItem, siNum, INPUTITEMPERSON_OPTION_WAR, siUsedate );
		return;
	}
}

// Chat-bar notice (used once, for the spawn announcement).
void CGiantRaccoonEvent::Broadcast( const TCHAR* pszMsg )
{
	if ( NULL == pszMsg || NULL == pclClient || NULL == pclClient->pclCM )	return;

	cltGameMsgResponse_Notice clNotice( const_cast<TCHAR*>(pszMsg), const_cast<TCHAR*>(pszMsg), true );
	cltMsg clMsg( GAMEMSG_RESPONSE_NOTICE, clNotice.siDataSize, (BYTE*)&clNotice );
	pclClient->pclCM->SendAllPersonMsg( (sPacketHeader*)&clMsg );
}

// Side "bonus" notice: the same message the bonus EXP events use. It prints in
// the client as yellow text at the side of the game, not a modal popup.
void CGiantRaccoonEvent::BroadcastWorld( const TCHAR* pszMsg )
{
	if ( NULL == pszMsg || NULL == pclClient || NULL == pclClient->pclCM )	return;

	// /sbonus and friends send "/nt <text>", which is GAMEMSG_RESPONSE_NOTICE
	// with the chat-bar flag set. Using the same type keeps the notice beside the
	// game in yellow text rather than raising the admin popup dialog.
	cltGameMsgResponse_Notice clNotice( const_cast<TCHAR*>(pszMsg), const_cast<TCHAR*>(pszMsg), true );
	cltMsg clMsg( GAMEMSG_RESPONSE_NOTICE, clNotice.siDataSize, (BYTE*)&clNotice );
	pclClient->pclCM->SendAllPersonMsg( (sPacketHeader*)&clMsg );
}

// Builds "<prefix> <map name> (<x>, <y>)" from the live raccoons. When several
// are up, each one is listed.
void CGiantRaccoonEvent::BuildLocation( TCHAR* pDest, size_t destSize, const TCHAR* pszPrefix )
{
	if ( NULL == pDest || destSize == 0 )	return;

	StringCchCopy( pDest, destSize, pszPrefix ? pszPrefix : TEXT("") );
	StringCchCat( pDest, destSize, TEXT(" ") );

	bool bAny = false;

	for ( SI32 i = 0; i < MAX_GIANTRACCOON_NUM; ++i )
	{
		if ( m_siRaccoonID[i] <= 0 )	continue;
		if ( false == pclClient->pclCM->IsValidID( m_siRaccoonID[i] ) )	continue;

		cltCharServer* pclChar = (cltCharServer*)pclClient->pclCM->CR[m_siRaccoonID[i]];
		if ( NULL == pclChar )	continue;

		// The map name is captured at spawn in SpawnRaccoons() from the map text
		// manager, which is how the old event resolved its area names too.
		TCHAR szName[64] = {0,};
		StringCchCopy( szName, 64, m_szAreaName[i] );

		TCHAR szOne[128] = {0,};
		StringCchPrintf( szOne, 128, TEXT("%s%s(%d, %d)"),
			bAny ? TEXT(", ") : TEXT(""),
			szName[0] ? szName : TEXT("Main Field"),
			pclChar->GetX(), pclChar->GetY() );
		StringCchCat( pDest, destSize, szOne );

		bAny = true;
	}

	if ( false == bAny )	StringCchCat( pDest, destSize, TEXT("an unknown location") );
}

void CGiantRaccoonEvent::AnnounceLocation()
{
	TCHAR szMsg[MAX_GIANTRACCOON_MESSAGE] = {0,};
	BuildLocation( szMsg, MAX_GIANTRACCOON_MESSAGE, TEXT("[Event] Giant Raccoon is at") );
	BroadcastWorld( szMsg );
}
