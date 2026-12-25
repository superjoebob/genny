#pragma once
#include <string>

// Returns the directory containing Genny's runtime resources (PNG files,
// presets.gnb, ...). The result is cached.
std::string gennyGetResourceDir();

// Resolves a Windows resource id (see Genny/resource.h) to a file name
// relative to the resource directory, or nullptr if unknown.
const char* gennyResourceFilename(int id);

// Loads a resource into a heap allocated buffer owned by the caller.
bool gennyLoadResource(int id, char** outData, int* outSize);
