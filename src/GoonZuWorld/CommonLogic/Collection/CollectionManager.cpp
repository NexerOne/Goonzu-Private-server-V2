#include "../CommonLogic.h"
#include "CollectionManager.h"
#include "../../common/Char/CharCommon/Char-Common.h"
#include "../../common/Horse/Horse.h"
#include "../../common/SoulGuard/SoulGuard.h"
#include "NDataLoader.h"

extern cltCommonLogic* pclClient;

SI32 cltPersonCollectionInfo::GetCategoryCount(const cltCollectionManager* pclMgr, SI16 siType) const
{
	if (!pclMgr || siType < 0 || siType >= COLLECTION_TYPE_MAX) return 0;
	SI32 count = 0;
	SI32 total = pclMgr->GetEntryCount();
	for (SI32 i = 0; i < total; ++i)
	{
		const cltCollectionEntry* pEntry = pclMgr->GetEntryByArrayIndex(i);
		if (pEntry && pEntry->siType == siType && IsRegistered(siType, pEntry->siIndex))
			++count;
	}
	return count;
}

SI32 cltPersonCollectionInfo::GetCategoryPoint(const cltCollectionManager* pclMgr, SI16 siType) const
{
	if (!pclMgr || siType < 0 || siType >= COLLECTION_TYPE_MAX) return 0;
	SI32 pts = 0;
	SI32 total = pclMgr->GetEntryCount();
	for (SI32 i = 0; i < total; ++i)
	{
		const cltCollectionEntry* pEntry = pclMgr->GetEntryByArrayIndex(i);
		if (pEntry && pEntry->siType == siType && IsRegistered(siType, pEntry->siIndex))
			pts += pEntry->siPoint;
	}
	return pts;
}

SI32 cltPersonCollectionInfo::GetTotalPoint(const cltCollectionManager* pclMgr) const
{
	if (!pclMgr) return 0;
	SI32 pts = 0;
	SI32 total = pclMgr->GetEntryCount();
	for (SI32 i = 0; i < total; ++i)
	{
		const cltCollectionEntry* pEntry = pclMgr->GetEntryByArrayIndex(i);
		if (pEntry && IsRegistered(pEntry->siType, pEntry->siIndex))
			pts += pEntry->siPoint;
	}
	return pts;
}

cltCollectionManager::cltCollectionManager()
{
	Init();
}

cltCollectionManager::~cltCollectionManager()
{
}

void cltCollectionManager::Init()
{
	ZeroMemory(m_Entries, sizeof(m_Entries));
	m_siEntryCount = 0;
	ZeroMemory(m_Vouchers, sizeof(m_Vouchers));
	m_siVoucherCount = 0;
	ZeroMemory(m_Titles, sizeof(m_Titles));
	m_siTitleCount = 0;
}

SI16 cltCollectionManager::ParseCollectionType(const TCHAR* pszType)
{
	if (!pszType) return -1;
	if (_tcsicmp(pszType, TEXT("COLLECTION_TYPE_CUSHION")) == 0)   return COLLECTION_TYPE_CUSHION;
	if (_tcsicmp(pszType, TEXT("COLLECTION_TYPE_CLOTHES")) == 0)   return COLLECTION_TYPE_CLOTHES;
	if (_tcsicmp(pszType, TEXT("COLLECTION_TYPE_HAT")) == 0)       return COLLECTION_TYPE_HAT;
	if (_tcsicmp(pszType, TEXT("COLLECTION_TYPE_MANTLE")) == 0)    return COLLECTION_TYPE_MANTLE;
	if (_tcsicmp(pszType, TEXT("COLLECTION_TYPE_TRANSFORM")) == 0) return COLLECTION_TYPE_TRANSFORM;
	if (_tcsicmp(pszType, TEXT("COLLECTION_TYPE_SUMMON")) == 0)    return COLLECTION_TYPE_SUMMON;
	if (_tcsicmp(pszType, TEXT("COLLECTION_TYPE_HORSE")) == 0)     return COLLECTION_TYPE_HORSE;
	if (_tcsicmp(pszType, TEXT("COLLECTION_TYPE_SOULGUARD")) == 0) return COLLECTION_TYPE_SOULGUARD;
	if (_tcsicmp(pszType, TEXT("COLLECTION_TITLE_ALL")) == 0)      return COLLECTION_TITLE_ALL;
	return -1;
}

