#include "ITZEncrypt.h"
#include <bcrypt.h>
#include <cstring>

#pragma comment(lib, "bcrypt.lib")

namespace {

BOOL HmacSha256( const UI08* key, size_t keyLen, const UI08* data, size_t dataLen, UI08 outDigest[32] )
{
	BCRYPT_ALG_HANDLE hAlg = NULL;
	NTSTATUS st = BCryptOpenAlgorithmProvider(&hAlg, BCRYPT_SHA256_ALGORITHM, NULL, BCRYPT_ALG_HANDLE_HMAC_FLAG);
	if (st < 0 || !hAlg) return FALSE;

	BCRYPT_HASH_HANDLE hHash = NULL;
	st = BCryptCreateHash(
		hAlg,
		&hHash,
		NULL,
		0,
		const_cast<PUCHAR>(key),
		static_cast<ULONG>(keyLen),
		0);
	if (st >= 0 && hHash) {
		if (dataLen > 0) {
			st = BCryptHashData(hHash, const_cast<PUCHAR>(data), static_cast<ULONG>(dataLen), 0);
		}
		if (st >= 0) {
			st = BCryptFinishHash(hHash, outDigest, 32, 0);
		}
		BCryptDestroyHash(hHash);
	}
	BCryptCloseAlgorithmProvider(hAlg, 0);
	return (st >= 0) ? TRUE : FALSE;
}

BOOL HkdfSha256( const UI08* salt, size_t saltLen,
                 const UI08* ikm, size_t ikmLen,
                 const char* infoStr,
                 UI08* outBuf, size_t outLen )
{
	UI08 prk[32] = {};
	if (!HmacSha256(salt, saltLen, ikm, ikmLen, prk)) {
		SecureZeroMemory(prk, sizeof(prk));
		return FALSE;
	}

	size_t infoLen = infoStr ? std::strlen(infoStr) : 0;
	UI08 prev[32] = {};
	size_t prevLen = 0;
	size_t written = 0;
	UI08 counter = 1;

	UI08 msgBuf[256] = {};
	if (32 + infoLen + 1 > sizeof(msgBuf)) {
		SecureZeroMemory(prk, sizeof(prk));
		return FALSE;
	}

	BOOL ok = TRUE;
	while (written < outLen) {
		size_t msgLen = 0;
		if (prevLen > 0) {
			std::memcpy(msgBuf + msgLen, prev, prevLen);
			msgLen += prevLen;
		}
		if (infoLen > 0) {
			std::memcpy(msgBuf + msgLen, infoStr, infoLen);
			msgLen += infoLen;
		}
		msgBuf[msgLen++] = counter++;

		UI08 block[32] = {};
		if (!HmacSha256(prk, sizeof(prk), msgBuf, msgLen, block)) {
			SecureZeroMemory(block, sizeof(block));
			ok = FALSE;
			break;
		}

		size_t copyLen = outLen - written;
		if (copyLen > 32) copyLen = 32;
		std::memcpy(outBuf + written, block, copyLen);
		written += copyLen;
		std::memcpy(prev, block, 32);
		prevLen = 32;
		SecureZeroMemory(block, sizeof(block));
	}

	SecureZeroMemory(prk, sizeof(prk));
	SecureZeroMemory(prev, sizeof(prev));
	SecureZeroMemory(msgBuf, sizeof(msgBuf));
	return ok;
}

} // namespace

ITZEncrypt::ITZEncrypt()
	: m_ucKey1(0)
	, m_ucKey2(0)
	, local_usSize(0)
	, local_cProcessKey1(0)
	, local_cProcessKey2(0)
	, local_pCur(NULL)
	, local_pEnd(NULL)
	, m_bAesGcmMode(FALSE)
	, m_hAesKey(NULL)
	, m_ullSeq(0)
	, m_hEcdhKey(NULL)
	, m_bHasLocalEcdh(FALSE)
{
	InitializeCriticalSection(&m_cs);
	ZeroMemory(m_ivPrefix, sizeof(m_ivPrefix));
	ZeroMemory(m_ecdhLocalPub, sizeof(m_ecdhLocalPub));
	ZeroMemory(m_ecdhLocalNonce, sizeof(m_ecdhLocalNonce));
}

