#include "sdk/game/mkutils.h"
#include "Mappings.h"

#include "sdk/core/ModFiles.h"
#include "sdk/game/mk12.h"
#include "sdk/patch/GamePatchManager.h"
#include "utils/TextUtils.h"
#include <vector>
#include <fstream>
#include <unordered_map>

namespace Mappings {
	// .usmap format (UE4SS / Dumper-7 / CUE4Parse)
	constexpr uint16_t	USMAP_MAGIC				= 0x30C4;
	constexpr uint8_t	USMAP_LARGE_ENUMS		= 3;
	constexpr uint8_t	USMAP_NO_COMPRESSION	= 0;
	constexpr int32_t	NO_NAME					= -1;

	// EClassCastFlags
	constexpr uint64_t	CASTCLASS_UENUM			= 0x4;
	constexpr uint64_t	CASTCLASS_USCRIPTSTRUCT	= 0x10;
	constexpr uint64_t	CASTCLASS_UCLASS		= 0x20;

	constexpr int32_t		ITEMS_PER_CHUNK	= 0x10000;

	// EPropertyType of the .usmap format
	enum class Kind : uint8_t {
		Byte,
		Bool,
		Int,
		Float,
		Object,
		Name,
		Delegate,
		Double,
		Array,
		Struct,
		Str,
		Text,
		Interface,
		MulticastDelegate,
		WeakObject,
		LazyObject,
		AssetObject,
		SoftObject,
		UInt64,
		UInt32,
		UInt16,
		Int64,
		Int16,
		Int8,
		Map,
		Set,
		Enum,
		FieldPath,
		Unknown = 0xFF,
	};

	struct KindName {
		const char*	szName;
		Kind		kind;
	};

	const KindName KindNames[] = {
		{ "ByteProperty", Kind::Byte },
		{ "BoolProperty", Kind::Bool },
		{ "IntProperty", Kind::Int },
		{ "FloatProperty", Kind::Float },
		{ "ObjectProperty", Kind::Object },
		{ "ClassProperty", Kind::Object },
		{ "NameProperty", Kind::Name },
		{ "DelegateProperty", Kind::Delegate },
		{ "DoubleProperty", Kind::Double },
		{ "ArrayProperty", Kind::Array },
		{ "StructProperty", Kind::Struct },
		{ "StrProperty", Kind::Str },
		{ "TextProperty", Kind::Text },
		{ "InterfaceProperty", Kind::Interface },
		{ "MulticastDelegateProperty", Kind::MulticastDelegate },
		{ "MulticastInlineDelegateProperty", Kind::MulticastDelegate },
		{ "MulticastSparseDelegateProperty", Kind::MulticastDelegate },
		{ "WeakObjectProperty", Kind::WeakObject },
		{ "LazyObjectProperty", Kind::LazyObject },
		{ "SoftObjectProperty", Kind::SoftObject },
		{ "SoftClassProperty", Kind::SoftObject },
		{ "UInt64Property", Kind::UInt64 },
		{ "UInt32Property", Kind::UInt32 },
		{ "UInt16Property", Kind::UInt16 },
		{ "Int64Property", Kind::Int64 },
		{ "Int16Property", Kind::Int16 },
		{ "Int8Property", Kind::Int8 },
		{ "MapProperty", Kind::Map },
		{ "SetProperty", Kind::Set },
		{ "EnumProperty", Kind::Enum },
		{ "FieldPathProperty", Kind::FieldPath },
	};

	struct Writer {
		std::vector<uint8_t>					body;
		std::vector<std::string>				names;
		std::unordered_map<std::string, int32_t>	nameIndex;
		std::vector<std::string>				unknownKinds;

		void Bytes(const void* data, size_t size)
		{
			body.insert(body.end(), (const uint8_t*)data, (const uint8_t*)data + size);
		}

		template <typename T>
		void Value(T value)
		{
			Bytes(&value, sizeof(value));
		}

		int32_t NameIndex(const std::string& name)
		{
			std::unordered_map<std::string, int32_t>::iterator found = nameIndex.find(name);

			if (found != nameIndex.end())
				return found->second;

			int32_t index = (int32_t)names.size();
			names.push_back(name);
			nameIndex[name] = index;
			return index;
		}

		void Name(const std::string& name)
		{
			Value<int32_t>(name.empty() ? NO_NAME : NameIndex(name));
		}
	};

