#pragma once
#include <cppython.h>
#undef in
#include "ue_mk.h"
#include "mk12_enums.h"
#include <map>

//enum PLAYER_NUM
//{
//	INVALID_PLAYER_NUM			= 0xFFFFFFFF,
//	PLAYER1						= 0x0,
//	PLAYER2,
//	PLAYER3,
//	PLAYER4,
//	MAX_PLAYERS,
//	CPU_PLAYER					= 0x5,
//	NOT_CPU_PLAYER				= 0x6,
//	BACKGROUND_PLAYER			= 0x7,
//};

bool containsFloydCaseInsensitive(const wchar_t* str); // Debug
bool containsCaseInsensitive(const char* str, const char* compare);

namespace MK12 { // Namespace for game functions / structs

	// Structs
	struct JSONEndpointValue {
		uint64_t*	UnkPointer;
		int32_t		UnkValue; // Usually is `2`
		wchar_t		IntChar[2]; // Either is of size 2, or is of size UnkValue, can't tell yet.
		wchar_t*	ValuePointer;
		int32_t		ValueLength;
		int32_t		ValueLength8BAligned;
	};

	namespace CURL {

		class FRequestPayloadInMemory {
		public:
			MK12UE::TArray<char> Buffer; // 0x8

			virtual void Function0();
		};

		class FResponseBuffer {
		public:
			char pad_0000[16]; // 0x0
			MK12UE::TArray<char> Payload; // 0x10
		};

		class HTTPRequestWrapper {
		public:
			virtual ~HTTPRequestWrapper() = default;
			char _pad08[0x58];
			void* CurlEasyHandle; // 0x60
			void* CurlHeaderList; // 0x68
			char _pad70[0x38];
			FResponseBuffer* ResponseBuffer; // 0xA8
			char _padB0[0x08];
			FRequestPayloadInMemory* ContentProvider; // 0xB8

			bool GetRequestBody(char** out, int32_t* size);
			bool GetResponseBody(char** out, int32_t* size);
		};

	};

	extern uint8_t KlassicTowerSecretFightDataOffset;

	class FMissionBuildStep_InterruptForSecretFight {
	public:
		void* N00000224; //0x0008

		virtual void Function0();
	}; //Size: 0x0010

	class FMissionBuildStep_KlassicTowerSecretFight {
	public:
		MK12UE::TArray<uint8_t> mDifficultyMap; // 0x0008

		virtual void Function0();
	}; //Size: 0x0010

	class FMissionBuildStep_LadderClue {
	public:
		class ULadderCluePrefightInterrupt* mPrefightInterrupt; //0x0008
		float mChanceForHint; //0x0010
		int32_t mRequiredTowerCompletions; //0x0014
		int32_t mMatchCountFloor; //0x0018
		int32_t mMatchCountCeiling; //0x001C
		bool bEnable; //0x0020
		char pad_0021[7]; //0x0021

		virtual void Function0();
	}; //Size: 0x0028

	class ScriptStructSource // Custom
	{
	public:
		uint32_t unk1;
		uint32_t unk2;
		void* unk3;
		MK12UE::FNameInfoStruct ScriptClass;
		//idc about the rest

		virtual void Function0();
	};

	class FKlassicLadderSecretFightCondition {
	public:
		ScriptStructSource* StructPtrType; //0x0008
		class FLadderSecretFightConditionBase* StructPtrInstance; //0x0010
		char pad_0018[8]; //0x0018
		int32_t Index; //0x0020
		bool CanCheckDuringFight; //0x0024
		bool enable; //0x0025
		char pad_0026[2]; //0x0026

		virtual void Function0();
	}; //Size: 0x0028

	class FLadderSecretFightConditionBase {
	public:
		virtual void Function0();
	};

	struct FCharacterRequirementConditionHelper {
		MK12UE::FPrimaryAssetId Character; // 0x0000 (size: 0x10)
		MK12UE::FPrimaryAssetId Kameo; // 0x0010 (size: 0x10)
		MK12UE::FPrimaryAssetId OpponentCharacter; // 0x0020 (size: 0x10)
		MK12UE::FPrimaryAssetId OpponentKameo; // 0x0030 (size: 0x10)
		bool enable; // 0x0040 (size: 0x1)

	}; // Size: 0x44

	class FSecretFightMoveTraceCondition {
	public:
		Enums::EManualMoveTraceEvent mTraceID; // 0x0000 (size: 0x1)
		Enums::EMoveTraceCondition mTraceCondition; // 0x0001 (size: 0x1)
		Enums::EMoveTraceFlags mTraceFlags; // 0x0004 (size: 0x4)
		int32_t mRequiredCompletions; // 0x0008 (size: 0x4)
	};

