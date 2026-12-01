#pragma once

#include "DBMsg.h"

#define DB_COLLECTION_CAT_COUNT    8
#define DB_COLLECTION_BYTE_PER_CAT 20

class sDBRequest_CollectionLoad
{
public:
	sPacketHeader packetHeader;
	UI16 usCharID;
	SI32 siPersonID;

	sDBRequest_CollectionLoad() { ZeroMemory(this, sizeof(*this)); }
	sDBRequest_CollectionLoad(UI16 id, SI32 personid)
	{
		packetHeader.usSize = sizeof(sDBRequest_CollectionLoad);
		packetHeader.usCmd = DBMSG_REQUEST_COLLECTION_LOAD;
		usCharID = id;
		siPersonID = personid;
	}
};

class sDBResponse_CollectionLoad
{
public:
	sPacketHeader packetHeader;
	UI16 usCharID;
	SI32 siResult;
	SI32 siPersonID;
	SI16 siEquipTitleType;
	SI16 siEquipTitleIndex;
	BYTE byBits[DB_COLLECTION_CAT_COUNT][DB_COLLECTION_BYTE_PER_CAT];

	sDBResponse_CollectionLoad()
	{
		ZeroMemory(this, sizeof(*this));
		siEquipTitleType = -1;
		siEquipTitleIndex = -1;
	}
};

class sDBRequest_CollectionRegister
{
public:
	sPacketHeader packetHeader;
	UI16 usCharID;
	SI32 siPersonID;
	SI16 siType;
	SI16 siIndex;

	sDBRequest_CollectionRegister() { ZeroMemory(this, sizeof(*this)); }
	sDBRequest_CollectionRegister(UI16 id, SI32 personid, SI16 type, SI16 index)
	{
		packetHeader.usSize = sizeof(sDBRequest_CollectionRegister);
		packetHeader.usCmd = DBMSG_REQUEST_COLLECTION_REGISTER;
		usCharID = id;
		siPersonID = personid;
		siType = type;
		siIndex = index;
	}
};

class sDBResponse_CollectionRegister
{
public:
	sPacketHeader packetHeader;
	UI16 usCharID;
	SI32 siResult;
	SI32 siPersonID;
	SI16 siType;
	SI16 siIndex;

	sDBResponse_CollectionRegister() { ZeroMemory(this, sizeof(*this)); }
};

class sDBRequest_CollectionTitleSet
{
public:
	sPacketHeader packetHeader;
	UI16 usCharID;
	SI32 siPersonID;
	SI16 siTitleType;
	SI16 siTitleIndex;

	sDBRequest_CollectionTitleSet() { ZeroMemory(this, sizeof(*this)); }
	sDBRequest_CollectionTitleSet(UI16 id, SI32 personid, SI16 ttype, SI16 tidx)
	{
		packetHeader.usSize = sizeof(sDBRequest_CollectionTitleSet);
		packetHeader.usCmd = DBMSG_REQUEST_COLLECTION_SETTITLE;
		usCharID = id;
		siPersonID = personid;
		siTitleType = ttype;
		siTitleIndex = tidx;
	}
};

class sDBResponse_CollectionTitleSet
{
public:
	sPacketHeader packetHeader;
	UI16 usCharID;
	SI32 siResult;
	SI32 siPersonID;
	SI16 siTitleType;
	SI16 siTitleIndex;

	sDBResponse_CollectionTitleSet()
	{
		ZeroMemory(this, sizeof(*this));
		siTitleType = -1;
		siTitleIndex = -1;
	}
};
