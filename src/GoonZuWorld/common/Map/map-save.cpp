#include "map.h"
#include "CommonHeader.h"
#include "..\Client\Client.h"

extern cltCommonLogic* pclClient;

// 화일이름을 갖고 지도의 정보를 얻어온다. 
BOOL GetMapInfo(TCHAR* filename, cltMapHeader* header)
{
	FILE* fp;
	int numread;

	fp=_tfopen(filename, TEXT("rb"));
	if(fp==NULL)
	{
		return FALSE;
	}

	numread = (int)fread(header, sizeof(cltMapHeader), 1, fp);

	fclose(fp);

	// A short or missing header used to be reported as success, and the
	// caller then sized every map buffer from uninitialised dimensions.
	if( numread != 1 )	return FALSE;

	if( header->MapXsize < MIN_MAP_SIZE || header->MapXsize > MAX_MAP_SIZE ||
		header->MapYsize < MIN_MAP_SIZE || header->MapYsize > MAX_MAP_SIZE )
		return FALSE;

	return TRUE;

}


// 지도를 저장한다. 
BOOL cltMapCommon::Save(TCHAR* filename)
{

	FILE* fp;
	// 버전도 기록한다. 
	MH.Version = 2;

	fp=_tfopen(filename, TEXT("wb"));

	if(fp==NULL)
	{

		return FALSE;
	}

	fwrite(&MH, sizeof(cltMapHeader), 1, fp);

	WriteIDMap(fp);
	WriteCollMap(fp);

	pclLayer[0]->Write(fp);
	pclLayer[1]->Write(fp);

	WriteFieldObjectMap(fp);
	WriteFieldObjectMapPara(fp);

	pclMapGeoInfo->Write(fp);

	fclose(fp);


	return TRUE;
}                     

BOOL cltMapCommon::WriteIDMap(FILE* fp)
{
	if( pIDMap == NULL )	return FALSE;
	fwrite(pIDMap, sizeof(short), MH.MapXsize * MH.MapYsize, fp);
	return TRUE;
}

BOOL cltMapCommon::ReadIDMap(FILE*fp)
{

	// Cell count is widened to size_t: MapXsize/MapYsize are SHORT, so an
	// int product could overflow and under-read the buffer.
	return fread(pIDMap, sizeof(short), (size_t)MH.MapXsize * (size_t)MH.MapYsize, fp)
		== (size_t)MH.MapXsize * (size_t)MH.MapYsize;
}

BOOL cltMapCommon::WriteCollMap(FILE* fp)
{
	if( pCollMap == NULL )	return FALSE;

	fwrite(pCollMap, sizeof(short),	MH.MapXsize * MH.MapYsize, fp);
	return TRUE;
}

BOOL cltMapCommon::ReadCollMap(FILE*fp)
{
	return fread(pCollMap, sizeof(short), (size_t)MH.MapXsize * (size_t)MH.MapYsize, fp)
		== (size_t)MH.MapXsize * (size_t)MH.MapYsize;
}

BOOL cltMapCommon::WriteFieldObjectMap(FILE* fp)
{
	if( pFieldObjectMap == NULL )	return FALSE;

	fwrite(pFieldObjectMap, sizeof(DWORD), MH.MapXsize * MH.MapYsize, fp);
	return TRUE;
}

BOOL cltMapCommon::ReadFieldObjectMap(FILE *fp)
{
	return fread(pFieldObjectMap, sizeof(DWORD), (size_t)MH.MapXsize * (size_t)MH.MapYsize, fp)
		== (size_t)MH.MapXsize * (size_t)MH.MapYsize;
}


BOOL cltMapCommon::WriteFieldObjectMapPara(FILE* fp)
{
	if( pFieldObjectMapPara == NULL )	return FALSE;

	fwrite(pFieldObjectMapPara, sizeof(DWORD), MH.MapXsize * MH.MapYsize, fp);
	return TRUE;
}

BOOL cltMapCommon::ReadFieldObjectMapPara(FILE *fp)
{
	return fread(pFieldObjectMapPara, sizeof(DWORD), (size_t)MH.MapXsize * (size_t)MH.MapYsize, fp)
		== (size_t)MH.MapXsize * (size_t)MH.MapYsize;
}




