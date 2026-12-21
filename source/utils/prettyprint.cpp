#include "prettyprint.h"

namespace PrintGate {
	static thread_local bool	bFileOnly	= false;
	static thread_local int		always		= 0;
	static int					errors		= 0;
	static int					warnings	= 0;

	void SetFileOnly(bool fileOnly)
	{
		bFileOnly = fileOnly;
	}

	bool ToConsole()
	{
		return !bFileOnly || always > 0;
	}

	int Errors()
	{
		return errors;
	}

	int Warnings()
	{
		return warnings;
	}
}

static void PrintLine(const char* const Format, va_list args)
{
	vfprintf(stdout, Format, args);
	ResetColors();
	printf("\n");
}

void printfColor(const char* color, const char* const Format, ...)
{
	SetColor(color);

	va_list args;
	va_start(args, Format);
	vfprintf(stdout, Format, args);
	va_end(args);

	ResetColors();
}

void printfColorNl(const char* color, const char* const Format, ...)
{
	SetColor(color);

	va_list args;
	va_start(args, Format);
	//vfprintf(stdout, Format, args);
	PrintLine(Format, args);
	va_end(args);

	//ResetColors();
	//printf("\n");
}

void printfErrorNl(const char* const Format, ...)
{
	PrintGate::errors++;
	SetColorError();

	va_list args;
	va_start(args, Format);
	PrintLine(Format, args);
	va_end(args);
}

void printfWarningNl(const char* const Format, ...)
{
	PrintGate::warnings++;
	SetColorWarning();

	va_list args;
	va_start(args, Format);
	PrintLine(Format, args);
	va_end(args);
}

void printfInfo(const char* const Format, ...)
{
	SetColorInfo();

	va_list args;
	va_start(args, Format);
	PrintLine(Format, args);
	va_end(args);
}

void printfInfo(Show show, const char* const Format, ...)
{
	PrintGate::always++;
	SetColorInfo();

	va_list args;
	va_start(args, Format);
	PrintLine(Format, args);
	va_end(args);

	PrintGate::always--;
}

void SetColor(const char* color)
{
	printf(color);
}