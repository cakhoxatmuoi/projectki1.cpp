// Application.cpp (start of implementation)

#include "Application.h"
#include <SDL_image.h>
#include <iostream>
#include <algorithm> // For std::min, std::transform

// --- External C function needed for pixel lookup (must be implemented elsewhere) ---
extern "C" {
    Uint32 getPixel(SDL_Surface *surface, int x, int y);
}

// --- Application Constructor ---
// This takes over all initialization logic from your main.c
Application::Application(int w, int h): window_(nullptr), renderer_(nullptr), graphTexture_(nullptr) {
    try {
        // 1. Font Setup (uses SdlFont wrappers)
        titleFont_.reset(TTF_OpenFont("NotoSansRegular.ttf", 48));
        defaultFont_.reset(TTF_OpenFont("NotoSansRegular.ttf", 12));
        tableFont_.reset(TTF_OpenFont("NotoSansRegular.ttf", 20));
        
        if (!titleFont_.get() || !defaultFont_.get() || !tableFont_.get()) {
             throw std::runtime_error("Không thể mở font.");
        }

        // 2. Window and Renderer Setup (uses SdlWindow/SdlRenderer wrappers)
        SDL_Window* raw_window = SDL_CreateWindow("Bản đồ Việt Nam", 
            SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED, w, h, 
            SDL_WINDOW_SHOWN | SDL_WINDOW_RESIZABLE);
        if (!raw_window) throw std::runtime_error("Window creation failed: " + std::string(SDL_GetError()));
        window_.reset(raw_window); 

        SDL_Renderer* raw_renderer = SDL_CreateRenderer(window_.get(), -1, SDL_RENDERER_ACCELERATED);
        if (!raw_renderer) throw std::runtime_error("Renderer creation failed: " + std::string(SDL_GetError()));
        renderer_.reset(raw_renderer); 

        // 3. Load Data (uses DataManager)
        dataManager_.loadProvinceColors("province_colors2.txt");
        dataManager_.loadCovidData("dataCovid19.txt");
        
        // 4. Load Map Textures and Surface
        SDL_Surface* mapSurface = IMG_Load("map1.png");
        maskSurface_ptr = IMG_Load("map3.png"); // Kept as raw pointer for pixel lookup
        if (!mapSurface || !maskSurface_ptr) {
            throw std::runtime_error("Map image loading failed: " + std::string(IMG_GetError()));
        }

        mapTexture_.reset(SDL_CreateTextureFromSurface(renderer_.get(), mapSurface));
        // We need the maskSurface_ptr for pixel checks, so we use it to make a texture but keep the surface pointer
        maskTexture_.reset(SDL_CreateTextureFromSurface(renderer_.get(), maskSurface_ptr)); 
        SDL_FreeSurface(mapSurface); 

        // 5. Calculate Map Rect
        float zoomX = (float)w / 1045.0f;
        float zoomY = (float)h / 2046.0f;
        float zoom = std::min(zoomX, zoomY) * 0.7f;
        mapRect_ = {150, 120, (int)(1045 * zoom), (int)(2046 * zoom)};
        
    } catch (const std::exception& e) {
        std::cerr << "LỖI KHỞI TẠO ỨNG DỤNG: " << e.what() << std::endl;
        // Re-throw the error to terminate the program cleanly
        throw;
    }
}

void Application::handleTextInput (const SDL_Event *event) {
    std::string input(event->text.text);
    
    // Check which input field has focus
    if (uiState_.typingDay) {
        if (uiState_.dayInput.length() < 2 && std::all_of(input.begin(), input.end(), ::isdigit)) {
            uiState_.dayInput += input;
        }
    } else if (uiState_.typingMonth) {
        if (uiState_.monthInput.length() < 2 && std::all_of(input.begin(), input.end(), ::isdigit)) {
            uiState_.monthInput += input;
        }
    } else if (uiState_.typingSearch) {
        // Allow any characters for the search field
        if (uiState_.searchInput.length() + input.length() < 64) {
            uiState_.searchInput += input;
        }
    }
}

