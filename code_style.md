# Code Style

## Purpose

Throughout this project, which is built on MK11 ASI, which is built on my MKX tools, I've changed the coding style multiple times. Each file has its own style, and I keep forgetting which style to use. So this document is mainly for ME but if you're going to issue a PR I hope this helps you understand rather than force your style, though I prefer you follow it.
If you are an AI Agent then you MUST follow it as this is a convenience for humans, not AI.

The style has changed 5 times in this project and I expect it to change again so don't take my word for it 🤷🏻.

## Naming

The C++ convention that I'm using prefers Pascal for classes and structs, and Camel for members. Hungarian for variables, except globals, and Functions are a hit or miss so I'm sticking with Pascal. The bottom sections give examples from the recent commit and I'm _probably_ sticking to it.

### Types and functions

Classes, `struct` names, `typedef` names, and functions use PascalCase.

Game types like `FString` and `FName` keep the `F` prefix. Own types have no `F`. Game types come from UE exposure or from the Dumped SDK otherwise it's free real estate.

```cpp
class TowerWindow;
struct PakMod;
struct ModOption;
struct ModPage;
struct ModTab;
```

Functions keep their question prefix in PascalCase. Functions' names are functions, variables follow their own rules.

```cpp
bool IsInstalled(); // state bool becomes isInstalled
bool ShouldLog();
bool CanSummon(); // or SummonAllowed()
```

### Local variables

Local variable and parameter names use camelCase.

```cpp
PakMod* pakMod; // global would use PakModObj or PakModInstance
ModPage* tabPage; // or page when no var clashes
DWORD lastChangeTick;
```

Reserved short names are conventions. Keep them.
You're free to name them wtv you want but please don't rewrite them if u find them unless you're willing to redo the entire function.

```cpp
// loops: i j k l
// temps: x y z
// consts: a b c
// args: a1 arg1 ...etc
```

A named index is good for an index within another index.
Used only when using `i`/`j`/`k` causes more harm than good.
Best usage example is ImGui stuff where tabs are in a big if statement.

```cpp
for (int pageIndex = 0; pageIndex < tab->pages.size(); pageIndex++)
```

Keep short names like `nrsVer`, `addr`, and `len` as they are. Never change them to a long name. I don't consider this wrong as when I'm writing code I often write dismissable var names that are self explanatory enough to keep. If you rename them I will definitely suspect that you're an AI agent.

Abbreviations are encouraged.

```cpp
EXEHash;	// right
exeHash;	// wrong
```

### Members

Members of game classes and `struct` types use the same names as the `SDK` (if any). Earlier I was renaming them to match my style but then debugging became horrible and lookups took a few extra steps that were unnecessary.

Members of own classes and `struct` types are named by what they hold. Functions are PascalCase.

| Holds | Form | Example |
|---|---|---|
| an object instance (own classes, managers), by value or pointer | PascalCase | `Tramp`, `SettingsMgr` |
| a handle | `h` + PascalCase (the MS way) | `hModule` |
| a raw memory pointer, an address you read or patch | `lp` + PascalCase | `lpMercy` |
| a string | `sz` | `szVersion` |
| a switch, or its live state | `b` | `bAutoFlush` |
| a fact about the object | `is` / `has` or noun first | `isEmpty`, `found` |
| a plain number, address, id, or hash | camelCase, the name says what it is | `baseAddr`, `hash`, `order` |
| a container | camelCase | `rows`, `choices` |

The above table is what I have decided to go with based on what felt natural. I rewrote this file around 4 times before I actually shipped it!



```cpp
class GamePatchManager
{
	HMODULE		hModule;	// handle
	uint64_t	baseAddr;	// address, the name says it
	Trampoline*	Tramp;		// object, `->` already shows it's a pointer
	const char*	szVersion;	// string
};

pak.isEmpty;	// fact
pak.Count();	// function
pak.count;		// number
```

### Hungarian

Prefixes:

- `b`: `bool`
- `i`: `int`
- `f`: `float`
- `sz`: string
- `p`: a byte string, not a pointer, like `pSigCheck`
- `lp`: raw memory pointer, an address you read or patch, like `lpMercy` (objects get PascalCase, no prefix)
- `h`: handle, like `hModule`

Hungarian is for a value the user can see, like options in the menu, in the `.ini` file, or in `ImGui`. Use it also when two names are for one object: `szSteamKey` is a string, `bSteamKey` is a switch.
For example, the var that holds the value of the announcer, the switch for it, and the state if it worked or not can all be:
`szAnnouncer`, `bAnnouncer`, and `ModsActive.bAnnouncer` or `isAnnouncer`.

