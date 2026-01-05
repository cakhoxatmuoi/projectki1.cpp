// Province.h

#ifndef PROVINCE_H
#define PROVINCE_H

#include <string>
#include <vector>
#include <SDL.h>
#include "CovidRecord.h"

class Province {
private:
    // Core Data (Attributes)
    std::string name_;
    std::string ascii_name_; // Transliterated name for search
    
    // Mask color (Encapsulated)
    Uint8 mask_r_, mask_g_, mask_b_; 
    
    // History of all records for this province (Replaces the global records array for this province)
    std::vector<CovidRecord> history_; 

public:
    // Constructor: Initializes a Province object upon creation
    Province(const std::string& name, Uint8 r, Uint8 g, Uint8 b) 
        : name_(name), mask_r_(r), mask_g_(g), mask_b_(b) {
        // We will set ascii_name_ later during the loading phase
    }

    // --- Accessors (Getters) ---
    const std::string& getName() const { return name_; }
    const std::string& getAsciiName() const { return ascii_name_; }
    
    // Allows DataManager to easily add a record
    void addRecord(const CovidRecord& record) { history_.push_back(record); }
    
    // Allows DataManager to set the ASCII name after transliteration
    void setAsciiName(const std::string& ascii_name) { ascii_name_ = ascii_name; }

    // Logic Method: Crucial for Map Interaction (Checking if a clicked pixel matches this province)
    bool matchesColor(Uint8 r, Uint8 g, Uint8 b) const {
        return (mask_r_ == r) && (mask_g_ == g) && (mask_b_ == b);
    }
    
    // Logic Method: To fetch the data needed for the display table
    // Returns a pointer to the record if found, or nullptr if not found (safer than returning garbage data)
    const CovidRecord* getRecordByDate(const std::string& date) const {
        // Using C++ standard algorithm 'find_if' for efficiency
        for (const auto& record : history_) {
            if (record.date == date) {
                return &record; // Return pointer to the found immutable record
            }
        }
        return nullptr; // Not found
    }
    
    // Add a getter for the full history for data processing (if needed)
    const std::vector<CovidRecord>& getHistory() const { return history_; }
};

#endif // PROVINCE_H