#pragma once

#if BUILD_VST
#include "plugin-bindings/aeffguieditor.h"
#else
#include "plugin-bindings/plugguieditor.h"
#endif
#ifndef BUILD_VST
#include "fp_plugclass.h"
#include "fp_cplug.h"
#endif
//#include "vstgui.h"

using namespace VSTGUI;

//#include "../resource.h"

//#include "lib/platform/platform_win32.h"