void Application::handleKeyDown(const SDL_Event *event) {
    if (event->key.keysym.sym == SDLK_BACKSPACE) {
        // Remove the last character from the focused input string
        if (uiState_.typingDay && !uiState_.dayInput.empty()) {
            uiState_.dayInput.pop_back();
        } else if (uiState_.typingMonth && !uiState_.monthInput.empty()) {
            uiState_.monthInput.pop_back();
        } else if (uiState_.typingSearch && !uiState_.searchInput.empty()) {
            uiState_.searchInput.pop_back();
        }
    } else if (event->key.keysym.sym == SDLK_RETURN || event->key.keysym.sym == SDLK_KP_ENTER) {
        // Execute search or date confirmation on Enter/Return key press
        if (uiState_.typingSearch) {
            searchProvinceByName(); 
        } else if (uiState_.typingDay || uiState_.typingMonth) {
            confirmDateSelection();
        }
        uiState_.typingSearch = uiState_.typingDay = uiState_.typingMonth = false;
    }
}

void Application::handleMouseClick(int x, int y) {
    // 1. Check for UI Box Interaction (Setting Focus)
    if (uiState_.isInsideRect(x, y, uiState_.searchBox)) {
        uiState_.typingSearch = true;
        uiState_.typingDay = false;
        uiState_.typingMonth = false;
    } else if (uiState_.isInsideRect(x, y, uiState_.dayBox)) {
        uiState_.typingDay = true;
        uiState_.typingMonth = false;
        uiState_.typingSearch = false;
    } else if (uiState_.isInsideRect(x, y, uiState_.monthBox)) {
        uiState_.typingMonth = true;
        uiState_.typingDay = false;
        uiState_.typingSearch = false;
    } 
    
    // 2. Check for Button Interaction (Action)
    else if (uiState_.isInsideRect(x, y, uiState_.okButton)) {
        confirmDateSelection(); // Will be implemented on Day 7/8
        // After clicking OK, we typically reset the input focus
        uiState_.typingDay = uiState_.typingMonth = uiState_.typingSearch = false;
    }

    // 3. Check for Map Interaction (Select Province)
    else if (uiState_.isInsideRect(x, y, mapRect_)) {
        selectProvinceByClick(x, y);
        // Map click usually resets focus too
        uiState_.typingDay = uiState_.typingMonth = uiState_.typingSearch = false;
    } 
    
    // 4. Clicked outside all interactive elements (Reset Focus)
    else {
        uiState_.typingDay = uiState_.typingMonth = uiState_.typingSearch = false;
    }
}

void Application::selectProvinceByClick(int x, int y) {
    if (!uiState_.isInsideRect(x, y, mapRect_) || !maskSurface_ptr) return;

    // 1. Calculate the scaled coordinates on the original mask image
    int originalX = (int)((x - mapRect_.x) * (float)maskSurface_ptr->w / mapRect_.w);
    int originalY = (int)((y - mapRect_.y) * (float)maskSurface_ptr->h / mapRect_.h);
    
    // Check bounds safety
    if (originalX < 0 || originalX >= maskSurface_ptr->w || 
        originalY < 0 || originalY >= maskSurface_ptr->h) {
        return; 
    }

    // 2. Get Pixel Color (using the C function)
    Uint32 pixelColor = getPixel(maskSurface_ptr, originalX, originalY); 
    
    Uint8 r, g, b, a;
    SDL_GetRGBA(pixelColor, maskSurface_ptr->format, &r, &g, &b, &a);

    // 3. Look up province using the DataManager (Encapsulation!)
    // We delegate the province lookup logic to the DataManager
    const Province* province = dataManager_.getProvinceByMaskColor(r, g, b);

    if (province) {
        selectedProvinceName_ = province->getName();
        updateGraphTexture();
        confirmDateSelection();
    } else {
        selectedProvinceName_ = "Chọn Tỉnh";
        graphTexture_.reset(nullptr); 
    }
}