	class FFightingStatCondition {
	public:
		FCharacterRequirementConditionHelper mCharacterRequirements; // 0x0000 (size: 0x44)
		Enums::EFighterStatCheckMode mFighterCheckMode; // 0x0044 (size: 0x4)
		Enums::FGStatID mStatID; // 0x0048 (size: 0x4)
		Enums::EComparisonType mComparisonType; // 0x004C (size: 0x4)
		int32_t mRequiredValue; // 0x0050 (size: 0x4)
		bool mCheckOpponentTeam; // 0x0054 (size: 0x1)
		Enums::EFightingStatRoundToCheck mRoundToCheck; // 0x0058 (size: 0x4)
		bool mCompareAgainstOtherStat; // 0x005C (size: 0x1)
		Enums::FGStatID mComparisonStatID; // 0x0060 (size: 0x4)
	};

	class FLadderSecretFightCondition_FightingStatCondition : public FLadderSecretFightConditionBase {
	public:
		FCharacterRequirementConditionHelper mCharacterRequirements; // 0x0008 (size: 0x44)
		Enums::EFighterStatCheckMode mFighterCheckMode; // 0x004C (size: 0x4)
		Enums::FGStatID mStatID; // 0x0050 (size: 0x4)
		Enums::EComparisonType mComparisonType; // 0x0054 (size: 0x4)
		int32_t mRequiredValue; // 0x0058 (size: 0x4)
		bool mCheckOpponentTeam; // 0x005C (size: 0x1)
		Enums::EFightingStatRoundToCheck mRoundToCheck; // 0x0060 (size: 0x4)
		bool mCompareAgainstOtherStat; // 0x0064 (size: 0x1)
		Enums::FGStatID mComparisonStatID; // 0x0068 (size: 0x4)
	};

	class FLadderSecretFightCondition_MultiFightingStatCondition : public FLadderSecretFightConditionBase {
	public:
		MK12UE::TArray<FFightingStatCondition> mConditions;
		Enums::EComparisonGroup mGroupType;

		virtual void Function0();
	};

	class FLadderSecretFightCondition_MoveTraceConditions : public FLadderSecretFightConditionBase {
	public:
		FCharacterRequirementConditionHelper mCharacterRequirements; // 0x0008 (size: 0x44)
		bool mCheckOpponentTeam; // 0x004C (size: 0x1)
		MK12UE::TArray<FSecretFightMoveTraceCondition> mConditions; // 0x0050 (size: 0x10)
		Enums::EComparisonGroup mGroupType; // 0x0060 (size: 0x4)
		int32_t mRequiredCompletions; // 0x0064 (size: 0x4)

		virtual void Function0();
	};

	class FLadderSecretFightCondition_ProfileStatCondition : public FLadderSecretFightConditionBase {
	public:
		Enums::MKProfileStatID mStatID; // 0x0008 (size: 0x4)
		Enums::EComparisonType mComparisonType; // 0x000C (size: 0x4)
		int32_t mRequiredValue; // 0x0010 (size: 0x4)
		Enums::EComparisonType mPassesComparisonType; // 0x0014 (size: 0x4)
		int32_t mRequiredPasses; // 0x0018 (size: 0x4)

		virtual void Function0();
	};

	class FKlassicLadderSecretFightData {
	public:
		bool mShowSecretFightUI; //0x0008 // Part of another struct but I'm not gonna use it so this is enough
		char pad_0009[7]; //0x0009
		int64_t N00000248; //0x0010
		int64_t N00000249; //0x0018
		char pad_0020[24]; //0x0020
		int64_t N0000024D; //0x0038
		int32_t N0000024E; //0x0040
		int32_t N000002D8; //0x0044
		int32_t N0000024F; //0x0048
		int32_t N000002DB; //0x004C
		char pad_0050[8]; //0x0050
		int64_t N00000251; //0x0058
		int32_t N00000252; //0x0060
		char pad_0064[4]; //0x0064
		//class TArray<FKlassicLadderSecretFightCondition> mConditions; //0x0068
		MK12UE::TArray<FKlassicLadderSecretFightCondition> mConditions;
		void* mMissionClass; //0x0078
		void* mLootRewards; //0x0080

		virtual void Function0();
	};

	class UKlassicTowerSecretFightData {
	public:
		void* Ignore1;
		void* Ignore2;
		void* Ignore3;
		void* Ignore4;
		void* Ignore5;
		FMissionBuildStep_LadderClue mLadderClueBuildStep; // 0x30
		FMissionBuildStep_KlassicTowerSecretFight mSecretFightRulesBuildStep; // 0x58
		FMissionBuildStep_InterruptForSecretFight mSecretFightInterruptBuildStep; // 0x60
		FKlassicLadderSecretFightData mSecretFightData; // 0x80 = KlassicTowerSecretFightDataOffset

		virtual void Function0();
	}; // Total Size: 0xF8

	struct FAIDefinition {
		uint8_t mDroneType; // 0x0
		uint8_t mDroneDifficulty; // 0x1
		char pad_0002[78]; // 0x2
	}; // Total Size: 0x50

