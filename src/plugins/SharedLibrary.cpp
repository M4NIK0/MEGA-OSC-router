/*
** NYANIKO PROJECT, 2026
** SharedLibrary.cpp
** File description:
** MEGA-OSC-router
*/

#ifdef _WIN32
#include <windows.h>
#else
#include <dlfcn.h>
#endif

#include "SharedLibrary.hpp"

#include <stdexcept>
#include <string>

SharedLibrary::SharedLibrary(const std::filesystem::path &path)
{
#ifdef _WIN32
    this->_handle = LoadLibraryW(path.c_str());
    if (!this->_handle)
        throw std::runtime_error("LoadLibrary failed with error " +
                                 std::to_string(GetLastError()));
#else
    this->_handle = dlopen(path.c_str(), RTLD_NOW | RTLD_LOCAL);
    if (!this->_handle)
        throw std::runtime_error(dlerror());
#endif
}

SharedLibrary::~SharedLibrary()
{
#ifdef _WIN32
    FreeLibrary(static_cast<HMODULE>(this->_handle));
#else
    dlclose(this->_handle);
#endif
}

void *SharedLibrary::getSymbol(const char *name) const
{
#ifdef _WIN32
    void *symbol = reinterpret_cast<void *>(
        GetProcAddress(static_cast<HMODULE>(this->_handle), name));
#else
    void *symbol = dlsym(this->_handle, name);
#endif
    if (!symbol)
        throw std::runtime_error(std::string("missing symbol ") + name + " (is MEGA_OSC_PLUGIN used?)");
    return symbol;
}
