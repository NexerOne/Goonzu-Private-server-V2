#ifndef _GIANTRACCOONEVENT_H_
#define _GIANTRACCOONEVENT_H_

#include <Directives.h>

#include "../../common/Event/event.h"

#define MAX_GIANTRACCOON_NUM		3
#define MAX_GIANTRACCOON_DROPS		64
#define MAX_GIANTRACCOON_MESSAGE	256
#define GIANTRACCOON_LOCATION_INTERVAL	20000	// re-announce location every 20 s

class cltServer;
class cltCharServer;

// Giant Raccoon world event.
//
// Three times per day a giant raccoon (KIND_BIGRACCOON) spawns in the open world.
// Players can only do 1 damage per hit (rule kept in Server-Attack.cpp), and every
// hit rolls GiantRaccoonDrop.txt for a chance at an item.
//
// Replaces CGoonzuKingGuriEvent and the dead CKingGuriEvent. Neither could be
// relied on: the slot loop aborted on the first unconfigured entry, and a slot
// only matched when second == 0, so an event almost never started.
class CGiantRaccoonEvent : public cltEvent
{
public:
	SI32	m_siActiveSlot;						// live slot, -1 when idle
	SI32	m_siDuration;						// minutes
	SI32	m_siRaccoonID[MAX_GIANTRACCOON_NUM];
	POINT	m_ptPosition[MAX_GIANTRACCOON_NUM];
	TCHAR	m_szAreaName[MAX_GIANTRACCOON_NUM][32];

	CGiantRaccoonEvent();
	~CGiantRaccoonEvent();

	void Init();
	void Start();
	void Action();
	void End();

	// Called from Server-Attack when a spawned raccoon dies.
	void OnRaccoonDie( SI32 siRaccoonID, SI32 siKillerID );

	// Rolls the drop table for one hit on a raccoon.
	void RollHitDrop( cltServer* pclServer, cltCharServer* pclAttacker );

	bool IsActive()		const	{	return bEventSwitch;	}
	bool AllRaccoonsDead();

private:
	SI32 LoadActiveSlot( SI32* psiDuration );
	void SpawnRaccoons();
	void Broadcast( const TCHAR* pszMsg );
	void BroadcastWorld( const TCHAR* pszMsg );
	void BuildLocation( TCHAR* pDest, size_t destSize, const TCHAR* pszPrefix );
	void AnnounceLocation();
};

#endif
