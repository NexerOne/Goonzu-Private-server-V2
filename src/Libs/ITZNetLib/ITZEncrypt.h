#ifndef _ITZENCRYPT_H
#define _ITZENCRYPT_H

#include "itzbase.h"

#define ITZ_ECDH_PUBKEY_SIZE         64
#define ITZ_NONCE_SIZE               32
#define ITZ_GCM_KEY_SIZE             32
#define ITZ_GCM_IV_PREFIX_SIZE       4
#define ITZ_GCM_TAG_SIZE             16
#define ITZ_CRYPTO_VERSION_LEGACY    0
#define ITZ_CRYPTO_VERSION_AES256GCM 1

class ITZEncrypt
{
public:
	ITZEncrypt();
	~ITZEncrypt();

	ITZEncrypt(const ITZEncrypt&) = delete;
	ITZEncrypt& operator=(const ITZEncrypt&) = delete;

public:
	void			Reset();
	void			SetKey( UI08 cKey1, UI08 cKey2 );
	UI08			GetKey1( void );
	UI08			GetKey2( void );

	BOOL			BeginEphemeralEcdh( UI08 outPubKey64[ITZ_ECDH_PUBKEY_SIZE], UI08 outNonce32[ITZ_NONCE_SIZE] );
	BOOL			CompleteEphemeralEcdh( const UI08 peerPubKey64[ITZ_ECDH_PUBKEY_SIZE],
							   const UI08 peerNonce32[ITZ_NONCE_SIZE],
							   BOOL isServer,
							   const char* contextTag,
							   ITZEncrypt* pPeerDirectionEncrypt );
	BOOL			SetAesGcmKey( const UI08 key32[ITZ_GCM_KEY_SIZE], const UI08 ivPrefix4[ITZ_GCM_IV_PREFIX_SIZE] );
	BOOL			IsAesGcmActive( void ) const;

	void	  		Encode( UI08 *pSrc, UI08 *pDest );
	BOOL			Decode( UI08 *pSrc, UI08 *pDest );

private:
	void			ResetAesGcmLocked();
	void			ResetEcdhLocked();

private:
	CRITICAL_SECTION m_cs;

	UI08			m_ucKey1;
	UI08			m_ucKey2;

	UI16			local_usSize;

	UI08			local_cProcessKey1;
	UI08			local_cProcessKey2;

	UI08			*local_pCur;
	UI08			*local_pEnd;

	BOOL			m_bAesGcmMode;
	void*			m_hAesKey;
	UI08			m_ivPrefix[ITZ_GCM_IV_PREFIX_SIZE];
	UI64			m_ullSeq;

	void*			m_hEcdhKey;
	UI08			m_ecdhLocalPub[ITZ_ECDH_PUBKEY_SIZE];
	UI08			m_ecdhLocalNonce[ITZ_NONCE_SIZE];
	BOOL			m_bHasLocalEcdh;
};

#endif
