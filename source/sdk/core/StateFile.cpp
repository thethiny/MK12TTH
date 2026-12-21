#include "StateFile.h"

#include "ModFiles.h"

namespace StateFile {
	const char* FileName()
	{
		return ModFiles::State();
	}
}