void Application::updateHoveredProvince(int x, int y) {
    if (!uiState_.isInsideRect(x, y, mapRect_) || !maskSurface_ptr) {
        hoveredProvinceName_.clear(); // Clear hover state if mouse is outside map
        return;
    }

    // 1. Calculate scaled coordinates
    int originalX = (int)((x - mapRect_.x) * (float)maskSurface_ptr->w / mapRect_.w);
    int originalY = (int)((y - mapRect_.y) * (float)maskSurface_ptr->h / mapRect_.h);

    if (originalX < 0 || originalX >= maskSurface_ptr->w || 
        originalY < 0 || originalY >= maskSurface_ptr->h) {
        return;
    }
    
    // 2. Get Pixel Color
    Uint32 pixelColor = getPixel(maskSurface_ptr, originalX, originalY); 
    Uint8 r, g, b, a;
    SDL_GetRGBA(pixelColor, maskSurface_ptr->format, &r, &g, &b, &a);

    // 3. Look up province
    const Province* province = dataManager_.getProvinceByMaskColor(r, g, b);

    if (province) {
        // Set the hover name and position the hover box at the cursor
        hoveredProvinceName_ = province->getName();
        hoverRect_.x = x + 10; 
        hoverRect_.y = y - 30; // Position slightly above and to the right of the cursor
    } else {
        // Clear hover name if the color doesn't match a province (e.g., water)
        hoveredProvinceName_.clear();
    }
}

void Application::renderText(const std::string& text, TTF_Font* font, SDL_Color color, const SDL_Rect& destRect, bool centered) {
    if (text.empty() || !font) return;

    // 1. Create temporary surface
    SDL_Surface* surface = TTF_RenderUTF8_Blended(font, text.c_str(), color);
    if (!surface) return;

    // 2. Create temporary texture
    SDL_Texture* texture = SDL_CreateTextureFromSurface(renderer_.get(), surface);
    
    SDL_Rect finalRect = destRect;
    if (centered) {
        finalRect.x = destRect.x + (destRect.w - surface->w) / 2;
        finalRect.y = destRect.y + (destRect.h - surface->h) / 2;
        finalRect.w = surface->w;
        finalRect.h = surface->h;
    } else {
        // If not centered, we use the text's natural size
        finalRect.w = surface->w;
        finalRect.h = surface->h;
    }

    // 3. Draw and Cleanup
    SDL_RenderCopy(renderer_.get(), texture, NULL, &finalRect);
    SDL_FreeSurface(surface);
    SDL_DestroyTexture(texture); 
}

void Application::drawUI() {
    SDL_Color black = {0, 0, 0, 255};
    SDL_Color white = {255, 255, 255, 255};
    SDL_Color highlight = {200, 200, 200, 255};

    // 1. Search Box
    if (uiState_.typingSearch) {
        SDL_SetRenderDrawColor(renderer_.get(), 255, 255, 200, 255); // Highlight yellow if typing
    } else {
        SDL_SetRenderDrawColor(renderer_.get(), 255, 255, 255, 255); // White if not
    }
    SDL_RenderFillRect(renderer_.get(), &uiState_.searchBox);
    SDL_SetRenderDrawColor(renderer_.get(), 0, 0, 0, 255);
    SDL_RenderDrawRect(renderer_.get(), &uiState_.searchBox);
    renderText(uiState_.searchInput, defaultFont_.get(), black, uiState_.searchBox, true);

    // 2. Date Boxes (Day, Month, Year)
    SDL_Rect boxes[] = {uiState_.dayBox, uiState_.monthBox, uiState_.yearBox};
    std::string values[] = {uiState_.dayInput, uiState_.monthInput, std::to_string(uiState_.selectedYear)};
    
    for (int i = 0; i < 3; i++) {
        SDL_SetRenderDrawColor(renderer_.get(), 220, 220, 220, 255);
        SDL_RenderFillRect(renderer_.get(), &boxes[i]);
        SDL_SetRenderDrawColor(renderer_.get(), 0, 0, 0, 255);
        SDL_RenderDrawRect(renderer_.get(), &boxes[i]);
        renderText(values[i], defaultFont_.get(), black, boxes[i], true);
    }

    // 3. OK Button
    SDL_SetRenderDrawColor(renderer_.get(), 100, 200, 100, 255);
    SDL_RenderFillRect(renderer_.get(), &uiState_.okButton);
    renderText("OK", defaultFont_.get(), white, uiState_.okButton, true);
}

