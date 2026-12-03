#ifndef _MINISTERBASE_H_
#define _MINISTERBASE_H_


struct sPacketHeader;
class cltMsg;

class CMinisterBase
{
public:

	// 육조의 이름 , 자기소개
	TCHAR			m_szAccountID[MAX_PLAYER_NAME];		// 계정
	TCHAR			m_szPersonName[MAX_PLAYER_NAME];	// PERSON NAME
	TCHAR			m_szGreeting[256];					// 인사말 

	CMinisterBase();
	virtual ~CMinisterBase() {};

	void			Set(CMinisterBase *pMinister);

	virtual	void 	InitializeDB() {};
	virtual	void 	DoMsg_DBMsgResponse_GetMinisterInfo(sPacketHeader* pPacket) {};

	virtual	void 	DoMsg_GameMsgRequest_GetMinisterInfo(SI32 siID) {};

	virtual	void 	DoMsg_GameMsgRequest_SetMinisterInfo(cltMsg* pclMsg, SI32 siID) {} ;

	virtual	void 	DoMsg_DBMsgResponse_SetMinisterInfo(sPacketHeader* pPacket) {};
						

};

#ifdef _WIN64
// Win32 CMinisterBase has a 4-byte vtable pointer followed by 296 bytes of char fields (300 bytes total).
// On x64, CMinisterBase has an 8-byte vtable pointer; wire messages use this 300-byte POD layout to stay Win32-compatible.
struct sMinisterBaseWire
{
	UI32			m_uiLegacyVptr;
	TCHAR			m_szAccountID[MAX_PLAYER_NAME];
	TCHAR			m_szPersonName[MAX_PLAYER_NAME];
	TCHAR			m_szGreeting[256];

	sMinisterBaseWire() : m_uiLegacyVptr(0)
	{
		ZeroMemory(m_szAccountID, sizeof(m_szAccountID));
		ZeroMemory(m_szPersonName, sizeof(m_szPersonName));
		ZeroMemory(m_szGreeting, sizeof(m_szGreeting));
	}

	void Set(CMinisterBase* pMinister)
	{
		m_uiLegacyVptr = 0;
		if (!pMinister) return;
		memcpy(m_szAccountID, pMinister->m_szAccountID, sizeof(m_szAccountID));
		memcpy(m_szPersonName, pMinister->m_szPersonName, sizeof(m_szPersonName));
		memcpy(m_szGreeting, pMinister->m_szGreeting, sizeof(m_szGreeting));
	}

	void CopyTo(CMinisterBase* pOut) const
	{
		if (!pOut) return;
		memcpy(pOut->m_szAccountID, m_szAccountID, sizeof(m_szAccountID));
		memcpy(pOut->m_szPersonName, m_szPersonName, sizeof(m_szPersonName));
		memcpy(pOut->m_szGreeting, m_szGreeting, sizeof(m_szGreeting));
	}
};
static_assert(sizeof(sMinisterBaseWire) == 300, "sMinisterBaseWire must match Win32 CMinisterBase (300B)");
typedef sMinisterBaseWire CMinisterBaseWire;
inline CMinisterBase* ResolveMinisterBasePtr(sMinisterBaseWire* p, CMinisterBase& scratch)
{
	if (!p) return NULL;
	p->CopyTo(&scratch);
	return &scratch;
}
#else
typedef CMinisterBase CMinisterBaseWire;
inline CMinisterBase* ResolveMinisterBasePtr(CMinisterBase* p, CMinisterBase&)
{
	return p;
}
#endif

#endif