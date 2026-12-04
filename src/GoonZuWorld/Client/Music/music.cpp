//---------------------------------
// 2003/7/30 김태곤
//---------------------------------
#include "..\Client.h"

#include "Music.h"
#include "..\..\Common\Message\Message.h"
#include "NDataLoader.h"

extern cltCommonLogic* pclClient;

//------------------------------------------------
// cltEffectFile
//------------------------------------------------
void cltEffectFile::Set(TCHAR* name)
{
	StringCchPrintf(szFileName, MAX_SOUND_EFFECT_FILE_NAME_LENGTH, TEXT("eft\\%s"), name );
}

//------------------------------------------------
// _EffectBuffer
//------------------------------------------------
void _EffectBuffer::Set(SHORT effect, SHORT x, SHORT y)
{
	Effect = effect;
	X = x;
	Y = y;
}



//------------------------------------------------
// _EffectData
//------------------------------------------------

/*cyj
void _EffectData::Set(TCHAR* szname1, TCHAR* szname2, TCHAR* szname3, TCHAR* szname4, TCHAR* szname5)
{
	Init();
	
	if( szname1 )
	{
		clEffectFile[0].Set(szname1);
		EffectNumber++;
	}
	if( szname2 )
	{
		clEffectFile[1].Set(szname2);
		EffectNumber++;
	}
	if( szname3 )
	{
		clEffectFile[2].Set(szname3);
		EffectNumber++;
	}
	if( szname4 )
	{
		clEffectFile[3].Set(szname4);
		EffectNumber++;
	}
	if( szname5 )
	{
		clEffectFile[4].Set(szname4);
		EffectNumber++;
	}


#ifdef _DEBUG
	// 실제로 그 파일이 있는지 확인한다. 
	for(SI32 i = 0; i < EffectNumber ;i++)
	{
		FILE* fp;

		TCHAR buffer[256];
		sprintf(buffer, TEXT("%s.wav"), clEffectFile[i].szFileName);
		fp = _tfopen(buffer, TEXT("rb"));
		if(fp == NULL)
		{
			MsgBox(TEXT("NoEffectFileName"), clEffectFile[i].szFileName);
		}
		else fclose(fp);
	}
#endif
}
*/

void _EffectData::Set(TCHAR* szname)
{
	Init();

	if( szname )
	{
		//cyj SOUNDINFO.TXT에서 값이 NULL이면 셋팅 안함
		if (_tcscmp(szname, TEXT("NULL")) == 0)
			return;

		if (EffectNumber < MAX_SOUND_EFFECT_FILE_NAME_PER_SOUND)
		{
			clEffectFile[EffectNumber].Set(szname);
			EffectNumber++;
		}
		else
		{
			MsgBox(TEXT("EffectNumber over"), TEXT("Error"));
		}

		
	}

#ifdef _DEBUG
	// 실제로 그 파일이 있는지 확인한다. 
	for(SI32 i = 0; i < EffectNumber ;i++)
	{
		FILE* fp;

		TCHAR buffer[256];
		StringCchPrintf(buffer, 256, TEXT("%s.wav"), clEffectFile[i].szFileName);
		fp = _tfopen(buffer, TEXT("rb"));
		if(fp == NULL)
		{
			MsgBox(TEXT("NoEffectFileName"), clEffectFile[i].szFileName);
		}
		else fclose(fp);
	}
#endif
}

void _EffectData::Free()
{
	SHORT i;

	// 모든 효과음을 다 해제한다. 
	for(i=0;i<EffectNumber;i++)
	{
		clEffectFile[i].Init();
	}

}


// bgamemode :게임안인지 밖인지...
TCHAR* _EffectData::Play(SI32 x, SI32 y, cltMapClient* pclMap, bool bgamemode)	
{
	// by LEEKH 2007.08.17 - bgamemode == true 인 경우에만 pclMap포인터를 체크하는 것으로 변경
	//if( NULL == pclMap )
	//	return NULL;

	SHORT	index;
	SI32	listenerX, listenerY;

	// 준비된 효과음이 있다면, 
	if( EffectNumber == 0 ) return 0;
	index = rand() % EffectNumber;

	if( bgamemode == true)
	{
		// by LEEKH 2007.08.17 - bgamemode == true 인 경우에만 pclMap포인터를 체크하는 것으로 변경
		if( NULL == pclMap )		return NULL;

		listenerX = pclMap->VirtualMapX,	listenerY = pclMap->VirtualMapY;
		// (x, y) 가 (0, 0)일 때는 3D사운드가 아니다.
		if( x < 0 || x >= pclMap->MH.MapXsize)			x = 0;
		if( y < 0 || y >= pclMap->MH.MapYsize)			y = 0;
	}
	else
	{
		listenerX = 0,	listenerY = 0;
	}

	if( x==0 && y==0 )	x = listenerX, y = listenerY;

	return clEffectFile[index].szFileName;
}



//------------------------------------------------------------
// cltMusic
//------------------------------------------------------------
cltMusic::cltMusic(cltClient* pclgame)
{

	pclGame = pclgame;

	EffectBufferIndex	= 0;

	pclSoundManager = new CSoundMgr(); 

	pclSoundManager->Create( pclgame->GetHwnd() );

	InitEffectFile();
}

cltMusic::~cltMusic()
{


	FreeEffect();

	if( pclSoundManager )
	{
		delete pclSoundManager;
		pclSoundManager = NULL;
	}

}


