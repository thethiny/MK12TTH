#pragma once
#include <cstdint>

namespace MK12::UE {

#pragma warning(push)
#pragma warning(disable: 4200)
	// Structs
	class FName {
	public:
		uint16_t	NameSize;
		char		Name[];

		uint16_t GetSize() const;
		char* GetName();
		void Print();
		char* ToStr();
		static FName* FromStr(const char* string);
	};

	struct FNameInfoStruct {
		uint16_t	NameOffset;
		uint16_t	NameTableId;
		uint32_t	DuplicateId;
	};

	struct UNameTableStruct {
		uint32_t	UNK;
		uint32_t	UNK2;
		uint32_t	TablesCount;
		uint32_t	ProbTablesSize;
		FName*		NameTableEntry[];
	};

#pragma warning(pop)

	struct UNameTableMainStruct {
		uint64_t			ProbablyUNameClassPtr;
		bool				IsInitialized;
		uint8_t				PAD[7];
		UNameTableStruct	UNameTable;
	};

	class FString {
	public:
		wchar_t*	Data;
		int32_t		Count;
		int32_t		Max;

		const wchar_t* c_str() const;
		int32_t Len() const;
		bool IsEmpty() const;
	};

	template <typename T>
	class TArray {
	public:
		T* Data;
		int32_t ElementsCount;
		int32_t Size;
	};

	namespace TArrayHelpers { // Not added to the class because I don't know the correct implementation
		template <typename T>
		T* index(TArray<T> array, int32_t index)
		{
			int32_t CalcIndex = array.Size * index;
			return &array.Data[index]; // if this doesn't work then I should calculate index manually as index*Size;
		}

	}

	struct FPrimaryAssetType {
		FNameInfoStruct Name; // 0x0000 (size: 0x8)
	};

	struct FPrimaryAssetId {
		FPrimaryAssetType PrimaryAssetType; // 0x0000 (size: 0x8)
		FNameInfoStruct PrimaryAssetName; // 0x0008 (size: 0x8) // Should be FName but I done messed something up
	};

	struct FSharedRefController {
		typedef void (__fastcall DestroyType)(FSharedRefController* self);
		typedef void (__fastcall DeleteType)(FSharedRefController* self, int64_t flags);

		void** VTable;
		volatile long SharedRefs; // 0x08
		volatile long WeakRefs; // 0x0C
	};

	class FText {
	public:
		void* TextData = nullptr; // 0x00
		FSharedRefController* Controller = nullptr; // 0x08
		uint32_t Flags = 0; // 0x10

		void Release();
	};

	struct FConstructObjectParams {
		void*		Class;
		void*		Outer;
		uint64_t	Name;
		uint32_t	Flags;
		uint32_t	InternalFlags;
		bool		bCopyTransientsFromClassDefaults;
		bool		bAssumeTemplateIsArchetype;
		void*		Template;
		void*		InstanceGraph;
		void*		ExternalPackage;
		uint8_t		Rest[0x40];
	};

	struct FWeakObjectPtr {
		int32_t ObjectIndex; // 0x0
		int32_t ObjectSerialNumber; // 0x4
	}; // Total Size: 0x8

	struct FSoftObjectPath {
		FNameInfoStruct AssetPathName; // 0x0
		FString SubPathString; // 0x8
	}; // Total Size: 0x18

	template <typename T>
	struct TSoftObjectPtr {
		FWeakObjectPtr WeakPtr; // 0x0
		int32_t TagAtLastTest; // 0x8
		char pad_000C[4]; // 0xC
		FSoftObjectPath ObjectID; // 0x10
	}; // Total Size: 0x28

	template <typename T>
	struct TSoftClassPtr : public TSoftObjectPtr<T> {
	}; // Total Size: 0x28

	class UObjectBase {
	public:
		uint32_t ObjectFlags; // 0x8
		int32_t InternalIndex; // 0xC
		void* ClassPrivate; // 0x10
		FNameInfoStruct NamePrivate; // 0x18
		void* OuterPrivate; // 0x20

		virtual void Function0();
	}; // Total Size: 0x28
}

namespace MK12UE = MK12::UE;