ITZEncrypt::~ITZEncrypt()
{
	Reset();
	DeleteCriticalSection(&m_cs);
}

void ITZEncrypt::ResetAesGcmLocked()
{
	if (m_hAesKey) {
		BCryptDestroyKey(reinterpret_cast<BCRYPT_KEY_HANDLE>(m_hAesKey));
		m_hAesKey = NULL;
	}
	SecureZeroMemory(m_ivPrefix, sizeof(m_ivPrefix));
	m_bAesGcmMode = FALSE;
	m_ullSeq = 0;
}

void ITZEncrypt::ResetEcdhLocked()
{
	if (m_hEcdhKey) {
		BCryptDestroyKey(reinterpret_cast<BCRYPT_KEY_HANDLE>(m_hEcdhKey));
		m_hEcdhKey = NULL;
	}
	SecureZeroMemory(m_ecdhLocalPub, sizeof(m_ecdhLocalPub));
	SecureZeroMemory(m_ecdhLocalNonce, sizeof(m_ecdhLocalNonce));
	m_bHasLocalEcdh = FALSE;
}

void ITZEncrypt::Reset()
{
	EnterCriticalSection(&m_cs);
	ResetAesGcmLocked();
	ResetEcdhLocked();
	m_ucKey1 = 0;
	m_ucKey2 = 0;
	LeaveCriticalSection(&m_cs);
}

void ITZEncrypt::SetKey( UI08 ucKey1, UI08 ucKey2 )
{
	EnterCriticalSection(&m_cs);
	ResetAesGcmLocked();
	m_ucKey1 = ucKey1;
	m_ucKey2 = ucKey2;
	LeaveCriticalSection(&m_cs);
}

UI08 ITZEncrypt::GetKey1( void )
{
	EnterCriticalSection(&m_cs);
	UI08 k = m_ucKey1;
	LeaveCriticalSection(&m_cs);
	return k;
}

UI08 ITZEncrypt::GetKey2( void )
{
	EnterCriticalSection(&m_cs);
	UI08 k = m_ucKey2;
	LeaveCriticalSection(&m_cs);
	return k;
}

BOOL ITZEncrypt::IsAesGcmActive( void ) const
{
	EnterCriticalSection(const_cast<CRITICAL_SECTION*>(&m_cs));
	BOOL active = m_bAesGcmMode;
	LeaveCriticalSection(const_cast<CRITICAL_SECTION*>(&m_cs));
	return active;
}

BOOL ITZEncrypt::SetAesGcmKey( const UI08 key32[ITZ_GCM_KEY_SIZE], const UI08 ivPrefix4[ITZ_GCM_IV_PREFIX_SIZE] )
{
	if (!key32 || !ivPrefix4) return FALSE;

	BCRYPT_ALG_HANDLE hAesAlg = NULL;
	NTSTATUS st = BCryptOpenAlgorithmProvider(&hAesAlg, BCRYPT_AES_ALGORITHM, NULL, 0);
	if (st < 0 || !hAesAlg) return FALSE;

	BCRYPT_KEY_HANDLE hNewKey = NULL;
	st = BCryptSetProperty(
		hAesAlg,
		BCRYPT_CHAINING_MODE,
		reinterpret_cast<PUCHAR>(const_cast<wchar_t*>(BCRYPT_CHAIN_MODE_GCM)),
		static_cast<ULONG>(sizeof(BCRYPT_CHAIN_MODE_GCM)),
		0);
	if (st >= 0) {
		st = BCryptGenerateSymmetricKey(
			hAesAlg,
			&hNewKey,
			NULL,
			0,
			const_cast<PUCHAR>(key32),
			ITZ_GCM_KEY_SIZE,
			0);
	}
	BCryptCloseAlgorithmProvider(hAesAlg, 0);

	if (st < 0 || !hNewKey) {
		if (hNewKey) BCryptDestroyKey(hNewKey);
		return FALSE;
	}

	EnterCriticalSection(&m_cs);
	ResetAesGcmLocked();
	m_hAesKey = reinterpret_cast<void*>(hNewKey);
	std::memcpy(m_ivPrefix, ivPrefix4, ITZ_GCM_IV_PREFIX_SIZE);
	m_ullSeq = 0;
	m_bAesGcmMode = TRUE;
	LeaveCriticalSection(&m_cs);
	return TRUE;
}