SI16 cltCollectionManager::ParseCollectionAtb(const TCHAR* pszAtb)
{
	if (!pszAtb) return COLLECTION_ATB_NONE;
	if (_tcsicmp(pszAtb, TEXT("COLLECTION_ATB_ONLY_ITEM")) == 0)    return COLLECTION_ATB_ONLY_ITEM;
	if (_tcsicmp(pszAtb, TEXT("COLLECTION_ATB_AUTO_COLLECT")) == 0) return COLLECTION_ATB_AUTO_COLLECT;
	if (_tcsicmp(pszAtb, TEXT("COLLECTION_ATB_ONLY_KIND")) == 0)    return COLLECTION_ATB_ONLY_KIND;
	return COLLECTION_ATB_NONE;
}

SI16 cltCollectionManager::ParseCollectionAniMode(const TCHAR* pszMode)
{
	if (!pszMode) return COLLECTION_ANI_MODE_NONE;
	if (_tcsicmp(pszMode, TEXT("COLLECTION_ANI_MODE_SPR")) == 0)   return COLLECTION_ANI_MODE_SPR;
	if (_tcsicmp(pszMode, TEXT("COLLECTION_ANI_MODE_EQUIP")) == 0) return COLLECTION_ANI_MODE_EQUIP;
	if (_tcsicmp(pszMode, TEXT("COLLECTION_ANI_MODE_KIND")) == 0)  return COLLECTION_ANI_MODE_KIND;
	return COLLECTION_ANI_MODE_NONE;
}

const TCHAR* cltCollectionManager::GetCategoryName(SI16 siType)
{
	switch (siType)
	{
	case COLLECTION_TYPE_CUSHION:   return TEXT("Cushion");
	case COLLECTION_TYPE_CLOTHES:   return TEXT("Clothes");
	case COLLECTION_TYPE_HAT:       return TEXT("Hat");
	case COLLECTION_TYPE_MANTLE:    return TEXT("Mantle");
	case COLLECTION_TYPE_TRANSFORM: return TEXT("Spirit");
	case COLLECTION_TYPE_SUMMON:    return TEXT("Summon");
	case COLLECTION_TYPE_HORSE:     return TEXT("Mount");
	case COLLECTION_TYPE_SOULGUARD: return TEXT("Soul Guard");
	case COLLECTION_TITLE_ALL:      return TEXT("Global Stats");
	default:                        return TEXT("Unknown");
	}
}

BOOL cltCollectionManager::LoadAllData()
{
	Init();
	BOOL ok1 = LoadCollectionInfo();
	LoadCollectionItemInfo();
	BOOL ok3 = LoadCollectionTitleInfo();
	return (ok1 && ok3);
}

