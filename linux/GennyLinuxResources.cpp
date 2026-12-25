#include "GennyLinuxResources.h"

#include "GennyResourceMap.inc"

#include <dlfcn.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include <vector>

namespace {

bool dirExists (const std::string& path)
{
    return !path.empty () && access (path.c_str (), R_OK | X_OK) == 0;
}

std::string detectResourceDir ()
{
    if (const char* env = getenv ("GENNY_RESOURCE_PATH"))
    {
        if (dirExists (env))
            return env;
    }

    Dl_info info;
    if (dladdr (reinterpret_cast<void*> (&detectResourceDir), &info) && info.dli_fname)
    {
        char resolved[PATH_MAX];
        std::string soPath = realpath (info.dli_fname, resolved) ? resolved : info.dli_fname;
        auto slash = soPath.find_last_of ('/');
        std::string dir = slash == std::string::npos ? "." : soPath.substr (0, slash);

        const char* candidates[] = {
            "/res",
            "/../res",
            "/../share/genny",
            "/../share/genny/res",
            "/Resources"
        };
        for (const char* c : candidates)
        {
            std::string p = dir + c;
            if (dirExists (p))
                return p;
        }
    }

    const char* fallbacks[] = {"/usr/share/genny", "/usr/local/share/genny"};
    for (const char* f : fallbacks)
        if (dirExists (f))
            return f;

    return "";
}

} // namespace

std::string gennyGetResourceDir ()
{
    static std::string cached = detectResourceDir ();
    return cached;
}

const char* gennyResourceFilename (int id)
{
    for (const auto& e : kGennyResourceMap)
    {
        if (e.id == id)
            return e.file;
    }
    return nullptr;
}

bool gennyLoadResource (int id, char** outData, int* outSize)
{
    *outData = nullptr;
    *outSize = 0;

    const char* file = gennyResourceFilename (id);
    if (!file)
    {
        fprintf (stderr, "[Genny] unknown resource id %d\n", id);
        return false;
    }

    std::string path = gennyGetResourceDir ();
    if (!path.empty ())
        path += "/";
    path += file;

    FILE* fp = fopen (path.c_str (), "rb");
    if (!fp)
    {
        fprintf (stderr, "[Genny] cannot open resource %s\n", path.c_str ());
        return false;
    }

    fseek (fp, 0, SEEK_END);
    long size = ftell (fp);
    fseek (fp, 0, SEEK_SET);
    if (size <= 0)
    {
        fclose (fp);
        return false;
    }

    char* buf = static_cast<char*> (malloc (static_cast<size_t> (size)));
    if (!buf)
    {
        fclose (fp);
        return false;
    }

    size_t got = fread (buf, 1, static_cast<size_t> (size), fp);
    fclose (fp);
    if (got != static_cast<size_t> (size))
    {
        free (buf);
        return false;
    }

    *outData = buf;
    *outSize = static_cast<int> (size);
    return true;
}
