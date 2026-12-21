#include "ue_mk.h"

#include <Windows.h>
#include <cstdio>
#include <cstring>

const wchar_t* MK12::UE::FString::c_str() const
{
	if (!Data)
		return L"";

	return Data;
}
int32_t MK12::UE::FString::Len() const
{
	if (Count <= 0)
		return 0;

	return Count - 1;
}
bool MK12::UE::FString::IsEmpty() const
{
	return Count <= 1;
}

void MK12::UE::FText::Release()
{
	FSharedRefController* ref = Controller;
	TextData = nullptr;
	Controller = nullptr;
	if (!ref)
		return;

	if (_InterlockedExchangeAdd(&ref->SharedRefs, -1) == 1)
	{
		((FSharedRefController::DestroyType*)ref->VTable[0])(ref);

		if (_InterlockedExchangeAdd(&ref->WeakRefs, -1) == 1)
			((FSharedRefController::DeleteType*)ref->VTable[1])(ref, 1);
	}
}

uint16_t MK12::UE::FName::GetSize() const
{
	return NameSize >> 6;
}
char* MK12::UE::FName::GetName()
{
	return Name;
}

void MK12::UE::FName::Print()
{
	uint16_t size = GetSize();
	fwrite(Name, 1, size, stdout);
	printf("\n");
}

char* MK12::UE::FName::ToStr()
{
	thread_local char name[1024]; // 16 bit shifted 6 max is 1023 + null.
	uint16_t s = GetSize();
	if (s >= sizeof(name))
		s = sizeof(name) - 1;

	strncpy(name, Name, s);
	name[s] = '\0';
	return name;
}

MK12::UE::FName* MK12::UE::FName::FromStr(const char* string)
{
	uint16_t length = (uint16_t)strlen(string);
	FName* f = (FName*)(new uint8_t[length + 2]);
	f->NameSize = (length << 6) + 0xC;
	strncpy(f->Name, string, length);
	return f;
}