	class FCharacterDefinitionV2 {
	public:
		char pad_0008[88]; // 0x8
		MK12UE::TSoftObjectPtr<class UTexture2D> mHUDPortrait; // 0x60
		MK12UE::TSoftObjectPtr<class UTexture2D> mHUDMirrorPortrait; // 0x88
		char pad_00B0[32]; // 0xB0

		virtual void Function0();
	}; // Total Size: 0xD0

	class FMainCharacterDefinition : public FCharacterDefinitionV2 {
	public:
		MK12UE::TSoftObjectPtr<class UCharacterContentDefinition> mCharacter; // 0xD0
		MK12UE::FNameInfoStruct mSkin; // 0xF8
		MK12UE::FNameInfoStruct mMoveset; // 0x100
		MK12UE::TArray<MK12UE::TSoftClassPtr<class UMKGameplaySkeletalActorOverride>> mOverrides; // 0x108
		FAIDefinition mAIDroneSettings; // 0x118
		char pad_0168[208]; // 0x168
		float mBaseHealthOverride; // 0x238
		bool mDisableMaxDamageOverride; // 0x23C
		bool bEnableOverrideBaseHealth; // 0x23D
		char pad_023E[18]; // 0x23E
	}; // Total Size: 0x250

	class FKameoCharacterDefinition : public FCharacterDefinitionV2 {
	public:
		MK12UE::TSoftObjectPtr<class UKameoContentDefinition> mCharacter; // 0xD0
		char pad_00F8[48]; // 0xF8
	}; // Total Size: 0x128

	class FFightingTeamCompositionV2 {
	public:
		virtual void Function0();
	}; // Total Size: 0x8

	class FKameoTeamCompositionV2 : public FFightingTeamCompositionV2 {
	public:
		FMainCharacterDefinition mMainCharacter; // 0x8
		FKameoCharacterDefinition mKameoCharacter; // 0x258
	}; // Total Size: 0x380

	class FTagTeamCompositionV2 : public FFightingTeamCompositionV2 {
	public:
		FMainCharacterDefinition mInitialCharacter; // 0x8
		FMainCharacterDefinition mPartnerCharacter; // 0x258
	}; // Total Size: 0x4A8

	class FEnduranceTeamCompositionV2 : public FFightingTeamCompositionV2 {
	public:
		MK12UE::TArray<FMainCharacterDefinition> mMainCharacters; // 0x8
	}; // Total Size: 0x18

	class FSingleCharacterTeamCompositionV2 : public FFightingTeamCompositionV2 {
	public:
		FMainCharacterDefinition mCharacter; // 0x8
	}; // Total Size: 0x258

	class UFightingTeamDefinition {
	public:
		char pad_0008[128]; // 0x8
		void* mCompositionPicker; // 0x88
		FKameoTeamCompositionV2 mKameoTeamComposition; // 0x90
		FTagTeamCompositionV2 mTagTeamComposition; // 0x410
		FEnduranceTeamCompositionV2 mEnduranceTeamComposition; // 0x8B8
		FSingleCharacterTeamCompositionV2 mSingleCharacterTeamComposition; // 0x8D0
		char pad_0B28[136]; // 0xB28

		virtual void Function0();
	}; // Total Size: 0xBB0

	class FTacoTowerEntry {
	public:
		MK12UE::FString LadderName;
		MK12UE::FString SplineName;
		char Unknown[0x20];
		int64_t StartTicks;
		int64_t EndTicks; // 0x48
	};

	class UTacoTowerSchedule {
	public:
		char Unknown[0x20];
		MK12UE::TArray<FTacoTowerEntry> Entries;
		int64_t CachedDayTicks;
	};

	struct alignas(16) FMessageBoxDelegate {
		uint64_t Storage[8] = {};
	};

	struct FPlayerInput {
		uint32_t Down;
		char Unknown04[0x44 - 0x04];
		uint32_t Previous;
		char Unknown48[0xD8 - 0x48];
	};

	struct FMessageBoxCallbackParts {
		void* Invoker = nullptr;
		void* VTable = nullptr;
		void* Function = nullptr;

		bool IsReady() const { return Invoker && VTable && Function; }
		void Fill(FMessageBoxDelegate* delegate) const
		{
			delegate->Storage[0] = (uint64_t)Invoker;
			delegate->Storage[4] = (uint64_t)VTable;
			delegate->Storage[5] = (uint64_t)Function;
		}
	};

	namespace MessageBoxInput {
		constexpr int32_t Confirm = 32; // 3 / Enter
		constexpr int32_t Alt = 64; // 1 / R
		constexpr int32_t Back = 128; // 4 / T
	}

	class alignas(16) UIMessageBox {
	public:
		static constexpr int32_t MaxButtons = 4;
		static constexpr int32_t StateDone = 2;

