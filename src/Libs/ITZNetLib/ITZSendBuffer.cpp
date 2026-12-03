#include "ITZSendBuffer.h"
#include "ITZEncrypt.h"
#include "ITZSession.h"

ITZSendBuffer::ITZSendBuffer()
{

	m_pSendBuf = NULL;
	m_pEncBuf = NULL;
	m_bEncrypt = false;

	m_siBufSize = 0;

	InitializeCriticalSection( &m_cs );

}

ITZSendBuffer::~ITZSendBuffer()
{

	if( m_pSendBuf ) delete [] m_pSendBuf;
	if( m_pEncBuf ) { delete [] m_pEncBuf; m_pEncBuf = NULL; }
	m_pSendBuf = NULL;

	DeleteCriticalSection( &m_cs );
}


void ITZSendBuffer::ClearBuffer()
{

	EnterCriticalSection( &m_cs );	

	m_siBeginPos = 0;	
	m_siEndPos = 0;		
	m_siDataLen = 0;	

	m_bComplete = TRUE;

	LeaveCriticalSection( &m_cs );

}

void ITZSendBuffer::CreateSendBuffer( ITZSession* pSession, SI32 size, SI32 headerType, bool bEncrypt )
{

	EnterCriticalSection( &m_cs );

	if( m_pSendBuf ) delete [] m_pSendBuf;

	m_pSendBuf = new BYTE[ size ];

	m_siBufSize = size;
	
	m_siBeginPos = 0;
	m_siEndPos = 0;
	m_siDataLen = 0;

	m_bComplete = TRUE;

	m_headerType = headerType;

	m_pSession = pSession;
	m_bEncrypt = bEncrypt;
	if( m_bEncrypt && m_pEncBuf == NULL ) {
		m_pEncBuf = new BYTE[ 100000 ];
	}
	
	LeaveCriticalSection( &m_cs );

}

BOOL ITZSendBuffer::GetSendParam( BYTE **pSendPtr, SI32 *psiDataLen )
{
	EnterCriticalSection( &m_cs );

	if( m_bComplete == FALSE || m_siDataLen == 0 ) {

		*psiDataLen = 0;

		LeaveCriticalSection( &m_cs );

		return FALSE;
	}

	*pSendPtr = m_pSendBuf + m_siBeginPos;

	if( m_siBeginPos < m_siEndPos ){
	
		*psiDataLen = m_siDataLen;
	
	} else {

		*psiDataLen = m_siBufSize - m_siBeginPos;
	}

	m_bComplete = FALSE;

	LeaveCriticalSection( &m_cs );

	return TRUE;
}

void ITZSendBuffer::Completion( SI32 siSentBytes )
{

	EnterCriticalSection( &m_cs );		

	m_siBeginPos += siSentBytes;
	m_siDataLen -= siSentBytes;

	if( m_siBeginPos == m_siBufSize ) m_siBeginPos = 0;

	m_bComplete = TRUE;


	LeaveCriticalSection( &m_cs );
}


BOOL ITZSendBuffer::Write( BYTE *pPacket )
{

	if( pPacket == NULL || m_pSendBuf == NULL ) return FALSE;

	EnterCriticalSection( &m_cs );

	if( m_bEncrypt )
	{
		SI32 rawLen = (SI32)( *(UI16 *)pPacket );
		if( rawLen <= 0 || rawLen >= 99990 || m_pEncBuf == NULL ) {
			LeaveCriticalSection( &m_cs );
			return FALSE;
		}
		m_pSession->GetEncrypt2()->Encode( pPacket, m_pEncBuf );
		pPacket = m_pEncBuf;
	}

	local_siLenA = (SI32)( *(UI16 *)pPacket );
	if( m_headerType == 1 ) {
		local_siLenA = ntohs( local_siLenA ) + 8;
	}

	if( local_siLenA <= 0 || local_siLenA > m_siBufSize - m_siDataLen ) {

		LeaveCriticalSection( &m_cs );
		
		return FALSE;	
	}

	if( m_siEndPos + local_siLenA > m_siBufSize ) {
		// 나눠서 복사 해야하면,
		
		local_siLenB = m_siBufSize - m_siEndPos;
		local_siLenC = local_siLenA - local_siLenB;

		memcpy( m_pSendBuf + m_siEndPos, pPacket, local_siLenB );

		pPacket += local_siLenB;

		memcpy( m_pSendBuf, pPacket, local_siLenC );

		m_siEndPos = local_siLenC;

	} else {
		// 한번에 복사 가능하면,

		memcpy( m_pSendBuf + m_siEndPos, pPacket, local_siLenA );

		m_siEndPos += local_siLenA;

		if( m_siEndPos == m_siBufSize ) m_siEndPos = 0;
	}

	m_siDataLen += local_siLenA;
	
	LeaveCriticalSection( &m_cs );

	return TRUE;
}