	const char* FileName()
	{
		static std::string name = std::string(ModFiles::Name()) + ".usmap";
		return name.c_str();
	}

	std::string NameOf(MK12UE::FNameInfoStruct* name)
	{
		wchar_t text[1100] = {}; // 1023 characters at most, plus the _N suffix
		MK12::Remake::FNameInfoToWStringWithId(name, (char*)text);
		return Narrow(text);
	}

	std::string ObjectName(void* object)
	{
		if (!object)
			return "";

		return NameOf(&((MK12UE::UObjectBase*)object)->NamePrivate);
	}

	Kind KindOf(MK12UE::FProperty* property, Writer& out)
	{
		if (!property || !property->ClassPrivate)
			return Kind::Unknown;

		std::string className = NameOf(&property->ClassPrivate->Name);
		for (size_t i = 0; i < sizeof(KindNames) / sizeof(KindNames[0]); i++)
		{
			if (className == KindNames[i].szName)
				return KindNames[i].kind;
		}

		for (size_t i = 0; i < out.unknownKinds.size(); i++)
		{
			if (out.unknownKinds[i] == className)
				return Kind::Unknown;
		}

		out.unknownKinds.push_back(className);
		return Kind::Unknown;
	}

	void WriteType(Writer& out, MK12UE::FProperty* property, int depth)
	{
		Kind kind = KindOf(property, out);
		if (depth > 8)
			kind = Kind::Unknown;

		// TEnumAsByte is written as an enum over a byte, like UE4SS and Dumper-7 do, so readers get the enum's names
		if (kind == Kind::Byte && ((MK12UE::FByteProperty*)property)->Enum)
		{
			out.Value<uint8_t>((uint8_t)Kind::Enum);
			out.Value<uint8_t>((uint8_t)Kind::Byte);
			out.Name(ObjectName(((MK12UE::FByteProperty*)property)->Enum));
			return;
		}

		out.Value<uint8_t>((uint8_t)kind);

		switch (kind)
		{
		case Kind::Enum:
			WriteType(out, ((MK12UE::FEnumProperty*)property)->UnderlyingProp, depth + 1);
			out.Name(ObjectName(((MK12UE::FEnumProperty*)property)->Enum));
			break;
		case Kind::Struct:
			out.Name(ObjectName(((MK12UE::FStructProperty*)property)->Struct));
			break;
		case Kind::Array:
			WriteType(out, ((MK12UE::FArrayProperty*)property)->Inner, depth + 1);
			break;
		case Kind::Set:
			WriteType(out, ((MK12UE::FSetProperty*)property)->ElementProp, depth + 1);
			break;
		case Kind::Map:
			WriteType(out, ((MK12UE::FMapProperty*)property)->KeyProp, depth + 1);
			WriteType(out, ((MK12UE::FMapProperty*)property)->ValueProp, depth + 1);
			break;
		default:
			break;
		}
	}

	void WriteEnum(Writer& out, MK12UE::UEnum* lpEnum)
	{
		out.Name(ObjectName(lpEnum));

		int32_t count = lpEnum->Names.ElementsCount;
		if (count < 0 || count > 0xFFFF)
			count = 0;

		out.Value<uint16_t>((uint16_t)count);

		for (int32_t i = 0; i < count; i++)
		{
			// Names are stored as EEnum::Value, the format keeps only Value
			std::string name = NameOf(&lpEnum->Names.Data[i].Key);
			size_t scope = name.rfind("::");
			if (scope != std::string::npos)
				name = name.substr(scope + 2);

			out.Name(name);
		}
	}

	void WriteStruct(Writer& out, MK12UE::UStruct* lpStruct)
	{
		out.Name(ObjectName(lpStruct));
		out.Name(ObjectName(lpStruct->SuperStruct));

		std::vector<MK12UE::FProperty*> properties;
		uint32_t propertyCount = 0;

		for (MK12UE::FField* field = lpStruct->ChildProperties; field; field = field->Next)
		{
			MK12UE::FProperty* property = (MK12UE::FProperty*)field;
			properties.push_back(property);
			propertyCount += property->ArrayDim > 0 ? property->ArrayDim : 1;
		}

		out.Value<uint16_t>((uint16_t)propertyCount);
		out.Value<uint16_t>((uint16_t)properties.size());

		uint16_t index = 0;
		for (size_t i = 0; i < properties.size(); i++)
		{
			uint8_t arrayDim = properties[i]->ArrayDim > 0 ? (uint8_t)properties[i]->ArrayDim : 1;
			out.Value<uint16_t>(index);
			out.Value<uint8_t>(arrayDim);
			out.Name(NameOf(&properties[i]->NamePrivate));
			WriteType(out, properties[i], 0);
			index += arrayDim;
		}
	}