		char Unknown0[0x84];
		int32_t InputDelay;
		char Unknown88[0x8A - 0x88];
		bool bActive;
		char Unknown8B[0x8D - 0x8B];
		bool bPausesGame;
		char Unknown8E[0x94 - 0x8E];
		int32_t State;
		char Unknown98[0x218 - 0x98];
		int32_t PickedInput;
		char Unknown21C[0x260 - 0x21C];
		int32_t PickedIndex;
		char Unknown264[0x4D0 - 0x264];

		bool IsClosed() const { return State == StateDone || !bActive; }
	};

	namespace SettingsOptionType {
		constexpr int32_t Category = 1;
		constexpr int32_t List = 2;
		constexpr int32_t Slider = 3;
		constexpr int32_t Link = 4;
	}

	class FSettingsOption {
	public:
		static constexpr size_t Size = 0xD0;

		void** VTable; // 0x00
		char Unknown08[0x8]; // 0x08
		const wchar_t* Table;
		const wchar_t* Key;
		int32_t Id;
		int32_t Type;
		char Unknown28[0x18];
		char Callbacks[0x80];
		bool bLocalizedTitle; // 0xC0
		char UnknownC1[0xF]; // 0xC1
	};

	struct FSettingsListValue {
		const wchar_t* Table; // 0x00
		const wchar_t* Key;
		const wchar_t* Raw; // 0x10
		int32_t Value;
		bool bLocalized; // 0x1C
	};

	class FSettingsListOption {
	public:
		typedef int32_t (__fastcall GetType)(void* context, int64_t* player);
		typedef void (__fastcall SetType)(void* context, int32_t* value, int64_t* player);
		typedef int32_t (__fastcall DefaultType)(void* context);
		static constexpr size_t Size = 0x110;

		char Base[0xC8];
		MK12UE::TArray<FSettingsListValue> Values; // 0xC8
		bool bLocalizedValues; // 0xD8
		bool bSkipLast;
		char UnknownDA[0x6]; // 0xDA
		GetType* Get; // 0xE0
		void* GetContext; // 0xE8
		SetType* Set; // 0xF0
		void* SetContext; // 0xF8
		DefaultType* Default; // 0x100
		void* DefaultContext; // 0x108
	};

	class FSettingsLinkOption {
	public:
		typedef bool (__fastcall ActivateType)(void* context, void* player);
		static constexpr size_t Size = 0xE0;

		char Base[0xC8];
		ActivateType* Activate; // 0xC8
		void* Context; // 0xD0
		char UnknownD8[0x8]; // 0xD8
	};

	struct FSettingsPage {
		FSettingsOption** Options; // 0x00
		int32_t Count; // 0x08
		int32_t Unused; // 0x0C
	};

	class alignas(16) FMenuEntry {
	public:
		MK12UE::FString Key;
		MK12UE::FString Description;
		char Unknown20[0x30 - 0x20];
		void* OnPick;
		int32_t OnPickStorage; // 0x38
		char Unknown3C[0x58 - 0x3C];
		uint32_t FlagsA; // 0x58
		uint32_t FlagsB; // 0x5C
		char Unknown60[0xD4 - 0x60];
		bool bLocalized; // 0xD4
		char UnknownD5[0xE0 - 0xD5];
	};

	struct FMenuEntryCallback {
		void* Instance = nullptr;
		int32_t bAllocated = 0;
	};

	struct alignas(8) FSettingsTab {
		MK12UE::TArray<FMenuEntry> Entries; // 0x00
		char Unknown10[0x10]; // 0x10
	};

	struct alignas(8) FPauseEntry {
		FSettingsTab Tab; // 0x00
		void* PanelHolder;
	};
	extern uint32_t PanelHolderObjectOffset; // 0x10
	extern uint32_t PanelHolderSize; // 0x18
	extern uint32_t PauseEntriesOffset; // 0x240
	constexpr uint32_t PauseMenuListOffset = 0x98;

	class USettingsScreen {
	public:
		char Unknown0[0x3A4];
		int32_t FocusedRow;
		char Unknown3A8[0x439 - 0x3A8];
		bool bOpen;
		char Unknown43A[0x6A9 - 0x43A];
		bool bNoRowFocusA;
		bool bNoRowFocusB; // 0x6AA
		char Unknown6AB[0x6AC - 0x6AB];
		int32_t CurrentPage;
		char Unknown6B0[0x6B1 - 0x6B0];
		bool bNoRowFocusC; // 0x6B1
		char Unknown6B2[0x6F8 - 0x6B2];
		MK12UE::TArray<FSettingsPage> Pages; // 0x6F8
		MK12UE::TArray<MK12UE::FString> PageDescriptions;
	};

	struct FScriptConstant {
		int64_t		Value;
		uint32_t	Kind;
		uint8_t		Pad[12];
	};
	static_assert(sizeof(FScriptConstant) == 24, "FScriptConstant size");
	constexpr uint32_t SCRIPT_CONSTANT_REFERENCE = 0x208;

	struct FScriptRecord {
		uint8_t							Pad[0xB8];
		MK12UE::TArray<FScriptConstant>	Constants;
	};

