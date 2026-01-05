// CovidRecord.h

#ifndef COVIDRECORD_H
#define COVIDRECORD_H

#include <string>

class CovidRecord {
public:
    // Attributes
    // Note: We don't need 'province' field here, as the Province class will OWN this record.
    std::string date;
    int f1;
    int f0;
    int recovered;

    // Default Constructor
    CovidRecord() : f1(0), f0(0), recovered(0) {}
    
    // Parameterized Constructor: For easy creation during data loading
    CovidRecord(const std::string& d, int c_f1, int c_f0, int c_recovered)
        : date(d), f1(c_f1), f0(c_f0), recovered(c_recovered) {}
    
    // Optional: Getter methods if you want all attributes private (better encapsulation)
    int getF1() const { return f1; }
    // ... and so on for f0, recovered, and date
};

#endif // COVIDRECORD_H