void Application::renderHover() {
    if (hoveredProvinceName_.empty()) return;

    SDL_Rect box = { hoverRect_.x - 5, hoverRect_.y - 5, 0, 0 };
    SDL_Color blue = {0, 0, 255, 255};

    // We use a dummy rect to get the size for the background box
    SDL_Surface* s = TTF_RenderUTF8_Blended(defaultFont_.get(), hoveredProvinceName_.c_str(), blue);
    if (s) {
        box.w = s->w + 10;
        box.h = s->h + 10;
        SDL_FreeSurface(s);
        
        SDL_SetRenderDrawColor(renderer_.get(), 255, 255, 255, 230);
        SDL_RenderFillRect(renderer_.get(), &box);
        SDL_SetRenderDrawColor(renderer_.get(), 0, 0, 0, 255);
        SDL_RenderDrawRect(renderer_.get(), &box);
        
        renderText(hoveredProvinceName_, defaultFont_.get(), blue, hoverRect_, false);
    }
}

void Application::render() {
    // 1. Clear Screen
    SDL_SetRenderDrawColor(renderer_.get(), 240, 240, 240, 255); // Light Gray background
    SDL_RenderClear(renderer_.get());

    // 2. Draw Map
    if (mapTexture_.get()) {
        SDL_RenderCopy(renderer_.get(), mapTexture_.get(), NULL, &mapRect_);
    }

    // 3. Draw Title
    SDL_Color titleColor = {0, 0, 0, 255};
    int w; SDL_GetWindowSize(window_.get(), &w, NULL);
    SDL_Rect titleArea = {0, 30, w, 50};
    renderText("MÔ PHỎNG SIR COVID-19 TẠI VIỆT NAM", titleFont_.get(), titleColor, titleArea, true);

    // 4. Draw Selected Province Information
    SDL_Rect provinceNameRect = {385, 150, 300, 40};
    renderText(selectedProvinceName_, tableFont_.get(), titleColor, provinceNameRect, false);

    // 5. Draw UI Elements (Inputs/Buttons)
    drawUI();

    // 6. Draw Data Table & Graph
    drawDataTable();
    if (graphTexture_.get()) {
        SDL_Rect graphRect = {800, 150, 390, 325};
        SDL_RenderCopy(renderer_.get(), graphTexture_.get(), NULL, &graphRect);
        SDL_SetRenderDrawColor(renderer_.get(), 0, 0, 0, 255);
        SDL_RenderDrawRect(renderer_.get(), &graphRect);
    }

    // 7. Draw Hover (Last, so it appears on top)
    renderHover();

    // 8. Present to screen
    SDL_RenderPresent(renderer_.get());
}

void Application::confirmDateSelection() {
    // 1. Format the date string to match your CSV (DD/MM/YYYY)
    // We pad with '0' if the user typed "1" instead of "01"
    char formattedDate[11];
    int day = uiState_.dayInput.empty() ? 1 : std::stoi(uiState_.dayInput);
    int month = uiState_.monthInput.empty() ? 1 : std::stoi(uiState_.monthInput);
    
    snprintf(formattedDate, sizeof(formattedDate), "%02d/%02d/%04d", 
             day, month, uiState_.selectedYear);
    
    uiState_.selectedDate = std::string(formattedDate);

    // 2. Find the current province object
    const Province* province = dataManager_.getProvinceByName(selectedProvinceName_);

    if (province) {
        // 3. Ask the province for the record on that specific date
        currentRecord_ = province->getRecordByDate(uiState_.selectedDate);
        
        if (!currentRecord_) {
            std::cout << "Không có dữ liệu cho ngày: " << uiState_.selectedDate << std::endl;
        }
    }
}