BOOL ITZEncrypt::BeginEphemeralEcdh( UI08 outPubKey64[ITZ_ECDH_PUBKEY_SIZE], UI08 outNonce32[ITZ_NONCE_SIZE] )
{
	if (!outPubKey64 || !outNonce32) return FALSE;

	BCRYPT_ALG_HANDLE hEcdhAlg = NULL;
	NTSTATUS st = BCryptOpenAlgorithmProvider(&hEcdhAlg, BCRYPT_ECDH_P256_ALGORITHM, NULL, 0);
	if (st < 0 || !hEcdhAlg) return FALSE;

	BCRYPT_KEY_HANDLE hKey = NULL;
	st = BCryptGenerateKeyPair(hEcdhAlg, &hKey, 256, 0);
	if (st >= 0 && hKey) {
		st = BCryptFinalizeKeyPair(hKey, 0);
	}

	UI08 blobBuf[sizeof(BCRYPT_ECCKEY_BLOB) + ITZ_ECDH_PUBKEY_SIZE] = {};
	ULONG cbBlob = 0;
	if (st >= 0 && hKey) {
		st = BCryptExportKey(hKey, NULL, BCRYPT_ECCPUBLIC_BLOB, blobBuf, sizeof(blobBuf), &cbBlob, 0);
	}
	BCryptCloseAlgorithmProvider(hEcdhAlg, 0);

	if (st < 0 || !hKey || cbBlob != sizeof(blobBuf)) {
		if (hKey) BCryptDestroyKey(hKey);
		SecureZeroMemory(blobBuf, sizeof(blobBuf));
		return FALSE;
	}

	const auto* hdr = reinterpret_cast<const BCRYPT_ECCKEY_BLOB*>(blobBuf);
	if (hdr->dwMagic != BCRYPT_ECDH_PUBLIC_P256_MAGIC || hdr->cbKey != 32) {
		BCryptDestroyKey(hKey);
		SecureZeroMemory(blobBuf, sizeof(blobBuf));
		return FALSE;
	}

	UI08 nonceBuf[ITZ_NONCE_SIZE] = {};
	if (BCryptGenRandom(NULL, nonceBuf, sizeof(nonceBuf), BCRYPT_USE_SYSTEM_PREFERRED_RNG) < 0) {
		BCryptDestroyKey(hKey);
		SecureZeroMemory(blobBuf, sizeof(blobBuf));
		return FALSE;
	}

	EnterCriticalSection(&m_cs);
	ResetEcdhLocked();
	m_hEcdhKey = reinterpret_cast<void*>(hKey);
	std::memcpy(m_ecdhLocalPub, blobBuf + sizeof(BCRYPT_ECCKEY_BLOB), ITZ_ECDH_PUBKEY_SIZE);
	std::memcpy(m_ecdhLocalNonce, nonceBuf, ITZ_NONCE_SIZE);
	m_bHasLocalEcdh = TRUE;
	std::memcpy(outPubKey64, m_ecdhLocalPub, ITZ_ECDH_PUBKEY_SIZE);
	std::memcpy(outNonce32, m_ecdhLocalNonce, ITZ_NONCE_SIZE);
	LeaveCriticalSection(&m_cs);

	SecureZeroMemory(blobBuf, sizeof(blobBuf));
	SecureZeroMemory(nonceBuf, sizeof(nonceBuf));
	return TRUE;
}

