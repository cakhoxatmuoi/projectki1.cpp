// DataManager.h

#ifndef DATAMANAGER_H
#define DATAMANAGER_H

#include <vector>
#include <string>
#include <stdexcept> 
#include <algorithm> // Needed for std::find_if
#include "Province.h" // Includes Province and CovidRecord

class DataManager {
private:
    // The DataManager OWNS the data. This replaces the global provinces[] array.
    std::vector<Province> provinces_;

    // Helper to find a Province object by its name (used internally during loading)
    Province* findProvinceByName(const std::string& name);

public:
    // --- Data Loading Methods (Replacing loadProvinceColors and loadCovidData) ---
    void loadProvinceColors(const std::string& filename);
    void loadCovidData(const std::string& filename);

    // --- Accessor Methods (Getters) ---
    
    // Returns a constant reference to the vector for safe, read-only access
    const std::vector<Province>& getAllProvinces() const { return provinces_; }

    // Method to get a specific province by color (used for mask map click detection)
    const Province* getProvinceByMaskColor(Uint8 r, Uint8 g, Uint8 b) const;
    
    // Method to get a province by name (used for search box)
    const Province* getProvinceByName(const std::string& name) const;
};

#endif // DATAMANAGER_H