void Application::drawDataTable() {
    int xLabel = 800;
    int xValue = 1050;
    int yStart = 500;
    int rowHeight = 35;
    SDL_Color black = {0, 0, 0, 255};
    SDL_Color blue = {0, 0, 255, 255};

    std::string labels[] = {"Ngày:", "Số ca F1 (S):", "Số ca F0 (I):", "Đã hồi phục (R):"};
    
    // Prepare values from the current record
    std::string values[4];
    if (currentRecord_) {
        values[0] = currentRecord_->date;
        values[1] = std::to_string(currentRecord_->f1);
        values[2] = std::to_string(currentRecord_->f0);
        values[3] = std::to_string(currentRecord_->recovered);
    } else {
        values[0] = uiState_.selectedDate;
        values[1] = "N/A"; values[2] = "N/A"; values[3] = "N/A";
    }

    for (int i = 0; i < 4; i++) {
        SDL_Rect rowRect = {xLabel - 10, yStart + (i * rowHeight), 380, rowHeight - 5};
        
        // Draw row background
        SDL_SetRenderDrawColor(renderer_.get(), 255, 255, 255, 200);
        SDL_RenderFillRect(renderer_.get(), &rowRect);
        SDL_SetRenderDrawColor(renderer_.get(), 180, 180, 180, 255);
        SDL_RenderDrawRect(renderer_.get(), &rowRect);

        // Render Label
        renderText(labels[i], defaultFont_.get(), black, rowRect, false);
        
        // Render Value (aligned to the right side of the table)
        SDL_Rect valueRect = {xValue, rowRect.y, 100, rowRect.h};
        renderText(values[i], tableFont_.get(), blue, valueRect, false);
    }
    if (!currentRecord_) {
        SDL_Color red = {200, 0, 0, 255};
        renderText("Không có dữ liệu cho ngày này!", defaultFont_.get(), red, {800, 650, 300, 20}, false);
    }
}

void Application::drawLegend() {
    SDL_Rect sColor = {810, 460, 15, 15}; // Blue
    SDL_Rect iColor = {910, 460, 15, 15}; // Red
    SDL_Rect rColor = {1010, 460, 15, 15}; // Green

    // Blue Line = Susceptible (F1)
    SDL_SetRenderDrawColor(renderer_.get(), 0, 0, 255, 255); 
    SDL_RenderFillRect(renderer_.get(), &sColor);
    renderText("F1 (S)", defaultFont_.get(), {0,0,0,255}, {830, 460, 50, 20}, false);

    // Red Line = Infected (F0)
    SDL_SetRenderDrawColor(renderer_.get(), 255, 0, 0, 255); 
    SDL_RenderFillRect(renderer_.get(), &iColor);
    renderText("F0 (I)", defaultFont_.get(), {0,0,0,255}, {930, 460, 50, 20}, false);

    // Green Line = Recovered
    SDL_SetRenderDrawColor(renderer_.get(), 0, 150, 0, 255); 
    SDL_RenderFillRect(renderer_.get(), &rColor);
    renderText("Hồi phục (R)", defaultFont_.get(), {0,0,0,255}, {1030, 460, 50, 20}, false);
}

void Application::searchProvinceByName() {
    if (uiState_.searchInput.empty()) return;

    // 1. Prepare the search query (optional: make it lowercase for better matching)
    std::string query = uiState_.searchInput;

    // 2. Use DataManager to find the province
    // We'll search by Name first, then by Ascii Name
    const Province* found = dataManager_.getProvinceByName(query);
    
    // If not found, we could try searching the Ascii list
    if (!found) {
        auto allProvinces = dataManager_.getAllProvinces();
        auto it = std::find_if(allProvinces.begin(), allProvinces.end(), [&](const Province& p) {
            // Check if input matches ASCII name (case-insensitive would be even better)
            return p.getAsciiName() == query; 
        });
        if (it != allProvinces.end()) found = &(*it);
    }

    // 3. Update the Application State if found
    if (found) {
        selectedProvinceName_ = found->getName();
        updateGraphTexture();
        confirmDateSelection();
        uiState_.searchInput = ""; // Clear search bar after success
        uiState_.typingSearch = false; // Close search focus
        
        // Immediately try to update data for the currently selected date
        confirmDateSelection();
        
        std::cout << "Tìm thấy tỉnh: " << selectedProvinceName_ << std::endl;
    } else {
        std::cout << "Không tìm thấy tỉnh: " << query << std::endl;
    }
}

