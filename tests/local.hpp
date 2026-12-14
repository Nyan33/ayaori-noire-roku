// SPDX-License-Identifier: AGPL-3.0-only
#pragma once
#include <filesystem>
#include <stdexcept>
#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#else
#include <dlfcn.h>
#endif
namespace demo {
class LocalModule {
#ifdef _WIN32
    HMODULE h;
#else
    void* h;
#endif
public:
    // Only the fresh, local CMake test artifact; not a discovery mechanism.
    explicit LocalModule(const std::filesystem::path& path) {
        namespace fs=std::filesystem;
        if(!path.is_absolute()||fs::is_symlink(path)||!fs::is_regular_file(path))throw std::runtime_error("local module path");
#ifdef _WIN32
        h=LoadLibraryExW(path.c_str(),nullptr,LOAD_LIBRARY_SEARCH_APPLICATION_DIR|LOAD_LIBRARY_SEARCH_SYSTEM32);
#else
        h=dlopen(path.c_str(),RTLD_LOCAL|RTLD_NOW);
#endif
        if(!h)throw std::runtime_error("local module open failed");
    }
    LocalModule(const LocalModule&)=delete;
    ~LocalModule(){
#ifdef _WIN32
        FreeLibrary(h);
#else
        dlclose(h);
#endif
    }
    template<class T>T find(const char* name){
#ifdef _WIN32
        auto address=GetProcAddress(h,name);
#else
        auto address=dlsym(h,name);
#endif
        if(!address)throw std::runtime_error("missing module entry");
        return reinterpret_cast<T>(address);
    }
};
}