	bool Write()
	{
		if (!MK12::ObjectArray || !MK12::UNameTable)
			return false;

		MK12UE::FChunkedFixedUObjectArray* objects = &((MK12UE::FUObjectArray*)MK12::ObjectArray)->ObjObjects;

		std::vector<MK12UE::UEnum*> enums;
		std::vector<MK12UE::UStruct*> structs;

		for (int32_t i = 0; i < objects->NumElements; i++)
		{
			MK12UE::FUObjectItem* chunk = objects->Objects[i / ITEMS_PER_CHUNK];
			if (!chunk)
				continue;

			MK12UE::UObjectBase* object = (MK12UE::UObjectBase*)chunk[i % ITEMS_PER_CHUNK].Object;
			if (!object || !object->ClassPrivate)
				continue;

			uint64_t castFlags = ((MK12UE::UClass*)object->ClassPrivate)->ClassCastFlags;
			if (castFlags & CASTCLASS_UENUM)
				enums.push_back((MK12UE::UEnum*)object);
			else if (castFlags & (CASTCLASS_UCLASS | CASTCLASS_USCRIPTSTRUCT))
				structs.push_back((MK12UE::UStruct*)object);
		}

		Writer content = {};
		content.Value<uint32_t>((uint32_t)enums.size());
		for (size_t i = 0; i < enums.size(); i++)
			WriteEnum(content, enums[i]);

		content.Value<uint32_t>((uint32_t)structs.size());

		for (size_t i = 0; i < structs.size(); i++)
			WriteStruct(content, structs[i]);

		// The name table goes first in the file but is only complete after everything else is written
		Writer body = {};
		body.Value<uint32_t>((uint32_t)content.names.size());
		for (size_t i = 0; i < content.names.size(); i++)
		{
			body.Value<uint16_t>((uint16_t)content.names[i].size());
			body.Bytes(content.names[i].data(), content.names[i].size());
		}

		body.Bytes(content.body.data(), content.body.size());

		std::ofstream file(FileName(), std::ios::binary | std::ios::trunc);
		if (!file)
		{
			printfError("[Mappings]::Could not write %s", FileName());
			return false;
		}

		uint16_t magic = USMAP_MAGIC;

		uint8_t version = USMAP_LARGE_ENUMS;

		int32_t hasVersioning = 0;

		uint8_t compression = USMAP_NO_COMPRESSION;

		uint32_t size = (uint32_t)body.body.size();
		file.write((const char*)&magic, sizeof(magic));
		file.write((const char*)&version, sizeof(version));
		file.write((const char*)&hasVersioning, sizeof(hasVersioning));
		file.write((const char*)&compression, sizeof(compression));
		file.write((const char*)&size, sizeof(size));
		file.write((const char*)&size, sizeof(size));
		file.write((const char*)body.body.data(), body.body.size());

		if (!file)
		{
			printfError("[Mappings]::Could not write %s", FileName());
			return false;
		}

		for (size_t i = 0; i < content.unknownKinds.size(); i++)
			printfWarning("[Mappings]::Unknown property type %s, written as unknown", content.unknownKinds[i].c_str());

		printfInfo(Show::Always, "[Mappings]::Wrote %s: %zu enums, %zu classes and structs, %zu names", FileName(), enums.size(), structs.size(), content.names.size());
		return true;
	}

	bool Hook()
	{
		printf("\n==Mappings==\n");

		uint64_t patAddr = 0;
		if (!MK12::ObjectArray && (patAddr = GamePatcher->ResolvePattern(PatternsMgr->pObjectArray, "ObjectArray")))
			MK12::ObjectArray = (void*)ProcessPatch::ResolveDestination(patAddr + 13, 3, 7, 4);

		if (!MK12::ObjectArray || !MK12::UNameTable)
		{
			printfError("[Mappings]::Object list or name table not found");
			return false;
		}

		return true;
	}
}
