#pragma once

#include <Directives.h>

class cltCharCommon;
class cltCollectionManager;

enum
{
	COLLECTION_TYPE_CUSHION   = 0,
	COLLECTION_TYPE_CLOTHES   = 1,
	COLLECTION_TYPE_HAT       = 2,
	COLLECTION_TYPE_MANTLE    = 3,
	COLLECTION_TYPE_TRANSFORM = 4,
	COLLECTION_TYPE_SUMMON    = 5,
	COLLECTION_TYPE_HORSE     = 6,
	COLLECTION_TYPE_SOULGUARD = 7,
	COLLECTION_TYPE_MAX       = 8,
	COLLECTION_TITLE_ALL      = 8,
	COLLECTION_TITLE_TYPE_MAX = 9,
};

enum
{
	COLLECTION_ATB_NONE         = 0,
	COLLECTION_ATB_ONLY_ITEM    = 1,
	COLLECTION_ATB_AUTO_COLLECT = 2,
	COLLECTION_ATB_ONLY_KIND    = 3,
};

enum
{
	COLLECTION_ANI_MODE_NONE  = 0,
	COLLECTION_ANI_MODE_SPR   = 1,
	COLLECTION_ANI_MODE_EQUIP = 2,
	COLLECTION_ANI_MODE_KIND  = 3,
};

#define MAX_COLLECTION_INDEX         160
#define MAX_COLLECTION_BYTE_LEN      (MAX_COLLECTION_INDEX / 8)
#define MAX_COLLECTION_ITEM_COUNT    700
#define MAX_COLLECTION_VOUCHER_COUNT 64
#define MAX_COLLECTION_TITLE_COUNT   64

struct cltCollectionEntry
{
	SI16 siType;
	SI16 siIndex;
	SI32 siItemUnique;
	SI32 siKind;
	SI16 siAtb;
	SI16 siPoint;
	SI32 siExplainTextNum;
	SI16 siAniMode;
	SI16 siAdjustX;
	SI16 siAdjustY;
	SI16 siAniDelay;
	TCHAR szSprFile[128];
	TCHAR szDesc[64];

	void Init() { ZeroMemory(this, sizeof(*this)); }
};

struct cltCollectionVoucher
{
	SI32 siItemUnique;
	SI16 siType;
	SI16 siIndex;

	void Init() { ZeroMemory(this, sizeof(*this)); }
};

struct cltCollectionTitle
{
	SI16 siTitleType;
	SI16 siTitleIndex;
	SI32 siTitleTextNum;
	SI32 siAchievePoint;
	SI32 siExplainTextNum;
	SI32 siPAtk;
	SI32 siPDef;
	SI32 siMAtk;
	SI32 siMDef;
	SI32 siStr;
	SI32 siDex;
	SI32 siVit;
	SI32 siMag;
	SI32 siHnd;
	SI32 siLuk;
	SI32 siWis;

	void Init() { ZeroMemory(this, sizeof(*this)); }
};

class cltPersonCollectionInfo
{
public:
	BYTE byBits[COLLECTION_TYPE_MAX][MAX_COLLECTION_BYTE_LEN];
	SI16 siEquipTitleType;
	SI16 siEquipTitleIndex;

	cltPersonCollectionInfo() { Init(); }

	void Init()
	{
		ZeroMemory(byBits, sizeof(byBits));
		siEquipTitleType = -1;
		siEquipTitleIndex = -1;
	}

	void Set(const cltPersonCollectionInfo* pSrc)
	{
		if (pSrc) memcpy(this, pSrc, sizeof(cltPersonCollectionInfo));
	}

	bool IsRegistered(SI16 siType, SI16 siIndex) const
	{
		if (siType < 0 || siType >= COLLECTION_TYPE_MAX) return false;
		if (siIndex < 0 || siIndex >= MAX_COLLECTION_INDEX) return false;
		return (byBits[siType][siIndex >> 3] & (1 << (siIndex & 7))) != 0;
	}

	void SetRegistered(SI16 siType, SI16 siIndex, bool bRegistered = true)
	{
		if (siType < 0 || siType >= COLLECTION_TYPE_MAX) return;
		if (siIndex < 0 || siIndex >= MAX_COLLECTION_INDEX) return;
		if (bRegistered)
			byBits[siType][siIndex >> 3] |= (BYTE)(1 << (siIndex & 7));
		else
			byBits[siType][siIndex >> 3] &= (BYTE)~(1 << (siIndex & 7));
	}

	SI32 GetCategoryCount(const cltCollectionManager* pclMgr, SI16 siType) const;
	SI32 GetCategoryPoint(const cltCollectionManager* pclMgr, SI16 siType) const;
	SI32 GetTotalPoint(const cltCollectionManager* pclMgr) const;
};

class cltCollectionManager
{
public:
	cltCollectionManager();
	~cltCollectionManager();

	void Init();
	BOOL LoadAllData();

	static SI16 ParseCollectionType(const TCHAR* pszType);
	static SI16 ParseCollectionAtb(const TCHAR* pszAtb);
	static SI16 ParseCollectionAniMode(const TCHAR* pszMode);
	static const TCHAR* GetCategoryName(SI16 siType);

	SI32 GetEntryCount() const { return m_siEntryCount; }
	const cltCollectionEntry* GetEntryByArrayIndex(SI32 idx) const
	{
		if (idx < 0 || idx >= m_siEntryCount) return NULL;
		return &m_Entries[idx];
	}
	const cltCollectionEntry* GetEntry(SI16 siType, SI16 siIndex) const;
	const cltCollectionEntry* FindEntryByItemUnique(SI32 siItemUnique) const;
	const cltCollectionVoucher* FindVoucherByItemUnique(SI32 siItemUnique) const;
	const cltCollectionVoucher* FindVoucherForSlot(SI16 siType, SI16 siIndex) const;

	SI32 GetCategoryTotalCount(SI16 siType) const;

	SI32 GetTitleCount() const { return m_siTitleCount; }
	const cltCollectionTitle* GetTitleByArrayIndex(SI32 idx) const
	{
		if (idx < 0 || idx >= m_siTitleCount) return NULL;
		return &m_Titles[idx];
	}
	const cltCollectionTitle* GetTitle(SI16 siTitleType, SI16 siTitleIndex) const;

	bool IsTitleUnlocked(const cltPersonCollectionInfo* pInfo, SI16 siTitleType, SI16 siTitleIndex) const;

	SI32 CheckCollectibleOnChar(cltCharCommon* pclChar, const cltCollectionEntry* pEntry, SI32* pOutConsumePos) const;

protected:
	BOOL LoadCollectionInfo();
	BOOL LoadCollectionItemInfo();
	BOOL LoadCollectionTitleInfo();

	cltCollectionEntry   m_Entries[MAX_COLLECTION_ITEM_COUNT];
	SI32                 m_siEntryCount;

	cltCollectionVoucher m_Vouchers[MAX_COLLECTION_VOUCHER_COUNT];
	SI32                 m_siVoucherCount;

	cltCollectionTitle   m_Titles[MAX_COLLECTION_TITLE_COUNT];
	SI32                 m_siTitleCount;
};