BOOL cltCollectionManager::LoadCollectionInfo()
{
	NDataLoader dataloader;
	if (!dataloader.LoadDataFromFile(TEXT("Data/CollectionInfo.txt")))
		return FALSE;

	TCHAR szType[64] = {0,};
	SI32  siIndex = 0;
	SI32  siItemUnique = 0;
	TCHAR szKind[64] = {0,};
	TCHAR szAtb[64] = {0,};
	SI32  siPoint = 0;
	TCHAR szAniMode[64] = {0,};
	SI32  siAniParam = 0;
	SI32  siAdjustX = 0;
	SI32  siAdjustY = 0;
	SI32  siGender = 0;
	SI32  siDrawDir = 0;
	TCHAR szSpr[128] = {0,};
	SI32  siExplainTextNum = 0;
	SI32  siFontIndex = 0;
	TCHAR szDesc[128] = {0,};

	NDataTypeInfo pDataTypeInfo[] =
	{
		NDATA_MBSTRING, szType,            sizeof(szType),
		NDATA_INT32,    &siIndex,          sizeof(siIndex),
		NDATA_INT32,    &siItemUnique,     sizeof(siItemUnique),
		NDATA_MBSTRING, szKind,            sizeof(szKind),
		NDATA_MBSTRING, szAtb,             sizeof(szAtb),
		NDATA_INT32,    &siPoint,          sizeof(siPoint),
		NDATA_MBSTRING, szAniMode,         sizeof(szAniMode),
		NDATA_INT32,    &siAniParam,       sizeof(siAniParam),
		NDATA_INT32,    &siAdjustX,        sizeof(siAdjustX),
		NDATA_INT32,    &siAdjustY,        sizeof(siAdjustY),
		NDATA_INT32,    &siGender,         sizeof(siGender),
		NDATA_INT32,    &siDrawDir,        sizeof(siDrawDir),
		NDATA_MBSTRING, szSpr,             sizeof(szSpr),
		NDATA_INT32,    &siExplainTextNum, sizeof(siExplainTextNum),
		NDATA_INT32,    &siFontIndex,      sizeof(siFontIndex),
		NDATA_MBSTRING, szDesc,            sizeof(szDesc),
		0, 0, 0
	};
	dataloader.RegDataType(pDataTypeInfo);

	while (!dataloader.IsEndOfData())
	{
		szType[0] = 0; szKind[0] = 0; szAtb[0] = 0; szAniMode[0] = 0; szSpr[0] = 0; szDesc[0] = 0;
		siIndex = 0; siItemUnique = 0; siPoint = 0; siAdjustX = 0; siAdjustY = 0; siDrawDir = 0; siExplainTextNum = 0;
		if (dataloader.ReadData())
		{
			SI16 colType = ParseCollectionType(szType);
			if (colType < 0 || colType >= COLLECTION_TYPE_MAX) continue;
			if (siIndex < 0 || siIndex >= MAX_COLLECTION_INDEX) continue;
			if (m_siEntryCount >= MAX_COLLECTION_ITEM_COUNT) break;

			cltCollectionEntry& e = m_Entries[m_siEntryCount++];
			e.Init();
			e.siType = colType;
			e.siIndex = (SI16)siIndex;
			e.siItemUnique = siItemUnique;
			e.siKind = (szKind[0] && pclClient) ? pclClient->GetUniqueFromHash(szKind) : 0;
			e.siAtb = ParseCollectionAtb(szAtb);
			e.siPoint = (SI16)(siPoint > 0 ? siPoint : 2);
			e.siExplainTextNum = siExplainTextNum;
			e.siAniMode = ParseCollectionAniMode(szAniMode);
			e.siAdjustX = (SI16)siAdjustX;
			e.siAdjustY = (SI16)siAdjustY;
			e.siAniDelay = (SI16)(siDrawDir > 0 ? siDrawDir : 100);
			StringCchCopy(e.szSprFile, 128, szSpr);
			StringCchCopy(e.szDesc, 64, szDesc);
		}
	}
	return (m_siEntryCount > 0);
}

BOOL cltCollectionManager::LoadCollectionItemInfo()
{
	NDataLoader dataloader;
	if (!dataloader.LoadDataFromFile(TEXT("Data/CollectionItemInfo.txt")))
		return FALSE;

	SI32  siItemUnique = 0;
	TCHAR szType[64] = {0,};
	SI32  siIndex = 0;
	TCHAR szDesc[128] = {0,};

	NDataTypeInfo pDataTypeInfo[] =
	{
		NDATA_INT32,    &siItemUnique, sizeof(siItemUnique),
		NDATA_MBSTRING, szType,        sizeof(szType),
		NDATA_INT32,    &siIndex,      sizeof(siIndex),
		NDATA_MBSTRING, szDesc,        sizeof(szDesc),
		0, 0, 0
	};
	dataloader.RegDataType(pDataTypeInfo);

	while (!dataloader.IsEndOfData())
	{
		szType[0] = 0; siItemUnique = 0; siIndex = 0;
		if (dataloader.ReadData())
		{
			SI16 colType = ParseCollectionType(szType);
			if (siItemUnique <= 0 || colType < 0 || colType >= COLLECTION_TYPE_MAX) continue;
			if (m_siVoucherCount >= MAX_COLLECTION_VOUCHER_COUNT) break;

			cltCollectionVoucher& v = m_Vouchers[m_siVoucherCount++];
			v.Init();
			v.siItemUnique = siItemUnique;
			v.siType = colType;
			v.siIndex = (SI16)siIndex;
		}
	}
	return TRUE;
}