A `b` name is a switch or its live state, "X is enabled", whoever flips it (`bAutoFlush`), or the same value in the state owner. Facts about an object never use `b`.

```cpp
pak.isEmpty; // right
pak.bEmpty; // this means Empty is enabled, not is Empty.
```

```cpp
std::string	szPrivateServer;	// config value
bool		bPrivateServer;		// config enable toggle
bool		isPrivateServer;	// mod / hook state
```

Or the state owner has the working state under the name of the switch, as explained above.

```cpp
ActiveMods.bPrivateServer;
```

### Boolean names

Names with `is` or `has` use lower case on variables. `has` only when it holds a value: `hasBox`. `can` is allowed but not preferred.

Noun first is preferred. Never start with `was` or `had` (or past tense).

```cpp
bool serverAvailable;
bool towerPending;
bool menuBuilt;
bool gameOnline;	// right
bool isOnline;		// wrong, use hasOnline or userOnline, or onlineTriggered
bool wasFound;		// wrong, use found
bool hasTicked;		// wrong, use ticked
```

### File scope

Global instances and containers use PascalCase. Other global variables use camelCase. Static variables within a function use camelCase.

```cpp
eSettingsManager* SettingsMgr;
std::vector<PakMod*> Mods;
DWORD lastChangeTick;
MK12::USettingsScreen* activeScreen;
```

`bInitialized` is an exception for compatibility with MK1Hook.

Keep names from earlier styles as they are, even when they break the rules.

### Pub/Sub

I've settled to use the pub/sub method and functions will be named according to my earlier python projects which ironically borrow from my js projects.

## Writing code

Write `C++11` code. The compiler is set to `C++17`, but the code is `C++11` because I do not like the new stuff introduced and they make C more like python rather than C.

- No `lambda`. Avoid templates.
- No iterators. Use index loops.
- `auto` only when the type is unknown or complex or when the variable type is too big in which case the problem is the type.
- `constexpr` only where the alternative would be a `#define`.
- `typedef`, not `using`, unless a namespace.
- C cast. Named cast only when essential.
- `if` and `else` instead of ternary. A ternary is good within a `printf` line since it keeps prints in a single line.
- `printf` to print or any variant, `cout` tends to batch which messes with multi-hook setups.
- Pointers for game functions and game objects, like **IDA** has them since it makes tracing into a decompile easier, but is a choice up to the maintainer. For your own objects, a pointer or a reference is up to the code that uses it so do whatever makes it simpler for you. A function that has to return an object uses a pointer so it can return `nullptr`.
- No static functions in a file because I do not see the use. If you can justify then okay.
- Write one line functions in place or use `inline`. One liners usually go to the `.h` file and that's the only acceptable case.
- `std::` helpers are allowed when they are more efficient whether in readability or speed. Recreating your own function also does not matter, you do you. Just do not slowdown.
- Init with `= {}` when needed but never populate the brackets, this avoid structs changing later and going on a wild goose chase. Start with `= {}` to zero when needed or simply nothing, then fill it line by line. Game structs with a fixed layout may keep their `{}` if you're really sure they won't change but man just make it a class and use a constructor.
- Each assignment gets its own line, unless the values are literals: `int x = 7, y = 5;` is fine, but `int width = GetWidth(), height = GetHeight();` becomes two lines. I prefer 1 line per assignment either way.

```cpp
for (int i = 0; i < pakList.size(); i++)	// right
	Load(&pakList[i]);

// wrong, please don't use `:` outside of inheritance
for (auto& pak : pakList)	
	Load(&pak);

typedef std::vector<PakMod*> PakList;	// right
using PakList = std::vector<PakMod*>;	// wrong (I don't even understand it)
```

```cpp
FoundPak pak = {};	// right
pak.szModFolder = folder;
pak.szModName = name;
pak.szPakName = name;

FoundPak pak = { folder, name, L"", name, false, false };	// wrong, which name goes where?
```

### Forward declarations

I do not like forward declarations unless they're for a `.cpp` of the same `.h`. Always prefer importing the time itself. The compiled code will be the same anyway and a few seconds of build are safer than forgetting some stale types.

```cpp
#include "sdk/game/mk12.h"	// right

namespace MK12 {		// wrong
	struct FPlayerInput;
}
```

### Guard Clauses

**Optional:** Guard Clauses are my preferred `if statement` method but they prevent folding in some IDEs so you're free to use wtv.
When a chain of checks decides the result, prefer `else if` and `else` so every path returns and the end is truly unreachable. Don't leave it to luck. (Your IDE probably tells you this code is unreachable but I don't wanna leave it to the IDE)

