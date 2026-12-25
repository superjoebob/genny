// Minimal <windows.h> compatibility shim for building Genny on Linux.
// It only provides the Windows types/macros that the portable parts of the
// code base still mention. It intentionally does NOT define WIN32.
#pragma once
#define _GENNY_COMPAT_WINDOWS_H 1

#include <stdint.h>
#include <stddef.h>
#include <stdlib.h>
#include <string.h>
#include <stdio.h>
#include <math.h>
#include <limits.h>
#include <time.h>
#include <sys/stat.h>

#ifdef __cplusplus
#include <algorithm>
#include <limits>
#include <string>
#include <thread>
#include <chrono>
using std::min;
using std::max;
extern "C" {
#endif

typedef void* HANDLE;
typedef void* HGLOBAL;
typedef void* HLOCAL;
typedef void* HWND;
typedef void* HMODULE;
typedef void* HINSTANCE;
typedef void* HMENU;
typedef void* HICON;
typedef void* HBITMAP;
typedef void* HDC;
typedef void* HRSRC;
typedef void* LPVOID;
typedef const void* LPCVOID;
typedef char* LPSTR;
typedef const char* LPCSTR;
typedef char* LPTSTR;
typedef const char* LPCTSTR;
typedef wchar_t* LPWSTR;
typedef const wchar_t* LPCWSTR;
typedef unsigned char BYTE;
typedef unsigned short WORD;
typedef uint32_t DWORD;
typedef int BOOL;
typedef unsigned int UINT;
typedef intptr_t INT_PTR;
typedef uintptr_t UINT_PTR;
typedef intptr_t LPARAM;
typedef uintptr_t WPARAM;
typedef intptr_t LRESULT;
typedef unsigned short ATOM;
typedef long LONG;
typedef unsigned long ULONG;
typedef unsigned char UCHAR;
typedef float FLOAT;
typedef double DOUBLE;
typedef intptr_t INT;
typedef uintptr_t UINT_PTR;
typedef intptr_t LONG_PTR;
typedef uintptr_t ULONG_PTR;
typedef void* FARPROC;
typedef void* PROC;
typedef uint32_t COLORREF;
typedef uint32_t LCID;
typedef uint32_t ACCESS_MASK;

typedef struct tagPOINT { long x; long y; } POINT;
typedef struct tagRECT { long left; long top; long right; long bottom; } RECT;
typedef struct tagSIZE { long cx; long cy; } SIZE;
typedef struct HWND__* HWND_;
typedef struct HINSTANCE__* HINSTANCE_;

#ifndef TRUE
#define TRUE 1
#endif
#ifndef FALSE
#define FALSE 0
#endif
#ifndef MAX_PATH
#define MAX_PATH 260
#endif
#ifndef CALLBACK
#define CALLBACK
#endif
#ifndef WINAPI
#define WINAPI
#endif
#ifndef APIENTRY
#define APIENTRY
#endif
#ifndef CONST
#define CONST const
#endif
#ifndef IN
#define IN
#endif
#ifndef OUT
#define OUT
#endif
#ifndef MB_OK
#define MB_OK 0x00000000L
#endif
#ifndef MB_ICONEXCLAMATION
#define MB_ICONEXCLAMATION 0x00000030L
#endif
#ifndef IDOK
#define IDOK 1
#endif
#ifndef IDCANCEL
#define IDCANCEL 2
#endif

typedef struct _MEMORY_BASIC_INFORMATION
{
    void* BaseAddress;
    void* AllocationBase;
    DWORD AllocationProtect;
    size_t RegionSize;
    DWORD State;
    DWORD Protect;
    DWORD Type;
} MEMORY_BASIC_INFORMATION, *PMEMORY_BASIC_INFORMATION;

typedef struct HDC__* HDC_;
typedef struct HFONT__* HFONT;
typedef struct HBRUSH__* HBRUSH;
typedef struct HMENU__* HMENU_;
typedef struct HICON__* HICON_;

/* Non-standard Windows helpers still used by the sources. */
static inline char* itoa(int value, char* str, int base)
{
    if (!str) return str;
    if (base == 10)
        sprintf(str, "%d", value);
    else if (base == 16)
        sprintf(str, "%x", (unsigned int)value);
    else
        sprintf(str, "%d", value);
    return str;
}

static inline char* _itoa(int value, char* str, int radix) { return itoa(value, str, radix); }

static inline int MessageBoxA(HWND hwnd, LPCSTR text, LPCSTR caption, UINT type)
{
    (void)hwnd; (void)type;
    fprintf(stderr, "[Genny] %s: %s\n", caption ? caption : "", text ? text : "");
    return IDOK;
}

static const int FromMIDI_Max = 1 << 30;
static const int FromMIDI_Half = FromMIDI_Max >> 1;
static const float FromMIDI_Div = 1.0f / FromMIDI_Max;
static inline int TranslateMidi(int Value, int Min, int Max)
{
    return Min + (int)(Value * FromMIDI_Div * (Max - Min));
}

static inline DWORD GetTickCount(void)
{
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (DWORD)(ts.tv_sec * 1000ULL + ts.tv_nsec / 1000000ULL);
}

static inline int _wmkdir(const wchar_t* path)
{
    if (!path) return -1;
    char buf[4096];
    size_t n = wcstombs(buf, path, sizeof(buf) - 1);
    if (n == (size_t)-1) return -1;
    buf[n] = 0;
    if (mkdir(buf, 0755) == 0) return 0;
    return -1;
}

static inline void Sleep(DWORD ms)
{
    struct timespec ts;
    ts.tv_sec = ms / 1000;
    ts.tv_nsec = (ms % 1000) * 1000000L;
    nanosleep(&ts, NULL);
}

#ifdef __cplusplus
} // extern "C"
#endif