BOOL ITZEncrypt::CompleteEphemeralEcdh( const UI08 peerPubKey64[ITZ_ECDH_PUBKEY_SIZE],
                                        const UI08 peerNonce32[ITZ_NONCE_SIZE],
                                        BOOL isServer,
                                        const char* contextTag,
                                        ITZEncrypt* pPeerDirectionEncrypt )
{
	if (!peerPubKey64 || !peerNonce32 || !pPeerDirectionEncrypt) return FALSE;

	BCRYPT_KEY_HANDLE hLocalKey = NULL;
	UI08 localNonce[ITZ_NONCE_SIZE] = {};

	EnterCriticalSection(&m_cs);
	if (!m_bHasLocalEcdh || !m_hEcdhKey) {
		LeaveCriticalSection(&m_cs);
		return FALSE;
	}
	hLocalKey = reinterpret_cast<BCRYPT_KEY_HANDLE>(m_hEcdhKey);
	m_hEcdhKey = NULL;
	m_bHasLocalEcdh = FALSE;
	std::memcpy(localNonce, m_ecdhLocalNonce, ITZ_NONCE_SIZE);
	SecureZeroMemory(m_ecdhLocalPub, sizeof(m_ecdhLocalPub));
	SecureZeroMemory(m_ecdhLocalNonce, sizeof(m_ecdhLocalNonce));
	LeaveCriticalSection(&m_cs);

	UI08 peerBlob[sizeof(BCRYPT_ECCKEY_BLOB) + ITZ_ECDH_PUBKEY_SIZE] = {};
	auto* hdr = reinterpret_cast<BCRYPT_ECCKEY_BLOB*>(peerBlob);
	hdr->dwMagic = BCRYPT_ECDH_PUBLIC_P256_MAGIC;
	hdr->cbKey = 32;
	std::memcpy(peerBlob + sizeof(BCRYPT_ECCKEY_BLOB), peerPubKey64, ITZ_ECDH_PUBKEY_SIZE);

	BCRYPT_ALG_HANDLE hEcdhAlg = NULL;
	BCRYPT_KEY_HANDLE hPeerKey = NULL;
	BCRYPT_SECRET_HANDLE hSecret = NULL;
	UI08 rawSecret[64] = {};
	ULONG cbSecret = 0;

	NTSTATUS st = BCryptOpenAlgorithmProvider(&hEcdhAlg, BCRYPT_ECDH_P256_ALGORITHM, NULL, 0);
	if (st >= 0 && hEcdhAlg) {
		st = BCryptImportKeyPair(hEcdhAlg, NULL, BCRYPT_ECCPUBLIC_BLOB, &hPeerKey, peerBlob, sizeof(peerBlob), 0);
	}
	if (st >= 0 && hPeerKey) {
		st = BCryptSecretAgreement(hLocalKey, hPeerKey, &hSecret, 0);
	}
	if (st >= 0 && hSecret) {
		st = BCryptDeriveKey(hSecret, BCRYPT_KDF_RAW_SECRET, NULL, rawSecret, sizeof(rawSecret), &cbSecret, 0);
	}

	if (hSecret) BCryptDestroySecret(hSecret);
	if (hPeerKey) BCryptDestroyKey(hPeerKey);
	if (hEcdhAlg) BCryptCloseAlgorithmProvider(hEcdhAlg, 0);
	BCryptDestroyKey(hLocalKey);
	SecureZeroMemory(peerBlob, sizeof(peerBlob));

	if (st < 0 || cbSecret == 0 || cbSecret > sizeof(rawSecret)) {
		SecureZeroMemory(rawSecret, sizeof(rawSecret));
		SecureZeroMemory(localNonce, sizeof(localNonce));
		return FALSE;
	}

	UI08 salt[ITZ_NONCE_SIZE * 2] = {};
	if (isServer) {
		std::memcpy(salt, localNonce, ITZ_NONCE_SIZE);
		std::memcpy(salt + ITZ_NONCE_SIZE, peerNonce32, ITZ_NONCE_SIZE);
	} else {
		std::memcpy(salt, peerNonce32, ITZ_NONCE_SIZE);
		std::memcpy(salt + ITZ_NONCE_SIZE, localNonce, ITZ_NONCE_SIZE);
	}

	const char* tag = (contextTag && contextTag[0]) ? contextTag : "luminary-v1";
	char infoC2S[96] = {};
	char infoS2C[96] = {};
	_snprintf_s(infoC2S, sizeof(infoC2S), _TRUNCATE, "%s|c2s", tag);
	_snprintf_s(infoS2C, sizeof(infoS2C), _TRUNCATE, "%s|s2c", tag);

	UI08 c2sMat[ITZ_GCM_KEY_SIZE + ITZ_GCM_IV_PREFIX_SIZE] = {};
	UI08 s2cMat[ITZ_GCM_KEY_SIZE + ITZ_GCM_IV_PREFIX_SIZE] = {};

	BOOL derived = HkdfSha256(salt, sizeof(salt), rawSecret, cbSecret, infoC2S, c2sMat, sizeof(c2sMat))
		&& HkdfSha256(salt, sizeof(salt), rawSecret, cbSecret, infoS2C, s2cMat, sizeof(s2cMat));

	SecureZeroMemory(rawSecret, sizeof(rawSecret));
	SecureZeroMemory(localNonce, sizeof(localNonce));
	SecureZeroMemory(salt, sizeof(salt));

	BOOL installed = FALSE;
	if (derived) {
		installed = SetAesGcmKey(c2sMat, c2sMat + ITZ_GCM_KEY_SIZE)
			&& pPeerDirectionEncrypt->SetAesGcmKey(s2cMat, s2cMat + ITZ_GCM_KEY_SIZE);
	}

	SecureZeroMemory(c2sMat, sizeof(c2sMat));
	SecureZeroMemory(s2cMat, sizeof(s2cMat));
	return installed;
}

