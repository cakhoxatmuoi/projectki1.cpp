// Application.h
#ifndef APPLICATION_H
#define APPLICATION_H

#include <SDL.h>
#include <string>
#include <memory> // For std::unique_ptr
#include "DataManager.h"
#include "SdlWrappers.h" 

// --- A. UI State Struct (Replaces all global UI variables) ---
struct UIState {
    // Input state
    bool typingSearch = false;
    bool typingDay = false;
    bool typingMonth = false;
    std::string searchInput;
    std::string dayInput;
    std::string monthInput;
    
    // Date selection
    int selectedDay = 1;
    int selectedMonth = 1;
    int selectedYear = 2020;
    std::string selectedDate = "01/01/2020";

    // UI geometry (from your ui.c)
    SDL_Rect searchBox = {385, 120, 300, 30};
    SDL_Rect dayBox = {385, 200, 80, 30};
    SDL_Rect monthBox = {510, 200, 80, 30};
    SDL_Rect yearBox = {635, 200, 100, 30};
    SDL_Rect okButton = {675, 390, 60, 30}; 
    
    bool isInsideRect(int x, int y, SDL_Rect rect) const {
        return x >= rect.x && x <= rect.x + rect.w && y >= rect.y && y <= rect.y + rect.h;
    }
};

// --- B. The Main Application Class ---
class Application {
private:
    // 1. Core Resources (RAII Wrappers)
    SdlWindow window_ = nullptr;
    SdlRenderer renderer_ = nullptr;
    
    // 2. Data Manager
    DataManager dataManager_;
    
    // 3. Application State
    UIState uiState_;
    
    // 4. Resources
    SdlFont titleFont_ = nullptr;
    SdlFont defaultFont_ = nullptr;
    SdlFont tableFont_ = nullptr;
    
    // Map resources
    SdlTexture mapTexture_ = nullptr;
    SdlTexture maskTexture_ = nullptr;
    SDL_Surface* maskSurface_ptr = nullptr; // Raw pointer: must be freed manually or in destructor
    SDL_Rect mapRect_; 

    const CovidRecord* currentRecord_ = nullptr; // Points to the data we want to show
    
    // Dynamic State
    // std::string replaces selectedProvinceName[64]
    std::string selectedProvinceName_ = "Chưa chọn tỉnh"; 
    std::string hoveredProvinceName_;
    SDL_Rect hoverRect_ = {0, 0, 0, 0};
    
    // Graph Texture
    SdlTexture graphTexture_ = nullptr;

    // Core Methods
    void handleEvents();
    void render();
    
    // These are private because only the Application class calls them
    void renderText(const std::string& text, TTF_Font* font, SDL_Color color, const SDL_Rect& destRect, bool centered);
    void drawUI();
    void renderHover();
    void drawDataTable();
    void drawLegend();

    // Input/Map Logic (replacing external C functions)
    void handleMouseClick(int x, int y);
    void handleTextInput(const SDL_Event *event);
    void handleKeyDown(const SDL_Event *event);
    void updateHoveredProvince(int x, int y);
    void selectProvinceByClick(int x, int y);
    void confirmDateSelection();
    void drawDataTable();
    void searchProvinceByName();
    void updateGraphTexture();

    int mapValueToY(int value, int maxValue, int height);
    
public:
    Application(int w, int h);
    ~Application(); // Destructor for manual cleanup (e.g., maskSurface_ptr)
    void run(); 
};

#endif // APPLICATION_H