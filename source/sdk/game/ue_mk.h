#pragma once
#include <cstddef>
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

	// CoreUObject stuff the dump doesn't list: layout from the Dumper-7 SDK of MK1 (UE 4.27)
	template <typename K, typename V>
	struct TPair {
		K Key;
		V Value;
	};

	struct FFieldClass {
		FNameInfoStruct Name; // 0x0
		uint64_t Id; // 0x8
		uint64_t CastFlags; // 0x10
	}; // Total Size: 0x18 (rest not mirrored)

	struct FFieldVariant {
		void* Container; // 0x0
		bool bIsUObject; // 0x8
		char pad_0009[7]; // 0x9
	}; // Total Size: 0x10

	struct FField {
		void** VTable; // 0x0
		FFieldClass* ClassPrivate; // 0x8
		FFieldVariant Owner; // 0x10
		FField* Next; // 0x20
		FNameInfoStruct NamePrivate; // 0x28
		uint32_t FlagsPrivate; // 0x30
		char pad_0034[4]; // 0x34
	}; // Total Size: 0x38

	struct FProperty : public FField {
		int32_t ArrayDim; // 0x38
		int32_t ElementSize; // 0x3C
		uint64_t PropertyFlags; // 0x40
		uint16_t RepIndex; // 0x48
		uint8_t BlueprintReplicationCondition; // 0x4A
		char pad_004B[1]; // 0x4B
		int32_t Offset_Internal; // 0x4C
		FNameInfoStruct RepNotifyFunc; // 0x50
		FProperty* PropertyLinkNext; // 0x58
		FProperty* NextRef; // 0x60
		FProperty* DestructorLinkNext; // 0x68
		FProperty* PostConstructLinkNext; // 0x70
	}; // Total Size: 0x78

	class UField : public UObjectBase {
	public:
		UField* Next; // 0x28
	}; // Total Size: 0x30

	class UStruct : public UField {
	public:
		char pad_0030[0x10]; // 0x30
		UStruct* SuperStruct; // 0x40
		UField* Children; // 0x48
		FField* ChildProperties; // 0x50
		int32_t PropertiesSize; // 0x58
		int32_t MinAlignment; // 0x5C
	}; // Total Size: 0x60 (rest not mirrored)

	class UClass : public UStruct {
	public:
		char pad_0060[0x70]; // 0x60
		uint64_t ClassCastFlags; // 0xD0
	}; // Total Size: 0xD8 (rest not mirrored)

	class UEnum : public UField {
	public:
		FString CppType; // 0x30
		TArray<TPair<FNameInfoStruct, int64_t>> Names; // 0x40
		int32_t CppForm; // 0x50
	}; // Total Size: 0x58 (rest not mirrored)

	struct FByteProperty : public FProperty {
		UEnum* Enum; // 0x78
	};

	struct FObjectPropertyBase : public FProperty {
		UClass* PropertyClass; // 0x78
	};

	struct FStructProperty : public FProperty {
		UStruct* Struct; // 0x78
	};

	struct FArrayProperty : public FProperty {
		FProperty* Inner; // 0x78
	};

	struct FSetProperty : public FProperty {
		FProperty* ElementProp; // 0x78
	};

	struct FMapProperty : public FProperty {
		FProperty* KeyProp; // 0x78
		FProperty* ValueProp; // 0x80
	};

	struct FEnumProperty : public FProperty {
		FProperty* UnderlyingProp; // 0x78
		UEnum* Enum; // 0x80
	};

	static_assert(offsetof(FField, NamePrivate) == 0x28, "FField layout");
	static_assert(sizeof(FProperty) == 0x78, "FProperty size");
	static_assert(offsetof(FEnumProperty, Enum) == 0x80, "FEnumProperty layout");
	static_assert(offsetof(UStruct, ChildProperties) == 0x50, "UStruct layout");
	static_assert(offsetof(UClass, ClassCastFlags) == 0xD0, "UClass layout");
	static_assert(offsetof(UEnum, Names) == 0x40, "UEnum layout");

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