	// Vars
	extern uint64_t*									lpGameVersion;
	extern uint64_t*									lpGameVersionFull;
	extern MK12UE::UNameTableStruct*					UNameTable;
	extern MK12UE::UNameTableMainStruct*				UMainNameTable;
	extern uint8_t*										lpEngineExitRequested;
	extern uint64_t*									lpGamePhaseOwner;
	extern uint32_t										GamePhaseOffset; // 0xA98

	// Functions
	std::string GetGameVersion();
	std::string GetGameVersionFull();

	MK12UE::FName* NameTableIndexToFName(MK12UE::FNameInfoStruct*);
	MK12UE::FName* NameTableIndexToFName(uint16_t NameTableId, uint16_t NameOffset);
	uint32_t ScriptNameHash(const char* name);

	// Game Functions
	// FString
	typedef			void							(__fastcall FNameToWStrType)					(MK12UE::FName&, char*);
	typedef			__int64							(__fastcall	InitializeNameTableType)			(MK12UE::UNameTableStruct&);
	// JSONEndpoint
	typedef			wchar_t**						(__fastcall	GetEndpointKeyValueType)			(JSONEndpointValue&, wchar_t**);
	// FightMetadata
	typedef			FKlassicLadderSecretFightData*	(__fastcall	SetupSecretFightConditionsType)		(FKlassicLadderSecretFightData*);
	typedef			MK12UE::TArray<uint32_t>*		(__fastcall GenerateFloydCluesFromHashType)		(MK12UE::TArray<uint32_t>*, uint64_t, uint64_t, uint64_t);
	typedef uint32_t						(__fastcall CustomCityHashType)					(wchar_t**);
	typedef			__int64							(__fastcall UpdateTacoScheduleType)				(UTacoTowerSchedule*, int64_t nowTicks);
	typedef			wchar_t*						(__fastcall MKWScanfType)						(wchar_t* ResultString, const wchar_t* Format, ...);
	// Version
	typedef			MK12UE::FString*				(__fastcall GetNRSClientVersionType)			();
	typedef			const wchar_t*					(__fastcall GetBuildVersionType)				();
	typedef			const wchar_t*					(__fastcall GetBuildDateType)					();
	typedef			int								(__fastcall GetChangelistType)					();
	// Curl
	typedef			__int64							(__fastcall CurlSetOptType)						(__int64 handle, __int64 option, __int64 value);
	typedef			__int64							(__fastcall CurlMultiAddHandleType)				(__int64 multiHandle, __int64 easyHandle);
	typedef			__int64							(__fastcall CurlMultiInfoReadType)				(__int64 multiHandle, __int64* msgsInQueue);
	// Text
	typedef			MK12UE::FText*					(__fastcall TextFromStringType)					(MK12UE::FText* out, MK12UE::FString* string);
	typedef			MK12UE::FText*					(__fastcall FindTextType)						(MK12UE::FText* out, const wchar_t* Namespace, const wchar_t* key);
	// Message Box
	typedef			UIMessageBox*					(__fastcall MessageBoxConstructType)			(UIMessageBox* box, void* player, MK12UE::FText* body, char style);
	typedef			void							(__fastcall MessageBoxSetTitleType)				(UIMessageBox* box, MK12UE::FText* title);
	typedef			void							(__fastcall MessageBoxAddButtonType)			(UIMessageBox* box, int32_t index, MK12UE::FText* label, int32_t input, FMessageBoxDelegate* onPick, MK12UE::FString* id);
	typedef			void							(__fastcall MessageBoxShowType)					(UIMessageBox* box);
	typedef			void							(__fastcall MessageBoxCloseType)				(UIMessageBox* box, bool isWait, bool isUnknown);
	typedef			void							(__fastcall MessageBoxDestructType)				(UIMessageBox* box);
	typedef			void*							(__fastcall GetLocalPlayerInfoType)				(int32_t index);
	typedef			void*							(__fastcall ToastDriverType)						();
	typedef			void							(__fastcall ToastEnqueueType)					(void* Driver, MK12UE::FText* Title, MK12UE::FText* Subtitle, bool bWithButtons, int32_t DurationFrames, uint8_t Priority,
		FMenuEntryCallback* CallbackA, FMenuEntryCallback* CallbackB, FMenuEntryCallback* CallbackC);
	typedef			void*							(__fastcall ReallocType)						(void* memory, size_t size, uint32_t alignment);
	typedef			void							(__fastcall PlayerInputUpdateType)				(FPlayerInput* input, void* sample);
	typedef			bool							(__fastcall PlayerInputPressedType)				(void* player, int32_t input, MK12UE::FString* id, uint32_t flags);
	// Game State
	typedef			__int64							(__fastcall FrameTickType)						();
	typedef			void*							(__fastcall GetModeManagerType)					(void* worldContext);
	typedef			bool							(__fastcall IsModeOnStackType)					(void* modeManager, void* modeClass);
	typedef			void*							(__fastcall GameModeOnlineClassType)				();
	// Settings Screen
	typedef			__int64							(__fastcall SettingsBuildTabsType)				(USettingsScreen* screen, bool isOnline);
	typedef			void							(__fastcall SettingsCopyTabsType)				(void* out, FSettingsTab* tabs, int32_t count, int32_t extraA, int32_t extraB);
	typedef			FMenuEntry*						(__fastcall MenuEntryConstructType)				(FMenuEntry* entry, const wchar_t* key, FMenuEntryCallback* onPick);
	typedef			FSettingsTab*					(__fastcall SettingsTabConstructType)				(FSettingsTab* tab, FMenuEntry* entry, int32_t order);
	typedef			void							(__fastcall SettingsTabDestructType)				(FSettingsTab* tab);
	typedef			void							(__fastcall GrowArrayType)						(void* array);
	typedef			void							(__fastcall StringReserveType)					(MK12UE::FString* string, int32_t count);
	typedef			void							(__fastcall SettingsRunType)						(void* screen, void* player, int64_t mode);
	typedef			MK12UE::FString*				(__fastcall SettingsVersionTextType)				();
	typedef			void							(__fastcall MemoryFreeType)						(void* memory);
	typedef			void							(__fastcall SettingsScreenStepType)				(USettingsScreen* screen);
	typedef			bool							(__fastcall SettingsFocusRowsType)				(USettingsScreen* screen, bool isFirst);
	typedef			__int64							(__fastcall FooterBuildType)					(USettingsScreen* screen, MK12UE::TArray<MK12UE::FText>* labels, void* focusedRow, bool narrate, MK12UE::TArray<uint8_t>* bits);
	typedef			MK12UE::FText*					(__fastcall PromptTextType)						(MK12UE::FText* out, uint32_t inputMask, MK12UE::FText* label);
	typedef			void							(__fastcall SettingsPageSetupType)				(USettingsScreen* screen, void* player, int64_t mode);
	typedef			void							(__fastcall PauseCollectEntriesType)			(void* source, void* player, MK12UE::TArray<FPauseEntry>* out);
	typedef			void							(__fastcall GrowPauseEntriesType)				(MK12UE::TArray<FPauseEntry>* array, int32_t oldCount);
	typedef			void*							(__fastcall GameAllocType)						(size_t size);
	typedef			void*							(__fastcall PanelHolderConstructType)			(void* memory, void* object);
	typedef			void*							(__fastcall TransientPackageType)				();
	typedef			int32_t							(__fastcall PauseSelectedIndexType)				(void* menuList, int32_t player);
	typedef			void							(__fastcall PauseCloseType)						(void* pause);
	typedef			uint8_t*						(__fastcall FloydSetLevelType)					(uint8_t* AI, uint8_t level);
	// Engine objects
	typedef			void*							(__fastcall StaticFindObjectType)				(void* Class, void* outer, const wchar_t* name, bool isExactClass);
	typedef			void*							(__fastcall StaticLoadObjectType)				(void* Class, void* outer, const wchar_t* name, const wchar_t* fileName, uint32_t loadFlags, void* sandbox, bool isAllowReconciliation, void* instancingContext);
	typedef			void*							(__fastcall StaticConstructObjectType)			(MK12UE::FConstructObjectParams* params);
	typedef			bool							(__fastcall IsModeOnTopType)					(void* modeManager, void* modeClass);
	typedef			FScriptRecord*					(__fastcall FindScriptType)						(uint32_t nameHash);
	typedef			char							(__fastcall TowersSetupType)					(void* tacoSchedule);
	typedef			int32_t							(__fastcall GetFloydVictoriesType)				(void* profile);
	typedef			void*							(__fastcall GetStatsContainerType)				(void* profile);
	typedef			uint32_t						(__fastcall GetProfileStatType)					(void* stats, uint8_t scopeMask, int32_t statId);
	typedef			uint64_t						(__fastcall GetProfileStatBitsType)				(void* stats, uint8_t scopeMask, int32_t statId);
	typedef			uint32_t						(__fastcall FloydProfileHashType)				(void** profile);
	// Window focus
	typedef			void							(__fastcall FocusLostStepType)					();
	typedef			void							(__fastcall FocusLostPauseType)					(void* mode);
	typedef			bool							(__fastcall BootScreenWaitType)					(int32_t firstBootFrames, int32_t frames, int32_t counter);
	typedef			bool							(__fastcall PlayMovieType)						(const wchar_t* name, int32_t A, int32_t B, int32_t C, int32_t D, void* out);
	typedef			bool							(__fastcall CommandLineParamType)				(const wchar_t* commandLine, const wchar_t* param);
	// Engine config
	typedef			void							(__fastcall InitializeConfigSystemType)			();
	typedef			bool							(__fastcall LoadFileToStringType)				(MK12UE::FString* out, const wchar_t* fileName, uint8_t verifyFlags, uint32_t readFlags);
	// Announcer
	typedef			__int64							(__fastcall AnnouncerRerollType)					(void* audioSettings);
	typedef			__int64*						(__fastcall FightStartupType)						(void* mode);
	typedef			__int64							(__fastcall AnnouncerSetterType)					(void* audioSettings, MK12UE::FString* itemId);
	typedef			void							(__fastcall ApplyAnnouncerType)					(uint64_t key, uint64_t* itemName, bool isUnknown);
	typedef			uint64_t*						(__fastcall EngineNameConstructType)				(uint64_t* out, const wchar_t* text, int32_t findType);
	typedef			void*							(__fastcall GetCurrentMissionType)				(void* worldContext);
	typedef			void*							(__fastcall GetMissionGameInfoType)				(void* mission);
	typedef			void*							(__fastcall GetTeamType)							(void* gameInfo, int32_t team);
	typedef			void*							(__fastcall GetTeamDefinitionsType)				(void* team);
	typedef			void*							(__fastcall MapModeGetProfileType)				(void* mapMode, int32_t index, bool isLocal);
	// Paks
	typedef			__int64							(__fastcall PakMountType)						(void* pakPlatformFile, const wchar_t* pakFilename, uint32_t pakOrder, const wchar_t* mountPath, bool loadIndex);
	// ReCreated
	namespace Remake {
		uint64_t	__fastcall	FNameInfoToWString(MK12UE::FNameInfoStruct* FNameInfo, char* Destination); // Common between 1 & 2
		uint64_t	__fastcall	FNameObjectToWStringCommon(MK12UE::FName* Name, char* Destination); // Common between all
		uint64_t	__fastcall	FNameInfoToWStringNoId(MK12UE::FNameInfoStruct* FNameInfo, char* Destination); // 1
		uint64_t	__fastcall	FNameInfoToWStringWithId(MK12UE::FNameInfoStruct* FNameInfo, char* Destination); // 2
		uint64_t	__fastcall	FNameObjectToWString(MK12UE::FName* Name, char* Destination); // 3 // Used for Proxy
		bool		__fastcall	GetArgBoolByNameWrapper(uint64_t* thisPtr, wchar_t* ArgName);
		bool		__fastcall	GetArgBoolByName(uint64_t* thisPtr, wchar_t* ArgName);

