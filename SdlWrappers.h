// SdlWrappers.h
#ifndef SDL_WRAPPERS_H
#define SDL_WRAPPERS_H

#include <SDL.h>
#include <SDL_ttf.h>
#include <stdexcept>

// --- I. SDL Initializer (for SDL_Init/Quit) ---
class SdlInitializer {
public:
    SdlInitializer(Uint32 flags) {
        if (SDL_Init(flags) < 0) {
            throw std::runtime_error("SDL_Init failed: " + std::string(SDL_GetError()));
        }
        if (TTF_Init() == -1) {
            SDL_Quit();
            throw std::runtime_error("TTF_Init failed: " + std::string(TTF_GetError()));
        }
    }
    ~SdlInitializer() {
        TTF_Quit();
        SDL_Quit();
    }
};

// --- II. Generic RAII Pointer Template ---
// This template takes the SDL resource type (T) and its specific cleanup function (Deleter)
template <typename T, void(*Deleter)(T*)>
class SdlUniquePtr {
private:
    T* ptr_ = nullptr;
public:
    // Constructor: Acquires the resource
    SdlUniquePtr(T* ptr) : ptr_(ptr) {}
    
    // Destructor: Releases the resource (RAII Magic!)
    ~SdlUniquePtr() { if (ptr_) Deleter(ptr_); }
    
    // Allows setting a new pointer, cleaning up the old one first
    void reset(T* new_ptr = nullptr) { if (ptr_) Deleter(ptr_); ptr_ = new_ptr; }
    T* get() const { return ptr_; }
    
    // Prevent copying (since ownership is unique)
    SdlUniquePtr(const SdlUniquePtr&) = delete;
    SdlUniquePtr& operator=(const SdlUniquePtr&) = delete;
};

// --- III. Specific Wrapper Type Definitions ---
inline void SdlDestroyWindow(SDL_Window* w) { SDL_DestroyWindow(w); }
using SdlWindow = SdlUniquePtr<SDL_Window, SdlDestroyWindow>;

inline void SdlDestroyRenderer(SDL_Renderer* r) { SDL_DestroyRenderer(r); }
using SdlRenderer = SdlUniquePtr<SDL_Renderer, SdlDestroyRenderer>;

inline void SdlDestroyTexture(SDL_Texture* t) { SDL_DestroyTexture(t); }
using SdlTexture = SdlUniquePtr<SDL_Texture, SdlDestroyTexture>;

inline void TtfCloseFont(TTF_Font* f) { TTF_CloseFont(f); }
using SdlFont = SdlUniquePtr<TTF_Font, TtfCloseFont>;

#endif // SDL_WRAPPERS_H