void cltMusic::InitEffectFile()
{
	SI32 totaleffect = pclClient->GetUniqueFromHash(TEXT("TOTAL_SOUND_EFFECT_TYPE_NUMBER")) ;
	SI32 maxeffect = MAX_SOUND_EFFECT_TYPE_NUMBER ;

	if ( totaleffect > maxeffect )
	{
		MsgBox(TEXT("EffectTypeBufferOver"), TEXT("TotalEffectTypeBuffer:%d"),pclClient->GetUniqueFromHash(TEXT("TOTAL_SOUND_EFFECT_TYPE_NUMBER")) );
	}

	NDataLoader	dataloader;
	BOOL bLoadFile=FALSE;

	//KHY - 0810 - 텍스트 리소스 암호화.
	if( pclClient->IsWhereServiceArea( ConstSwitch_TextEncryption ) )
	{
		bLoadFile = dataloader.LoadDataFromCryptFile(  TEXT("Data/SoundInfo.txt") );
	}
	else
	{
		bLoadFile = dataloader.LoadDataFromFile(  TEXT("Data/SoundInfo.txt") );
	}
	
	if (!bLoadFile)
	{
		MsgBox(TEXT("Not LoadFromFile SoundInfo"),TEXT("Error"));
	}

	TCHAR type[128] = TEXT("");
	TCHAR path[128] = TEXT("");

	NDataTypeInfo pDataTypeInfo[] =
	{
			NDATA_MBSTRING,	type, 128,		
			NDATA_MBSTRING,	path, 128,
			0,0,0
	};

	dataloader.RegDataType( pDataTypeInfo );

	while( !dataloader.IsEndOfData() ) {

		SI32 index;

		if( dataloader.ReadData() ) {

			if ( type[ 0 ] != NULL)
			{
				if (pclClient->pclHashTableString->Find(type, index))
				{
					if ( index >= 0 && index < MAX_SOUND_EFFECT_TYPE_NUMBER )
						ED[index].Set(path);
				}
				else
				{
					TCHAR buffer[ 128 ];
					StringCchPrintf( buffer, 128, TEXT("Not Found SoundInfo in HashTable : %s"), type );
					MsgBox( buffer, TEXT("Error"));
				}
			}
		}
	}
}

void cltMusic::FreeEffect()
{
	SHORT i;
	
	for(i=0;i<MAX_SOUND_EFFECT_TYPE_NUMBER;i++)
	{
		ED[i].Free();
	}
}

BOOL cltMusic::PushEffect(SHORT effect, SHORT x, SHORT y)
{
	if( effect < 0 || effect >= MAX_SOUND_EFFECT_TYPE_NUMBER ) return FALSE;
	if( EffectBufferIndex >= MAX_SOUND_EFFECT_BUFFER_NUMBER )		return FALSE;

	EffectBuffer[EffectBufferIndex++].Set(effect, x, y);
	return TRUE;
}

// 버퍼에 저장된 소리를 하나 꺼내서 연주한다. 
void cltMusic::PopEffect(cltMapClient* pclMap)
{
	SHORT	i;

	if( EffectBufferIndex <= 0 )	
		return;

	// 버퍼에 저장된 것을 꺼낸다. 
	SHORT effect = EffectBuffer[0].Effect;
	SHORT x = EffectBuffer[0].X;
	SHORT y = EffectBuffer[0].Y;

	for( i=1; i<EffectBufferIndex; i++ )
	{
		EffectBuffer[i-1] = EffectBuffer[i];
	}
	EffectBufferIndex--;


	int sx = 0, sy = 0;
	if( pclGame->GetGameStatus() == GS_GAME )
	{
		// 화면 중심과 주어진 좌표와의 상대적 거리를 구한다. 
		if(x == 0 && y == 0)
		{
			sx = 0;
			sy = 0;
		}
		else
		{
			sx=(x-pclMap->VirtualMapX);
			sy=(y-pclMap->VirtualMapY);
		}

		// 위치가 주어진 소리인데 거리가 멀면 소리내지 않는다. 
		if( x && y && (TABS(sx) > 17 || TABS(sy) > 17) )	return;
	}

	bool bgamemode;
	if( pclGame->GetGameStatus() == GS_GAME )
	{
		bgamemode = true;
	}
	else
	{
		bgamemode = false;
	}

/*	TCHAR buffer[256];
	sprintf(buffer, TEXT("%d %d"), sx, sy);
	pclClient->pclMessage->SetMsg(buffer);
*/

	if( effect < 0 || effect >= MAX_SOUND_EFFECT_TYPE_NUMBER ) return;

	TCHAR* pname = ED[effect].Play(x, y, pclMap, bgamemode);


	if(pname)
	{
		TCHAR  buffer[256];
		bool SoundKind = FALSE;
		float fpos = sx * 1.0f;

		StringCchPrintf(buffer, 256, TEXT("%s.wav"), pname);

		

		// SoundInfo_Unique파일 참조할것. 주인공 타격음일때만 
		if(effect >=1 && effect <= 4)
		{
			SoundKind = TRUE;
		}

		if(pclSoundManager)
		{
			if(SoundKind)
			{
				pclSoundManager->PlayFile(buffer,false,true,fpos,1.0f,true);
			}
			else
			{		
				pclSoundManager->PlayFile(buffer,false,false,fpos);
			}
		}

		//if ( sx < 0 )
		//{
		//	pclSoundManager->PlayFile( 
		//		buffer,
		//		false,/*사운드 루프*/
		//		false,/*기존 사운드 출력중이면 그냥 둠*/
		//		(float)( TSQRT( sx*sx + sy *sy ) * -0.25f )
		//		);
		//}
		//else
		//{
		//	pclSoundManager->PlayFile(
		//		buffer, 
		//		false,/*사운드 루프*/
		//		false,/*기존 사운드 출력중이면 그냥 둠*/
		//		(float)(TSQRT( sx*sx + sy *sy ) * 0.25f )
		//		);
		//}
	}
}

