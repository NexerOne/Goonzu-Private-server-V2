//=======================================================================
// NkRTTI, NkCaster
//=======================================================================
/*
	created:	2009/09/
	author:		조명근(CHO MYEONG GEUN), narlamy@ndoors.net
	purpose:	native c++의 dynamic casting 속도가 더디기 때문에
				보다 빠르게 처리하기 위해서 제작됨

				스크립트 및 외부 데이타를 가지고 자동화 처리할 경우, 
				유용하게 사용될 수 있음
	update:						
	note:		게임브리오 RTTI를 기반으로 매크로 함수를 사용하지 않고
				객체가 캐스팅 메소드를 가지고 있도록 인터페이스 개선				
*/
//=======================================================================

#pragma once

//------------------------------------------------------------------------------
// NkRTTI (run-time type information)
//------------------------------------------------------------------------------
class NkRTTI
{
public:
    NkRTTI (const char* pcName, const NkRTTI* pkBaseRTTI);

    const char*			GetName() const;
    const NkRTTI*		GetBaseRTTI() const;

    bool				CopyName(char* acNameBuffer, unsigned int uiMaxSize) const;

protected:
    const char*			m_pcName;
    const NkRTTI*		m_pkBaseRTTI;
};

//------------------------------------------------------------------------------
// insert in root class declaration
//------------------------------------------------------------------------------
#define NkDeclareRootRTTI(classname) \
    public: \
        static  const NkRTTI	ms_RTTI; \
        virtual const NkRTTI*	GetRTTI() const		{return &ms_RTTI;} \
		static  const char*		TypeName()			{return ms_RTTI.GetName();}\
		static  const TYPE		Type() 				{return &ms_RTTI; } \
		static  const char*		TypePreWord()		{return #classname; } \
		\
        static bool IsExactKindOf(const NkRTTI* pkRTTI, \
            const NkCaster* pkObject) \
        { \
            if (!pkObject) \
            { \
                return false; \
            } \
            return (pkObject->GetRTTI()==pkRTTI); \
        } \
        static bool IsKindOf(const NkRTTI* pkRTTI, \
            const NkCaster* pkObject) \
        { \
            if (!pkObject) \
            { \
                return false; \
            } \
            \
            const NkRTTI* pkTmp = pkObject->GetRTTI(); \
            while (pkTmp) \
            { \
                if (pkTmp == pkRTTI) \
                { \
                    return true; \
                } \
                pkTmp = pkTmp->GetBaseRTTI(); \
            } \
            return false; \
        } \
        static classname* VerifyStaticCastDebug(const NkRTTI* pkRTTI, \
            const NkCaster* pkObject) \
        { \
            if (!pkObject) \
            { \
                return 0x00; \
            } \
            classname* pkDynamicCast = DynamicCast(pkRTTI, pkObject); \
            return pkDynamicCast; \
        } \
        static classname* DynamicCast(const NkRTTI* pkRTTI, \
            const NkCaster* pkObject) \
        { \
            if (!pkObject) \
            { \
                return 0x00; \
            } \
            return (IsKindOf(pkRTTI,pkObject) ? (classname*) pkObject : 0 ); \
        }

//------------------------------------------------------------------------------
// insert in class declaration
//------------------------------------------------------------------------------
#define NkDeclareRTTI \
    public: \
        static  const NkRTTI	ms_RTTI; \
        virtual const NkRTTI*	GetRTTI() const		{return &ms_RTTI;} \
		static  const char*		TypeName()			{return ms_RTTI.GetName();} \
		static  const TYPE		Type()				{return &ms_RTTI; }

//------------------------------------------------------------------------------
// insert in root class source file
//------------------------------------------------------------------------------
#define NkImplementRootRTTI(rootclassname) \
    const NkRTTI rootclassname::ms_RTTI(#rootclassname, 0)

//------------------------------------------------------------------------------
// insert in class source file
//------------------------------------------------------------------------------
#define NkImplementRTTI(classname, baseclassname) \
    const NkRTTI classname::ms_RTTI(#classname, &baseclassname::ms_RTTI)


//------------------------------------------------------------------------------
// Caster
//------------------------------------------------------------------------------
class NkCaster
{
public:
	typedef	const NkRTTI*		TYPE;

	// get RTTI object instance
	virtual const NkRTTI*		GetRTTI() const = 0;

	// get TypeName of current instance
	const char*					GetTypeName() const;
	const TYPE					GetType() const;
	
	const bool					IsSameExactType(const TYPE kType) const;
	const bool					IsSameType(const TYPE kType) const;
	
	// macros for run-time type testing
	template <class T> bool		IsSameExactKind();
	template <class T> bool		IsSameKind();
	
	// macro for compile time type casting
	template <class T> T*		StaticCast();

	// macro for compile time type casting, with debug run-time assert
	template <class T> T*		VerifyStaticCast();

	// macro for run-time type casting, returns NULL if invalid cast
	template <class T> T*		DynamicCast();
	template <class T> T*		ConvertTo();	// DynamicCast()와 동일
};

//------------------------------------------------------------------------------
// Sample 1: using
//------------------------------------------------------------------------------

//------------------------------------------------------------------------------
// Sample 2: Casting
//------------------------------------------------------------------------------
/*
class A : public NkCaster
{
public:
	NkDeclareRootRTTI(A);

	virtual void Print()
	{
		printf("A\n");
	}
};

class B : public A
{
public:
	NkDeclareRTTI();

	virtual void Print()
	{
		printf("B\n");
	}
};

class C : public A
{
public:
	NkDeclareRTTI();

	virtual void Print()
	{
		printf("C\n");
	}
};

NkImplementRootRTTI(A);
NkImplementRTTI(B,A);
NkImplementRTTI(C,A);

void Sample()
{
	printf("==============================\n");
	printf("A=\"%s\", B=\"%s\", C=\"%s\"\n", A::TypeName(), B::TypeName(), C::TypeName());
	printf("==============================\n");

	A a;
	a.Print();

	B b;
	b.Print();

	C c;
	c.Print();

	A* p1 = &b;
	A* p2 = &c;

	if(p1->IsSameType<A>()) printf("p1==A\n");
	else printf("p!=A\n");

	if(p1->IsSameType<B>()) printf("p1==B\n");
	else printf("p!=B\n");

	if(p2->IsSameType<A>()) printf("p2==A\n");
	else printf("p2!=A\n");

	if(p2->IsSameType<B>()) printf("p2==B\n");
	else printf("p2!=B (p2=\"%s\")\n", p2->GetTypeName());
}
*/

//------------------------------------------------------------------------------
// macros for run-time type testing
//------------------------------------------------------------------------------
#define NkIsExactKindOf(classname, pkObject) \
	classname::IsExactKindOf(&classname::ms_RTTI, pkObject)

//------------------------------------------------------------------------------
// macros for run-time type testing
//------------------------------------------------------------------------------
#define NkIsKindOf(classname, pkObject) \
	classname::IsKindOf(&classname::ms_RTTI, pkObject)

//------------------------------------------------------------------------------
// macro for compile time type casting
//------------------------------------------------------------------------------
#define NkStaticCast(classname, pkObject) \
	 ((classname*) pkObject)

//------------------------------------------------------------------------------
// macro for compile time type casting, with debug run-time assert
//------------------------------------------------------------------------------
#ifdef NkDEBUG
	#define NiVerifyStaticCast(classname, pkObject) \
			((classname*) classname::VerifyStaticCastDebug( \
				&classname::ms_RTTI, pkObject))
#else
	#define NiVerifyStaticCast(classname, pkObject) ((classname*) (pkObject))
#endif

//------------------------------------------------------------------------------
// macro for run-time type casting, returns NULL if invalid cast
//------------------------------------------------------------------------------
#define NkDynamicCast(classname, pkObject) \
	((classname*) classname::DynamicCast(&classname::ms_RTTI, pkObject))

//------------------------------------------------------------------------------

#include "NkRTTI.inl"