void Application::updateGraphTexture() {
    const Province* province = dataManager_.getProvinceByName(selectedProvinceName_);
    if (!province || province->getHistory().empty()) {
        graphTexture_.reset(nullptr);
        return;
    }

    const auto& history = province->getHistory();
    int width = 400;
    int height = 300;

    // 1. Create a "blank canvas" surface
    SDL_Surface* surface = SDL_CreateRGBSurfaceWithFormat(0, width, height, 32, SDL_PIXELFORMAT_RGBA32);
    SDL_Renderer* tempRenderer = SDL_CreateSoftwareRenderer(surface);

    // 2. Find the Maximum value for scaling the Y-axis
    int maxVal = 0;
    for (const auto& record : history) {
        maxVal = std::max({maxVal, record.f1, record.f0, record.recovered});
    }
    if (maxVal == 0) maxVal = 1; // Prevent division by zero

    // 3. Draw Background
    SDL_SetRenderDrawColor(tempRenderer, 255, 255, 255, 255); // White
    SDL_RenderClear(tempRenderer);

    // 4. Draw the Lines
    float xStep = (float)width / (history.size() - 1);

    for (size_t i = 1; i < history.size(); ++i) {
        int x1 = (int)((i - 1) * xStep);
        int x2 = (int)(i * xStep);

        // Draw S (Susceptible / F1) - Blue
        SDL_SetRenderDrawColor(tempRenderer, 0, 0, 255, 255);
        SDL_RenderDrawLine(tempRenderer, x1, height - (history[i-1].f1 * height / maxVal),
                                         x2, height - (history[i].f1 * height / maxVal));

        // Draw I (Infected / F0) - Red
        SDL_SetRenderDrawColor(tempRenderer, 255, 0, 0, 255);
        SDL_RenderDrawLine(tempRenderer, x1, height - (history[i-1].f0 * height / maxVal),
                                         x2, height - (history[i].f0 * height / maxVal));

        // Draw R (Recovered) - Green
        SDL_SetRenderDrawColor(tempRenderer, 0, 150, 0, 255);
        SDL_RenderDrawLine(tempRenderer, x1, height - (history[i-1].recovered * height / maxVal),
                                         x2, height - (history[i].recovered * height / maxVal));
    }

    // 5. Convert Surface to Texture and Clean Up
    graphTexture_.reset(SDL_CreateTextureFromSurface(renderer_.get(), surface));
    
    SDL_DestroyRenderer(tempRenderer);
    SDL_FreeSurface(surface);
}

// --- Application Destructor ---
// Handles the one resource (maskSurface_ptr) we couldn't easily wrap
Application::~Application() {
    if (maskSurface_ptr) {
        SDL_FreeSurface(maskSurface_ptr);
        maskSurface_ptr = nullptr;
    }
    // All other resources (textures, fonts, renderer, window) are cleaned up
    // automatically by their SdlWrapper destructors!
}

// --- Application Run Method (Main Loop) ---
void Application::run() {
    SDL_ShowWindow(window_.get());
    
    bool running = true;
    SDL_Event e;

    while (running) {
        while (SDL_PollEvent(&e)) {
            if (e.type == SDL_QUIT || (e.type == SDL_KEYDOWN && e.key.keysym.sym == SDLK_ESCAPE)) {
                running = false;
            }
            
            // Delegate event handling to encapsulated methods
            if (e.type == SDL_MOUSEMOTION) {
                updateHoveredProvince(e.motion.x, e.motion.y);
            }
            if (e.type == SDL_MOUSEBUTTONDOWN) {
                handleMouseClick(e.button.x, e.button.y);
            }
            if (e.type == SDL_TEXTINPUT) {
                handleTextInput(&e);
            }
            if (e.type == SDL_KEYDOWN) {
                handleKeyDown(&e);
            }
            // Add SDL_WINDOWEVENT_SIZE_CHANGED here if needed for dynamic resizing
        }
        
        render(); 
    }
}