void ITZEncrypt::Encode( IN UI08 *pSrc, OUT UI08 *pDest )
{
	EnterCriticalSection(&m_cs);

	if (m_bAesGcmMode && m_hAesKey) {
		UI16 plainSize = *(UI16 *)pSrc;
		if (plainSize < 3 || static_cast<UI32>(plainSize) + ITZ_GCM_TAG_SIZE > PACKET_MAX_SIZE) {
			*(UI16 *)pDest = 0;
			LeaveCriticalSection(&m_cs);
			return;
		}
		UI16 encSize = static_cast<UI16>(plainSize + ITZ_GCM_TAG_SIZE);
		*(UI16 *)pDest = encSize;

		UI08 nonce[12] = {};
		std::memcpy(nonce, m_ivPrefix, ITZ_GCM_IV_PREFIX_SIZE);
		UI64 seq = m_ullSeq;
		std::memcpy(nonce + 4, &seq, sizeof(seq));

		UI08 tag[ITZ_GCM_TAG_SIZE] = {};
		BCRYPT_AUTHENTICATED_CIPHER_MODE_INFO authInfo;
		BCRYPT_INIT_AUTH_MODE_INFO(authInfo);
		authInfo.pbNonce = nonce;
		authInfo.cbNonce = sizeof(nonce);
		authInfo.pbAuthData = pDest;
		authInfo.cbAuthData = sizeof(UI16);
		authInfo.pbTag = tag;
		authInfo.cbTag = sizeof(tag);

		ULONG cbResult = 0;
		ULONG bodyLen = static_cast<ULONG>(plainSize - sizeof(UI16));
		NTSTATUS st = BCryptEncrypt(
			reinterpret_cast<BCRYPT_KEY_HANDLE>(m_hAesKey),
			pSrc + sizeof(UI16),
			bodyLen,
			&authInfo,
			NULL,
			0,
			pDest + sizeof(UI16),
			bodyLen,
			&cbResult,
			0);

		if (st < 0 || cbResult != bodyLen) {
			*(UI16 *)pDest = 0;
		} else {
			std::memcpy(pDest + plainSize, tag, ITZ_GCM_TAG_SIZE);
			++m_ullSeq;
		}
		LeaveCriticalSection(&m_cs);
		return;
	}

	m_ucKey1++; 
	m_ucKey2++;

	local_usSize = *(UI16 *)pSrc;

	if( local_usSize <= 3 ) {

		memcpy( pDest, pSrc, local_usSize );
		LeaveCriticalSection(&m_cs);
		return;
	}

	pDest[ 2 ] = pSrc[ local_usSize - 1 ] + m_ucKey1;

	local_cProcessKey1 = m_ucKey1;
	local_cProcessKey2 = m_ucKey2;

	local_pEnd = (UI08*)( pSrc + local_usSize );

	*(UI16 *)pDest = local_usSize;

	pDest += 2;

	for( pSrc += 3;	pSrc < local_pEnd; ++pSrc ) {

		++pDest;
 
		local_cProcessKey1 = local_cProcessKey1 ^ *pSrc;

		*pDest = local_cProcessKey1 + local_cProcessKey2;

		local_cProcessKey2 = local_cProcessKey2 + *pSrc;

	}

	LeaveCriticalSection(&m_cs);
}

