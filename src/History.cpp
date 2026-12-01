// History.cpp
//
// Contributors:
//   Project 4: Long Huynh (Addition 4: visits, history stacks and follow-ups)
//
#include "History.h"

namespace {

struct TreatmentRule {
    const char* keyword;    // matched against the lower-case diagnosis
    const char* treatment;
};

// Checked in order; the first keyword found in the diagnosis wins.
const TreatmentRule kRules[] = {
    {"cardiac arrest", "CPR and defibrillation, transferred to cardiac ICU"},
    {"heart", "ECG, troponin test, aspirin, cardiology consult"},
    {"chest pain", "ECG, troponin test, aspirin, cardiology consult"},
    {"irregular heartbeat", "ECG monitoring, rate-control medication"},
    {"stroke", "CT scan, clot-busting medication, neurology consult"},
    {"head injury", "CT scan and neuro checks"},
    {"concussion", "Neuro exam, rest and symptom watch"},
    {"stab", "Wound exploration, sutures, tetanus shot"},
    {"bleeding", "Pressure, sutures, blood work"},
    {"laceration", "Wound cleaned and sutured"},
    {"cut", "Wound cleaned and sutured"},
    {"fracture", "X-ray, splint and cast"},
    {"broken", "X-ray, splint and cast"},
    {"dislocated", "Joint reduced under sedation, sling"},
    {"sprain", "X-ray, brace, rest-ice-elevation"},
    {"burn", "Burn dressing and pain relief"},
    {"asthma", "Nebulizer, steroids, inhaler plan"},
    {"shortness of breath", "Oxygen, chest X-ray, nebulizer"},
    {"pneumonia", "Chest X-ray, IV antibiotics"},
    {"croup", "Steroid dose, humidified air"},
    {"overdose", "Airway support, antidote, toxicology consult"},
    {"alcohol", "IV fluids and observation"},
    {"poisoning", "IV fluids, anti-nausea medication"},
    {"nausea", "IV fluids, anti-nausea medication"},
    {"dehydration", "IV fluids"},
    {"appendicitis", "Ultrasound, surgical consult, appendectomy"},
    {"abdominal", "Ultrasound and pain relief"},
    {"kidney stone", "Pain relief, IV fluids, CT scan"},
    {"diabetic", "Insulin drip, glucose monitoring"},
    {"allerg", "Antihistamine, epinephrine on standby"},
    {"rash", "Antihistamine and topical steroid"},
    {"sting", "Antihistamine and observation"},
    {"fever", "Fever reducer, blood tests"},
    {"infection", "Antibiotics prescribed"},
    {"migraine", "IV pain relief and anti-nausea medication"},
    {"fall", "X-ray and fall-risk assessment"},
    {"fainting", "ECG and blood work"},
    {"dizziness", "ECG and blood work"},
    {"pregnancy", "Fetal monitoring, obstetrics consult"},
    {"hypertension", "Blood pressure medication adjusted"},
    {"anxiety", "Calming medication, counselling referral"},
    {"throat", "Strep test, throat lozenges"},
    {"back pain", "Anti-inflammatory medication, physio referral"},
    {"gout", "Anti-inflammatory medication"},
    {"pink eye", "Antibiotic eye drops"},
};

}  // namespace

std::string treatmentFor(const std::string& diagnosis, int worstLevel) {
    const std::string d = toLower(diagnosis);
    std::string base = "Examined and treated";
    for (const TreatmentRule& r : kRules) {
        if (d.find(r.keyword) != std::string::npos) {
            base = r.treatment;
            break;
        }
    }
    if (worstLevel >= 9) return base + "; admitted to ICU";
    if (worstLevel >= 7) return base + "; admitted for observation";
    if (worstLevel >= 4) return base + "; discharged with prescription";
    return base + "; sent home with care advice";
}

std::string describeVisit(const Visit& v) {
    std::string s = v.date;
    if (!v.time.empty()) s += " " + v.time;
    s += "  " + v.diagnosis + " - " + v.treatment;
    if (!v.doctor.empty()) s += " (Dr. " + v.doctor + ")";
    if (!v.followUpOf.empty()) s += " [follow-up to " + v.followUpOf + "]";
    return s;
}