BOOL cltCollectionManager::LoadCollectionTitleInfo()
{
	NDataLoader dataloader;
	if (!dataloader.LoadDataFromFile(TEXT("Data/CollectionTitleInfo.txt")))
		return FALSE;

	TCHAR szType[64] = {0,};
	SI32 siIndex = 0, siText = 0, siApt = 0, siExplain = 0;
	SI32 siPAtk = 0, siPDef = 0, siMAtk = 0, siMDef = 0;
	SI32 siStr = 0, siDex = 0, siVit = 0, siMag = 0, siHnd = 0, siLuk = 0, siWis = 0, siHide = 0;
	TCHAR szDesc[128] = {0,};

	NDataTypeInfo pDataTypeInfo[] =
	{
		NDATA_MBSTRING, szType,     sizeof(szType),
		NDATA_INT32,    &siIndex,   sizeof(siIndex),
		NDATA_INT32,    &siText,    sizeof(siText),
		NDATA_INT32,    &siApt,     sizeof(siApt),
		NDATA_INT32,    &siExplain, sizeof(siExplain),
		NDATA_INT32,    &siPAtk,    sizeof(siPAtk),
		NDATA_INT32,    &siPDef,    sizeof(siPDef),
		NDATA_INT32,    &siMAtk,    sizeof(siMAtk),
		NDATA_INT32,    &siMDef,    sizeof(siMDef),
		NDATA_INT32,    &siStr,     sizeof(siStr),
		NDATA_INT32,    &siDex,     sizeof(siDex),
		NDATA_INT32,    &siVit,     sizeof(siVit),
		NDATA_INT32,    &siMag,     sizeof(siMag),
		NDATA_INT32,    &siHnd,     sizeof(siHnd),
		NDATA_INT32,    &siLuk,     sizeof(siLuk),
		NDATA_INT32,    &siWis,     sizeof(siWis),
		NDATA_INT32,    &siHide,    sizeof(siHide),
		NDATA_MBSTRING, szDesc,     sizeof(szDesc),
		0, 0, 0
	};
	dataloader.RegDataType(pDataTypeInfo);

	while (!dataloader.IsEndOfData())
	{
		szType[0] = 0;
		if (dataloader.ReadData())
		{
			SI16 ttype = ParseCollectionType(szType);
			if (ttype < 0 || ttype >= COLLECTION_TITLE_TYPE_MAX) continue;
			if (m_siTitleCount >= MAX_COLLECTION_TITLE_COUNT) break;

			cltCollectionTitle& t = m_Titles[m_siTitleCount++];
			t.Init();
			t.siTitleType = ttype;
			t.siTitleIndex = (SI16)siIndex;
			t.siTitleTextNum = siText;
			t.siAchievePoint = siApt;
			t.siExplainTextNum = siExplain;
			t.siPAtk = siPAtk; t.siPDef = siPDef;
			t.siMAtk = siMAtk; t.siMDef = siMDef;
			t.siStr = siStr; t.siDex = siDex; t.siVit = siVit;
			t.siMag = siMag; t.siHnd = siHnd; t.siLuk = siLuk; t.siWis = siWis;
		}
	}
	return (m_siTitleCount > 0);
}

const cltCollectionEntry* cltCollectionManager::GetEntry(SI16 siType, SI16 siIndex) const
{
	for (SI32 i = 0; i < m_siEntryCount; ++i)
	{
		if (m_Entries[i].siType == siType && m_Entries[i].siIndex == siIndex)
			return &m_Entries[i];
	}
	return NULL;
}

const cltCollectionEntry* cltCollectionManager::FindEntryByItemUnique(SI32 siItemUnique) const
{
	if (siItemUnique <= 0) return NULL;
	for (SI32 i = 0; i < m_siEntryCount; ++i)
	{
		if (m_Entries[i].siItemUnique == siItemUnique)
			return &m_Entries[i];
	}
	return NULL;
}

const cltCollectionVoucher* cltCollectionManager::FindVoucherByItemUnique(SI32 siItemUnique) const
{
	if (siItemUnique <= 0) return NULL;
	for (SI32 i = 0; i < m_siVoucherCount; ++i)
	{
		if (m_Vouchers[i].siItemUnique == siItemUnique)
			return &m_Vouchers[i];
	}
	return NULL;
}

const cltCollectionVoucher* cltCollectionManager::FindVoucherForSlot(SI16 siType, SI16 siIndex) const
{
	for (SI32 i = 0; i < m_siVoucherCount; ++i)
	{
		if (m_Vouchers[i].siType == siType && m_Vouchers[i].siIndex == siIndex)
			return &m_Vouchers[i];
	}
	return NULL;
}

SI32 cltCollectionManager::GetCategoryTotalCount(SI16 siType) const
{
	SI32 cnt = 0;
	for (SI32 i = 0; i < m_siEntryCount; ++i)
	{
		if (m_Entries[i].siType == siType) ++cnt;
	}
	return cnt;
}

const cltCollectionTitle* cltCollectionManager::GetTitle(SI16 siTitleType, SI16 siTitleIndex) const
{
	if (siTitleType < 0 || siTitleIndex < 0) return NULL;
	for (SI32 i = 0; i < m_siTitleCount; ++i)
	{
		if (m_Titles[i].siTitleType == siTitleType && m_Titles[i].siTitleIndex == siTitleIndex)
			return &m_Titles[i];
	}
	return NULL;
}