BOOL ITZEncrypt::Decode( IN UI08 *pSrc, OUT UI08 *pDest )
{
	EnterCriticalSection(&m_cs);

	if (m_bAesGcmMode && m_hAesKey) {
		UI16 encSize = *(UI16 *)pSrc;
		if (encSize < 3 + ITZ_GCM_TAG_SIZE || encSize > PACKET_MAX_SIZE) {
			LeaveCriticalSection(&m_cs);
			return FALSE;
		}
		UI16 plainSize = static_cast<UI16>(encSize - ITZ_GCM_TAG_SIZE);
		*(UI16 *)pDest = plainSize;

		UI08 nonce[12] = {};
		std::memcpy(nonce, m_ivPrefix, ITZ_GCM_IV_PREFIX_SIZE);
		UI64 seq = m_ullSeq;
		std::memcpy(nonce + 4, &seq, sizeof(seq));

		UI08 tag[ITZ_GCM_TAG_SIZE] = {};
		std::memcpy(tag, pSrc + plainSize, ITZ_GCM_TAG_SIZE);

		BCRYPT_AUTHENTICATED_CIPHER_MODE_INFO authInfo;
		BCRYPT_INIT_AUTH_MODE_INFO(authInfo);
		authInfo.pbNonce = nonce;
		authInfo.cbNonce = sizeof(nonce);
		authInfo.pbAuthData = pSrc;
		authInfo.cbAuthData = sizeof(UI16);
		authInfo.pbTag = tag;
		authInfo.cbTag = sizeof(tag);

		ULONG cbResult = 0;
		ULONG bodyLen = static_cast<ULONG>(plainSize - sizeof(UI16));
		NTSTATUS st = BCryptDecrypt(
			reinterpret_cast<BCRYPT_KEY_HANDLE>(m_hAesKey),
			pSrc + sizeof(UI16),
			bodyLen,
			&authInfo,
			NULL,
			0,
			pDest + sizeof(UI16),
			bodyLen,
			&cbResult,
			0);

		BOOL ok = (st >= 0 && cbResult == bodyLen) ? TRUE : FALSE;
		if (ok) {
			++m_ullSeq;
		}
		LeaveCriticalSection(&m_cs);
		return ok;
	}

	m_ucKey1++;
	m_ucKey2++;

	local_usSize = *(UI16 *)pSrc;

	if( local_usSize > PACKET_MAX_SIZE ) {
		LeaveCriticalSection(&m_cs);
		return FALSE;
	}

	if( local_usSize <= 3 ) {

		memcpy( pDest, pSrc, local_usSize );
		LeaveCriticalSection(&m_cs);
		return TRUE;
	}

	pSrc[ 2 ] = pSrc[ 2 ] - m_ucKey1;

	local_cProcessKey1 = m_ucKey1;
	local_cProcessKey2 = m_ucKey2;

	local_pEnd = (UI08 *)( pSrc + local_usSize );

	local_pCur = pSrc;

	*(UI16 *)pDest = local_usSize;
	
	pDest += 2;

	for( pSrc += 3; pSrc < local_pEnd; ++pSrc ) {

		++pDest;

		*pDest = *pSrc - local_cProcessKey2;

		*pDest = *pDest ^ local_cProcessKey1;

		local_cProcessKey1 = local_cProcessKey1 ^ *pDest;

		local_cProcessKey2 = local_cProcessKey2 + *pDest;
	}

	BOOL ok = ( local_pCur[ 2 ] == *pDest ) ? TRUE : FALSE;
	LeaveCriticalSection(&m_cs);
	return ok;
}