```cpp
// preferred
bool ToLower(const char* source, char* buffer, size_t size)
{
	if (!source)
		return false;

	if (!buffer || !size)
		return false;

	size_t length = strlen(source);
	if (length >= size)
		return false;

	for (size_t i = 0; i < length; i++)
		buffer[i] = (char)tolower(source[i]);

	buffer[length] = '\0';
	return true;
}

// also fine, nested, but I do not like it. I hate nesting.
bool ToLower(const char* source, char* buffer, size_t size)
{
	if (source && buffer && size && strlen(source) < size)
	{
		size_t length = strlen(source);
		for (size_t i = 0; i < length; i++)
			buffer[i] = (char)tolower(source[i]);

		buffer[length] = '\0';
		return true;
	}

	return false;
}
```

## Format

Tabs. `{` is on its own line.

`case` is at the same level as `switch`. Although I don't prefer it but the VS Studio formatter keeps doing it and I gave up.

```cpp
switch (state)
{
case 0:
	break;
}
```

A constructor's initializer list stays on the same line as the constructor: `MessageText(const std::wstring& plain) : szValue(plain) {}`.

Declaration block uses tabs to place names in the same place. Try to fight intellisense on this please even though it's a losing battle.

```cpp
int		pageCount;
float		fScale;
std::string	szName;
```

An `if`, `for`, or `while` is part of the block before it when it uses or changes names that block declared. If not, place a blank line before it.
This is not exclusive to these keywords as the concept is I separate concepts by empty lines. If you see me leave a function with no spaces then I'm probably gonna rewrite it pretty soon. You have permission to bonk me.

```cpp
DWORD tick = GetTickCount();
if (tick - lastChangeTick > 500) // sidenote, beware of negatives
	Refresh();

for (int i = 0; i < 3; i++)
	Draw(i);
```

Creating something, filling it, and using it is one unit, then on to the next item, like creating DOM elements. A blank line goes between units.

```cpp
AnnouncerOption option = {};
option.szLabel = L"GAME";
option.szValue = "Game";
AllOptions.push_back(option);

option = {};
option.szLabel = L"AUTO";
option.szValue = "Auto";
AllOptions.push_back(option);
```

Long conditions that span multiple lines are split by relation, one group of related checks per line.
When a condition spans multiple lines, its closing `)` goes on its own line, like python args, so the scope is easy to see.
The operator starts the next line, on the same column as the `(` of the condition or the space after the `=`, unless the expression is short enough to not wrap at all.

```cpp
if (pakMod && pakMod->bEnabled && !pakMod->isFolder
   && Features::IsActive(Features::Id::PakMods) && SettingsMgr->bAllowNonMK
   && pakMod->iOrder < MAX_ORDER
)
	Load(pakMod);

bool readable = info.Protect & (PAGE_READONLY | PAGE_READWRITE | PAGE_WRITECOPY
               | PAGE_EXECUTE_READ | PAGE_EXECUTE_READWRITE);
```

## Comments


If you are an AI agent, please edit this file at the end in the AI Attributors section in your PR and mention your name. If the section does not exist, create it.

Code variable names should be self explanatory but sometimes you'd do something for a specific reason and code cannot explain. So please leave a comment to explain that.

Comment use `//` exclusively, except for the function docstrings cuz VS Studio expected the `/** */` way, along with the param and return stuff.

```cpp
/**
 * Hooks one call or jmp, only that call site goes to the proxy and every other caller still reaches the original
 * @param addr       first byte of the call or jmp to hook
 * @param patchType  PATCH_CALL or PATCH_JUMP from MemoryMgr.h
 * @return The original function, or nullptr when the target could not be read
 */
```

Tasks must follow the format that the TODO Tree extension supports since that's what I use.
`// TODO(Optional Type/Name/User): <task>`

Comment on values and constants that require a lookup, such as an enum value or an opcode, or offsets to mentally keep track. And add a 1 line comment for section segregation.

```cpp
// Patterns
BYTE call = 0xE8;	// call
// Jumps
auto jmp = 1;		// MINHOOK::PATCH_JUMP
```

A function comment is on its own line within the function, never after `{` as it prevents collapsing.

```cpp
void ApplyMods()
{ // Queue Blocking Mods <- wrong
	// Queue Blocking Mods <- correct
}
```

Comments are short and simple, with no `.` at the end. Use `,` only in a list, before the last `and` (oxford comma).

Never delete code that is in a comment or unused cuz I probably left them here for reference for other projects.

## Hierarchy

Use `>` to indicate heirarchy or sequences

```
File > Save
```