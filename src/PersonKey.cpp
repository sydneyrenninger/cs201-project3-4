// PersonKey.cpp
//
// Contributors:
//   Project 3: Sameeksha Sharma, Sydney Renninger (the B-Tree key)
//   Project 4: Long Huynh (Addition 4: the hash function and the name + date of birth key)
//
#include "PersonKey.h"

#include <cctype>
#include <climits>
#include <tuple>

std::string toLower(std::string s) {
    for (char& c : s) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return s;
}

std::string trim(const std::string& s) {
    std::size_t b = 0, e = s.size();
    while (b < e && std::isspace(static_cast<unsigned char>(s[b]))) ++b;
    while (e > b && std::isspace(static_cast<unsigned char>(s[e - 1]))) --e;
    return s.substr(b, e - b);
}

PersonKey::PersonKey(std::string name, int age, std::string dob)
    : name_(std::move(name)), folded_(toLower(name_)), age_(age), dob_(std::move(dob)) {}

bool PersonKey::operator<(const PersonKey& other) const {
    return std::tie(folded_, dob_) < std::tie(other.folded_, other.dob_);
}

bool PersonKey::operator==(const PersonKey& other) const {
    return folded_ == other.folded_ && dob_ == other.dob_;
}

std::string PersonKey::toString() const {
    if (age_ == kUnknownAge) return name_ + ", " + dob_;
    return name_ + ", " + std::to_string(age_) + ", " + dob_;
}

std::size_t PersonKeyHash::operator()(const PersonKey& key) const {
    unsigned long long h = 14695981039346656037ull;   // FNV offset basis
    auto mix = [&h](const std::string& s) {
        for (unsigned char c : s) {
            h ^= c;
            h *= 1099511628211ull;   // FNV prime
        }
        h ^= 0xff;   // field separator, so ("ab", "c") and ("a", "bc") differ
        h *= 1099511628211ull;
    };
    mix(key.folded());
    mix(key.dob());   // the age is left out on purpose: it changes every year
    return static_cast<std::size_t>(h);
}

std::pair<PersonKey, PersonKey> PersonKey::prefixRange(const std::string& prefix) {
    // '\x7f' sorts after every printable ASCII character, so any name that
    // starts with the prefix falls between these two keys.
    PersonKey lo(prefix, INT_MIN, "");
    PersonKey hi(prefix + "\x7f", INT_MAX, "\x7f");
    return {lo, hi};
}
