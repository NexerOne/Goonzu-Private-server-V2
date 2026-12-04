#include "Browser.h"

#include "../Client/Client.h"
extern cltCommonLogic* pclClient;
HRESULT STDMETHODCALLTYPE CBrowser::Invoke
		(
		DWebBrowserEvents2 * This,
		/* [in] */ DISPID dispIdMember,
		/* [in] */ REFIID riid,
		/* [in] */ LCID lcid,
		/* [in] */ WORD wFlags,
		/* [out][in] */ DISPPARAMS *pDispParams,
		/* [out] */ VARIANT *pVarResult,
		/* [out] */ EXCEPINFO *pExcepInfo,
		/* [out] */ UINT *puArgErr
		)
{
	MessageBox( NULL, TEXT("et"), TEXT("SEt"), MB_OK );
	return NULL;
}
