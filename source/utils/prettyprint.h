#pragma once
#include <string>
#include <cstdarg>

void printfColor(const char* color, const char* const Format, ...);
void printfColorNl(const char* color, const char* const Format, ...);
void printfErrorNl(const char* const Format, ...);
void printfWarningNl(const char* const Format, ...);
void SetColor(const char* color);

enum class Show {
	Always, // Also during a quiet setup
};
void printfInfo(const char* const Format, ...);
void printfInfo(Show show, const char* const Format, ...);

// Setup on the default log level goes to the log file only
namespace PrintGate {
	void SetFileOnly(bool fileOnly);
	bool ToConsole();
	int Errors();
	int Warnings();
}

#ifndef COLORPRINT
#define COLORPRINT
#define printfRed(Format, ...) printfColor("\x1b[31m", Format, ##__VA_ARGS__)
#define printfGreen(Format, ...) printfColor("\x1b[32m", Format, ##__VA_ARGS__)
#define printfYellow(Format, ...) printfColor("\x1b[33m", Format, ##__VA_ARGS__)
#define printfBlue(Format, ...) printfColor("\x1b[34m", Format, ##__VA_ARGS__)
#define printfCyan(Format, ...) printfColor("\x1b[36m", Format, ##__VA_ARGS__)
#define printfError(Format, ...) printfErrorNl(Format, ##__VA_ARGS__)
#define printfSuccess(Format, ...) printfColorNl("\x1b[42m\x1b[30m", Format, ##__VA_ARGS__)
#define printfWarning(Format, ...) printfWarningNl(Format, ##__VA_ARGS__)
//#define printfInfo(Format, ...) printfColorNl("\x1b[46m\x1b[30m", Format, ##__VA_ARGS__)

#define SetColorRed() SetColor("\x1b[31m")
#define SetColorGreen() SetColor("\x1b[32m")
#define SetColorYellow() SetColor("\x1b[33m")
#define SetColorBlue() SetColor("\x1b[34m")
#define SetColorCyan() SetColor("\x1b[36m")
#define SetColorError() SetColor("\x1b[41m")
#define SetColorSuccess() SetColor("\x1b[42m\x1b[30m")
#define SetColorWarning() SetColor("\x1b[43m\x1b[30m")
#define SetColorInfo() SetColor("\x1b[46m\x1b[30m")
#define ResetColors() SetColor("\033[0m")
#endif