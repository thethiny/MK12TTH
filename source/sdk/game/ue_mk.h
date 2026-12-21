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

	struct FUObjectItem {
		void* Object; // 0x0
		int32_t Flags; // 0x8
		int32_t ClusterRootIndex; // 0xC
		int32_t SerialNumber; // 0x10
		char pad_0014[4]; // 0x14
	}; // Total Size: 0x18

	struct FChunkedFixedUObjectArray {
		FUObjectItem** Objects; // 0x0
		FUObjectItem* PreAllocatedObjects; // 0x8
		int32_t MaxElements; // 0x10
		int32_t NumElements; // 0x14
		int32_t MaxChunks; // 0x18
		int32_t NumChunks; // 0x1C
	}; // Total Size: 0x20

	struct FUObjectArray {
		int32_t ObjFirstGCIndex; // 0x0
		int32_t ObjLastNonGCIndex; // 0x4
		int32_t MaxObjectsNotConsideredByGC; // 0x8
		bool OpenForDisregardForGC; // 0xC
		char pad_000D[3]; // 0xD
		FChunkedFixedUObjectArray ObjObjects; // 0x10
	}; // Total Size: 0x30

	struct FScriptSet {
		TArray<char> Elements; // 0x0
		uint32_t AllocationFlagsInline[4]; // 0x10
		uint32_t* AllocationFlags; // 0x20
		int32_t NumBits; // 0x28
		int32_t MaxBits; // 0x2C
		int32_t FirstFreeIndex; // 0x30
		int32_t NumFreeIndices; // 0x34
		int32_t InlineHash; // 0x38
		char pad_003C[4]; // 0x3C
		int32_t* Hash; // 0x40
		int32_t HashSize; // 0x48
		char pad_004C[4]; // 0x4C
	}; // Total Size: 0x50
}

namespace MK12UE = MK12::UE;
