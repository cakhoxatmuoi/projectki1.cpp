// DataManager.cpp

#include "DataManager.h"
#include <fstream>
#include <sstream>
#include <iostream>

// --- C-style function declaration for linking ---
// We assume this exists from your original C project
extern "C" {
    void transliterate_vietnamese(const char *input, char *output, size_t max_len);
}

// --- Private Helper Method ---
// Used internally by loadCovidData to quickly find a province object
Province* DataManager::findProvinceByName(const std::string& name) {
    // std::find_if is a powerful C++ algorithm
    auto it = std::find_if(provinces_.begin(), provinces_.end(), 
        [&](Province& p) { 
            // Use the province's C++ accessor method
            return p.getName() == name; 
        });
    
    if (it != provinces_.end()) {
        return &(*it); // Return pointer to the found Province
    }
    return nullptr; // Not found
}

// --- Public Method 1: Load Province Colors ---
void DataManager::loadProvinceColors(const std::string& filename) {
    std::ifstream file(filename);
    if (!file.is_open()) {
        // C++ Error Handling: Throw an exception instead of returning void
        throw std::runtime_error("Không thể mở file province_colors: " + filename);
    }

    std::string line;
    while (std::getline(file, line)) {
        std::stringstream ss(line);
        std::string segment;
        std::vector<int> numbers;
        
        // 1. Read R, G, B values (assuming they are the first three comma-separated fields)
        for (int i = 0; i < 3 && std::getline(ss, segment, ','); ++i) {
            try {
                // std::stoi converts string to integer safely
                numbers.push_back(std::stoi(segment));
            } catch (const std::exception& e) {
                std::cerr << "Lỗi: Giá trị màu không hợp lệ trong dòng: " << line << std::endl;
                continue; 
            }
        }
        
        // 2. Read Province Name (the rest of the line)
        std::string name;
        std::getline(ss, name); // Reads everything remaining until the end of the line
        
        if (numbers.size() == 3 && !name.empty()) {
            // Create a new Province object
            Province p(name, numbers[0], numbers[1], numbers[2]);
            
            // Handle transliteration
            char ascii_output[128];
            transliterate_vietnamese(name.c_str(), ascii_output, sizeof(ascii_output));
            p.setAsciiName(std::string(ascii_output)); 
            
            provinces_.push_back(std::move(p)); // Add to the vector
        }
    }
    std::cout << "Đã load " << provinces_.size() << " tỉnh/thành từ " << filename << std::endl;
}

// --- Public Method 2: Load Covid Data ---
void DataManager::loadCovidData(const std::string& filename) {
    std::ifstream file(filename);
    if (!file.is_open()) {
        throw std::runtime_error("Không thể mở file dataCovid19: " + filename);
    }
    
    std::string line;
    // Read the header line and discard it (fgets equivalent)
    std::getline(file, line); 

    int record_count = 0;
    while (std::getline(file, line)) {
        std::stringstream ss(line);
        std::string segment;
        std::vector<std::string> fields;
        
        // 1. Tokenize the line by comma
        while (std::getline(ss, segment, ',')) {
            fields.push_back(segment);
        }

        // 2. Validate fields count (expect 6 fields: id, province, date, f1, f0, recovered)
        if (fields.size() != 6) {
            // std::cerr is for error output
            std::cerr << "Lỗi phân tích dòng (thiếu trường): " << line << std::endl;
            continue;
        }

        // 3. Extract and convert data
        try {
            // Data is extracted by position in the 'fields' vector
            std::string provinceName = fields[1];
            std::string date = fields[2];
            int f1 = std::stoi(fields[3]);
            int f0 = std::stoi(fields[4]);
            int recovered = std::stoi(fields[5]);

            // 4. Find the province object and add the record (Encapsulation!)
            Province* province = findProvinceByName(provinceName);
            if (province) {
                // Creates a CovidRecord object and pushes it into the province's internal vector
                province->addRecord(CovidRecord(date, f1, f0, recovered));
                record_count++;
            } else {
                // This happens if a province name in the data file is not in the colors file.
                std::cerr << "Lỗi: Không tìm thấy tỉnh trong danh sách cho bản ghi: " << provinceName << std::endl;
            }

        } catch (const std::exception& e) {
            std::cerr << "Lỗi chuyển đổi dữ liệu: " << e.what() << " trong dòng: " << line << std::endl;
        }
    }
    std::cout << "Đã load " << record_count << " bản ghi vào các tỉnh." << std::endl;
}

// --- Accessor Implementation 1: Get Province by Mask Color ---
const Province* DataManager::getProvinceByMaskColor(Uint8 r, Uint8 g, Uint8 b) const {
    // std::find_if searches the provinces vector
    auto it = std::find_if(provinces_.begin(), provinces_.end(), 
        [&](const Province& p) { 
            // Delegate the logic check to the Province object itself
            return p.matchesColor(r, g, b); 
        });
    
    if (it != provinces_.end()) {
        return &(*it); // Return pointer to the found constant Province
    }
    return nullptr; // Not found
}

// --- Accessor Implementation 2: Get Province by Name (for search) ---
const Province* DataManager::getProvinceByName(const std::string& name) const {
    // Example of using C++ algorithms for cleaner search
    auto it = std::find_if(provinces_.begin(), provinces_.end(), 
        [&](const Province& p) { 
            // In a real search, you might want to compare p.getAsciiName() or use string utilities
            return p.getName() == name; 
        });

    if (it != provinces_.end()) {
        return &(*it);
    }
    return nullptr;
}