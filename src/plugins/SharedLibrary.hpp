/*
** NYANIKO PROJECT, 2026
** SharedLibrary.hpp
** File description:
** MEGA-OSC-router
*/

#pragma once

#include <filesystem>

// Owns a dynamically loaded library (.so / .dll / .dylib)
class SharedLibrary
{
    public:
        explicit SharedLibrary(const std::filesystem::path &path);
        ~SharedLibrary();

        SharedLibrary(const SharedLibrary &) = delete;
        SharedLibrary &operator=(const SharedLibrary &) = delete;

        template <typename Function>
        Function *get(const char *name) const
        {
            return reinterpret_cast<Function *>(this->getSymbol(name));
        }

    private:
        void *_handle;

        void *getSymbol(const char *name) const;
};
