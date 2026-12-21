#pragma once
#include "sdk/game/mk12.h"
#include <string>
#include <unordered_map>

namespace NameTable {
	bool Hook();
	bool RegisterSwaps();
}

namespace HookMetadata {
	class SwapTable {
	private:
		std::unordered_map<std::string, MK12UE::FName*> FMap;

	public:
		void insert(const char* k, const char* v)
		{
			FMap[k] = MK12UE::FName::FromStr(v);
		}
		void insert(const char* k, MK12UE::FName* v)
		{
			FMap[k] = v;
		}
		void remove(const char* k)
		{
			if (has(k))
				FMap.erase(k);
		}
		bool has(const char* k)
		{
			auto it = FMap.find(k);
			return it != FMap.end();
		}
		MK12UE::FName* get(const char* k)
		{
			if (has(k))
				return FMap[k];

			return nullptr;
		}
		uint64_t size() { return FMap.size(); }
	};

	extern SwapTable			FSwapTable;
}