bool cltCollectionManager::IsTitleUnlocked(const cltPersonCollectionInfo* pInfo, SI16 siTitleType, SI16 siTitleIndex) const
{
	if (!pInfo) return false;
	const cltCollectionTitle* pTitle = GetTitle(siTitleType, siTitleIndex);
	if (!pTitle || pTitle->siAchievePoint <= 0) return false;

	if (siTitleType == COLLECTION_TITLE_ALL)
		return pInfo->GetTotalPoint(this) >= pTitle->siAchievePoint;

	return pInfo->GetCategoryPoint(this, siTitleType) >= pTitle->siAchievePoint;
}

SI32 cltCollectionManager::CheckCollectibleOnChar(cltCharCommon* pclChar, const cltCollectionEntry* pEntry, SI32* pOutConsumePos) const
{
	if (pOutConsumePos) *pOutConsumePos = -1;
	if (!pclChar || !pclChar->pclCI || !pEntry) return 0;

	const cltCollectionVoucher* pVoucher = FindVoucherForSlot(pEntry->siType, pEntry->siIndex);
	if (pVoucher)
	{
		for (SI32 pos = PERSONITEM_INV0; pos < MAX_ITEM_PER_PERSON; ++pos)
		{
			if (pclChar->pclCI->clCharItem.clItem[pos].siUnique == pVoucher->siItemUnique &&
				pclChar->pclCI->clCharItem.clItem[pos].siItemNum >= 1)
			{
				if (pOutConsumePos) *pOutConsumePos = pos;
				return 2;
			}
		}
	}

	SI32 invPos = -1;
	if (pEntry->siItemUnique > 0)
	{
		SI32 startPos = (pEntry->siAtb == COLLECTION_ATB_AUTO_COLLECT) ? 0 : PERSONITEM_INV0;
		for (SI32 pos = startPos; pos < MAX_ITEM_PER_PERSON; ++pos)
		{
			if (pclChar->pclCI->clCharItem.clItem[pos].siUnique == pEntry->siItemUnique &&
				pclChar->pclCI->clCharItem.clItem[pos].siItemNum >= 1)
			{
				invPos = pos;
				break;
			}
		}
	}

	if (pEntry->siAtb == COLLECTION_ATB_ONLY_ITEM)
	{
		if (invPos >= PERSONITEM_INV0)
		{
			if (pOutConsumePos) *pOutConsumePos = invPos;
			return 1;
		}
		return 0;
	}

	if (pEntry->siAtb == COLLECTION_ATB_AUTO_COLLECT)
	{
		return (invPos >= 0) ? 1 : 0;
	}

	if (invPos >= 0)
		return 1;

	if (pEntry->siKind > 0)
	{
		switch (pEntry->siType)
		{
		case COLLECTION_TYPE_TRANSFORM:
			for (SI32 i = 0; i < MAX_TRANSFORM_CHAR; ++i)
			{
				if ((SI32)pclChar->clTransFormInfo.clTransForm[i].uiCanTransFormKind == pEntry->siKind)
					return 1;
			}
			break;
		case COLLECTION_TYPE_SUMMON:
			for (SI32 i = 0; i < MAX_SUMMON_OWN; ++i)
			{
				if (pclChar->pclCI->clSummonInfo.clSummon[i].siKind == pEntry->siKind)
					return 1;
			}
			break;
		case COLLECTION_TYPE_HORSE:
			for (SI32 i = 0; i < MAX_HORSE_PER_PERSON; ++i)
			{
				cltHorse* pHorse = pclChar->pclCI->clHorseInfo.GetHorse(i);
				if (pHorse && pHorse->siHorseUnique > 0 && pHorse->siHorseUnique < MAX_HORSE_TYPE_INFO &&
					pclClient && pclClient->pclHorseManager &&
					pclClient->pclHorseManager->pclHorseTypeInfo[pHorse->siHorseUnique] &&
					pclClient->pclHorseManager->pclHorseTypeInfo[pHorse->siHorseUnique]->siKind == pEntry->siKind)
					return 1;
			}
			break;
		case COLLECTION_TYPE_SOULGUARD:
			if (pclChar->pclSoulGuard)
			{
				if (pclChar->pclSoulGuard->GetKind() == pEntry->siKind)
					return 1;
				for (SI32 i = 0; i < MAX_SOULGUARD_HOUSE_NUM; ++i)
				{
					if (pclChar->pclSoulGuard->m_clHouse.GetKindUniqueFromIndex(i) == pEntry->siKind)
						return 1;
				}
			}
			break;
		}
	}

	return 0;
}
