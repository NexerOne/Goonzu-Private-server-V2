#pragma once

#include "../Collection/CollectionManager.h"

class cltGameMsgRequest_CollectionInfo
{
public:
	SI32 siReserved;
	cltGameMsgRequest_CollectionInfo() { siReserved = 0; }
};

class cltGameMsgResponse_CollectionInfo
{
public:
	cltPersonCollectionInfo clInfo;
	cltGameMsgResponse_CollectionInfo() { clInfo.Init(); }
};

class cltGameMsgRequest_CollectionRegister
{
public:
	SI16 siType;
	SI16 siIndex;

	cltGameMsgRequest_CollectionRegister(SI16 type = 0, SI16 index = 0)
	{
		siType = type;
		siIndex = index;
	}
};

class cltGameMsgResponse_CollectionRegister
{
public:
	SI16 siResult;
	SI16 siType;
	SI16 siIndex;

	cltGameMsgResponse_CollectionRegister(SI16 res = 0, SI16 type = 0, SI16 index = 0)
	{
		siResult = res;
		siType = type;
		siIndex = index;
	}
};

class cltGameMsgRequest_CollectionSetTitle
{
public:
	SI16 siTitleType;
	SI16 siTitleIndex;

	cltGameMsgRequest_CollectionSetTitle(SI16 ttype = -1, SI16 tidx = -1)
	{
		siTitleType = ttype;
		siTitleIndex = tidx;
	}
};

class cltGameMsgResponse_CollectionSetTitle
{
public:
	SI16 siResult;
	SI16 siTitleType;
	SI16 siTitleIndex;

	cltGameMsgResponse_CollectionSetTitle(SI16 res = 0, SI16 ttype = -1, SI16 tidx = -1)
	{
		siResult = res;
		siTitleType = ttype;
		siTitleIndex = tidx;
	}
};

class cltGameMsgResponse_CollectionTitleBroadcast
{
public:
	SI32 siCharUnique;
	SI16 siTitleType;
	SI16 siTitleIndex;

	cltGameMsgResponse_CollectionTitleBroadcast(SI32 cu = 0, SI16 ttype = -1, SI16 tidx = -1)
	{
		siCharUnique = cu;
		siTitleType = ttype;
		siTitleIndex = tidx;
	}
};