		namespace SecretFight {
			void PrintCharacterRequirements(FCharacterRequirementConditionHelper*);
			void PrintCharTypeRequirement(Enums::EFighterStatCheckMode&);
			void PrintComparisonType(Enums::EComparisonType&);
			void PrintRoundType(Enums::EFightingStatRoundToCheck&);

			void PrintFGStatID(Enums::FGStatID&);

			void PrintTypedConditions(FLadderSecretFightCondition_FightingStatCondition*);
			void PrintTypedConditions(FLadderSecretFightCondition_MultiFightingStatCondition*);
			void PrintTypedConditions(FLadderSecretFightCondition_ProfileStatCondition*);
			void PrintTypedConditions(FLadderSecretFightCondition_MoveTraceConditions*);
			//void PrintTypedConditions(FLadderSecretFightCondition_LadderLevelCondition*);
		}
	}

	// externs
	extern FNameToWStrType*								FNameToWStr;
	extern InitializeNameTableType*						InitializeNameTable;
	extern uint64_t*									ReadFNameToWStrNoIdStart;
	extern uint64_t*									ReadFNameToWStrWithIdStart;
	extern uint64_t*									ReadFNameToWStrCommonStart;

	extern GetEndpointKeyValueType*						GetEndpointKeyValue;
	extern SetupSecretFightConditionsType*				SetupSecretFightConditions;
	extern GenerateFloydCluesFromHashType*				GenerateFloydCluesFromHash;
	extern CustomCityHashType*							CustomCityHash;
	extern UpdateTacoScheduleType*						UpdateTacoSchedule;
	extern MKWScanfType*								MKWScanf;
	extern GetNRSClientVersionType*						GetNRSClientVersion;
	extern GetBuildVersionType*							GetBuildVersion;
	extern GetBuildDateType*							GetBuildDate;
	extern GetChangelistType*							GetChangelist;
	extern CurlSetOptType*								CurlSetOpt;
	extern CurlMultiAddHandleType*						CurlMultiAddHandle;
	extern CurlMultiInfoReadType*						CurlMultiInfoRead;
	extern TextFromStringType*							TextFromString;
	extern FindTextType*								FindText;
	extern MessageBoxConstructType*						MessageBoxConstruct;
	extern MessageBoxSetTitleType*						MessageBoxSetTitle;
	extern MessageBoxAddButtonType*						MessageBoxAddButton;
	extern MessageBoxShowType*							MessageBoxShow;
	extern MessageBoxCloseType*							MessageBoxClose;
	extern MessageBoxDestructType*						MessageBoxDestruct;
	extern PlayerInputPressedType*						PlayerInputPressed;
	extern PlayerInputUpdateType*						PlayerInputUpdate;
	extern ToastDriverType*								ToastDriver;
	extern ToastEnqueueType*							ToastEnqueue;
	extern ReallocType*									Realloc;
	extern GetLocalPlayerInfoType*						GetLocalPlayerInfo;
	extern FMessageBoxCallbackParts						MessageBoxCallback;
	extern uint32_t										LocalPlayerInfoPlayerOffset; // 0x38
	extern FrameTickType*								FrameTick;
	extern GetModeManagerType*							GetModeManager;
	extern IsModeOnStackType*							IsModeOnStack;
	extern GameModeOnlineClassType*						GameModeOnlineClass;
	extern SettingsBuildTabsType*						SettingsBuildTabs;
	extern SettingsCopyTabsType*						SettingsCopyTabs;
	extern MenuEntryConstructType*						MenuEntryConstruct;
	extern SettingsTabConstructType*					SettingsTabConstruct;
	extern SettingsTabDestructType*						SettingsTabDestruct;
	extern GrowArrayType*								GrowArray;
	extern StringReserveType*							StringReserve;
	extern MemoryFreeType*								MemoryFree;
	extern SettingsScreenStepType*						SettingsUnfocusRow;
	extern SettingsScreenStepType*						SettingsShowPage;
	extern SettingsScreenStepType*						SettingsRefreshFooter;
	extern SettingsFocusRowsType*						SettingsFocusRows;
	extern FooterBuildType*								FooterBuild;
	extern PromptTextType*								PromptText;
	extern SettingsPageSetupType*						PausePanelPageSetup;
	extern PauseCollectEntriesType*						PauseCollectEntries;
	extern GrowPauseEntriesType*						GrowPauseEntries;
	extern GameAllocType*								GameAlloc;
	extern PanelHolderConstructType*					PanelHolderConstruct;
	extern TransientPackageType*						TransientPackage;
	extern StaticFindObjectType*						StaticFindObject;
	extern StaticLoadObjectType*						StaticLoadObject;
	extern StaticConstructObjectType*					StaticConstructObject;
	extern PauseSelectedIndexType*						PauseSelectedIndex;
	extern PauseCloseType*								PauseClose;
	extern FloydSetLevelType*							FloydSetLevel;
	FSettingsOption*									FindStaticOption(const wchar_t* key, int32_t type);
	extern void*										ObjectArray;
	bool												KeepLoaded(void* object);
	int													FindVirtuals(void* function, void*** slots, int max);
	extern SettingsVersionTextType*						SettingsVersionText;
	extern SettingsRunType*								SettingsRun;
	extern SettingsCopyTabsType*						MainMenuCopyTabs;
	extern PakMountType*								PakMount;
	extern IsModeOnTopType*								IsModeOnTop;
	extern FindScriptType*								FindScript;
	extern TowersSetupType*								TowersSetup;
	extern GetFloydVictoriesType*						GetFloydVictories;
	extern GetStatsContainerType*						GetStatsContainer;
	extern GetProfileStatType*							GetProfileStat;
	extern GetProfileStatBitsType*						GetProfileStatBits;
	extern FloydProfileHashType*						FloydProfileHash;
	extern FocusLostStepType*							FocusLostStep;
	extern FocusLostPauseType*							FocusLostPause;
	extern BootScreenWaitType*							BootScreenWait;
	extern PlayMovieType*								PlayMovie;
	extern CommandLineParamType*						CommandLineParam;
	extern InitializeConfigSystemType*					InitializeConfigSystem;
	extern LoadFileToStringType*						LoadFileToString;
	extern AnnouncerRerollType*							AnnouncerReroll;
	extern AnnouncerSetterType*							AnnouncerSetter;
	extern FightStartupType*							FightStartup;
	extern ApplyAnnouncerType*							ApplyAnnouncer;
	extern EngineNameConstructType*						EngineNameConstruct;
	extern GetCurrentMissionType*						GetCurrentMission;
	extern GetMissionGameInfoType*						GetMissionGameInfo;
	extern GetTeamType*									GetTeam;
	extern GetTeamDefinitionsType*						GetTeamDefinitions;
	constexpr uint8_t									ProfileStatScope = 2;
	constexpr uint8_t									ProfileStatBitsScope = 8;
	extern uint32_t										StatSetSlot; // 0x60 / 8
	typedef			void								(__fastcall StatSetType)						(void* stat, uint64_t value);
	bool												SetProfileStatLocal(void* stats, uint8_t scopeMask, int32_t statId, uint64_t value);
	extern uint32_t										MapModeTacoScheduleOffset; // 0x368
	extern uint32_t										MapModeGetProfileSlot; // 0x2D0 / 8
	void*												MapModeGetProfile(void* mapMode);
	extern FindTextType*								FindTextPlatform;

}