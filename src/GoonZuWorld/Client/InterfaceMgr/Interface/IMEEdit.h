#ifndef _IMEEDIT_H_
#define _IMEEDIT_H_

#include "Edit.h"

enum { INDICATOR_NON_IME, INDICATOR_CHS, INDICATOR_CHT, INDICATOR_KOREAN, INDICATOR_JAPANESE };
enum IMESTATE { IMEUI_STATE_OFF, IMEUI_STATE_ON, IMEUI_STATE_ENGLISH };

class CIMEEdit : public CEdit
{
public:
	CIMEEdit();
	~CIMEEdit();


private:

};


#endif