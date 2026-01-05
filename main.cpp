// main.cpp

#include "Application.h"
#include "SdlWrappers.h" 
#include <iostream>

int main(int argc, char* argv[]) {
    try {
        // 1. Global SDL/TTF Init (RAII)
        SdlInitializer init(SDL_INIT_VIDEO);
        
        // 2. Create and Run the Application
        Application app(1280, 600); // Your initial window size
        app.run();
        
    } catch (const std::exception& e) {
        std::cerr << "Chương trình dừng vì lỗi: " << e.what() << std::endl;
        return 1;
    }
    return 0;
}