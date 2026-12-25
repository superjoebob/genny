// Linux VST2 plug-in entry point for Genny.
// Replaces the Windows DllMain from the VST SDK with a portable
// VSTPluginMain that initialises VSTGUI and locates the resource folder.

#include "public.sdk/source/vst2.x/audioeffect.h"
#include "lib/vstguiinit.h"
#include "lib/platform/platformfactory.h"
#include "lib/platform/linux/linuxfactory.h"

#include "GennyLinuxResources.h"

#include <dlfcn.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <string>
#include <unistd.h>

extern AudioEffect* createEffectInstance (audioMasterCallback audioMaster);

extern "C" __attribute__((visibility("default"))) AEffect* VSTPluginMain (audioMasterCallback audioMaster);

namespace {

void initVSTGUI ()
{
    static bool initialised = false;
    if (initialised)
        return;

    VSTGUI::init (nullptr);
    std::string resourcePath = gennyGetResourceDir ();
    if (auto* linuxFactory = VSTGUI::getPlatformFactory ().asLinuxFactory ())
    {
        if (!resourcePath.empty ())
        {
            linuxFactory->setResourcePath (resourcePath + "/");
            fprintf (stderr, "[Genny] resource path: %s\n", resourcePath.c_str ());
        }
        else
        {
            fprintf (stderr, "[Genny] WARNING: resource folder not found!\n");
        }
    }
    initialised = true;
}

} // namespace

extern "C" AEffect* VSTPluginMain (audioMasterCallback audioMaster)
{
    if (!audioMaster || !audioMaster (nullptr, audioMasterVersion, 0, 0, nullptr, 0.0f))
        return nullptr;

    initVSTGUI ();

    AudioEffect* effect = createEffectInstance (audioMaster);
    if (!effect)
        return nullptr;
    return effect->getAeffect ();
}
