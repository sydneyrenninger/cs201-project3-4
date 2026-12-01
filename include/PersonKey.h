// PersonKey.h
//
// Contributors:
//   Project 3: Sameeksha Sharma, Sydney Renninger (the B-Tree key)
//   Project 4: Long Huynh (Addition 4: the hash function and the name + date of birth key)
//
// The key used to store people in the B-Trees and the history hash table.
//
// Identity is name + date of birth. Two people can share a name, and even a
// name and an age, but not a name and a date of birth (the assignment
// guarantees the date of birth is unique for each name and age, and two people
// with the same date of birth always have the same age, so name + date of birth
// is unique too).
//
// The age is kept for display only. It is NOT part of ==, < or the hash,
// because it changes every year: if it were part of the key, a patient who
// came back after their birthday would get a new key and the hash lookup would
// miss all of their earlier visits.
#pragma once

#include <cstddef>
#include <string>
#include <utility>

class PersonKey {
public:
    // Age used when a lookup is typed as "name, YYYY-MM-DD" with no age.
    static constexpr int kUnknownAge = -1;

    PersonKey() = default;
    PersonKey(std::string name, int age, std::string dob);

    const std::string& name() const { return name_; }
    int age() const { return age_; }
    const std::string& dob() const { return dob_; }   // ISO "YYYY-MM-DD"
    const std::string& folded() const { return folded_; }   // lower-case name (used by == and the hash)

    // Ordered by name (case-insensitive), then date of birth. ISO dates sort
    // correctly as plain strings. The age is ignored (see above).
    bool operator<(const PersonKey& other) const;
    bool operator==(const PersonKey& other) const;
    bool operator!=(const PersonKey& other) const { return !(*this == other); }

    // "Sam Lee, 34, 1992-02-14" - a format the lookup box accepts
    // ("Sam Lee, 1992-02-14" when the age is unknown).
    std::string toString() const;

    // Smallest and largest possible keys whose name starts with prefix.
    // Passing them to BTree::rangeSearch finds every person with that prefix.
    static std::pair<PersonKey, PersonKey> prefixRange(const std::string& prefix);

private:
    std::string name_;
    std::string folded_;   // lower-case name, used for comparisons
    int age_ = 0;
    std::string dob_;
};

// Hash for the history hash table. It hashes exactly the fields that
// operator== compares (lower-case name and date of birth, not the age), so two
// keys that are equal always land in the same bucket. FNV-1a, 64-bit.
struct PersonKeyHash {
    std::size_t operator()(const PersonKey& key) const;
};

// Helpers shared by the loader and the lookup box.
std::string toLower(std::string s);
std::string trim(const std::string& s);
