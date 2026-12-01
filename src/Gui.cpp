// Gui.cpp
//
// Contributors:
//   GUI: Long Huynh (Project 3 window; Project 4 lookup panel, history cards and GUI updates)
//
#include "Gui.h"

#include <algorithm>
#include <cmath>
#include <fstream>
#include <iostream>
#include <optional>

// ---------------------------------------------------------------------------
// SFML 2 / SFML 3 compatibility. SFML 3 changed event handling, sf::Text
// construction, font loading and sf::VideoMode. Everything that differs is
// kept in this block so the rest of the file is version independent.
// ---------------------------------------------------------------------------
#if SFML_VERSION_MAJOR >= 3
#define HOSPITAL_SFML3 1
#else
#define HOSPITAL_SFML3 0
#endif

namespace {

struct InputEvent {
    enum class Kind { Closed, KeyPressed, TextEntered, LeftClick, Wheel };
    Kind kind;
    sf::Keyboard::Key key = sf::Keyboard::Key::Unknown;
    std::uint32_t unicode = 0;
    float x = 0.f, y = 0.f;
    float delta = 0.f;
};

std::vector<InputEvent> pollEvents(sf::RenderWindow& window) {
    std::vector<InputEvent> out;
#if HOSPITAL_SFML3
    while (const std::optional<sf::Event> event = window.pollEvent()) {
        InputEvent e{InputEvent::Kind::Closed};
        if (event->is<sf::Event::Closed>()) {
            out.push_back(e);
        } else if (const auto* k = event->getIf<sf::Event::KeyPressed>()) {
            e.kind = InputEvent::Kind::KeyPressed;
            e.key = k->code;
            out.push_back(e);
        } else if (const auto* t = event->getIf<sf::Event::TextEntered>()) {
            e.kind = InputEvent::Kind::TextEntered;
            e.unicode = static_cast<std::uint32_t>(t->unicode);
            out.push_back(e);
        } else if (const auto* m = event->getIf<sf::Event::MouseButtonPressed>()) {
            if (m->button == sf::Mouse::Button::Left) {
                e.kind = InputEvent::Kind::LeftClick;
                e.x = static_cast<float>(m->position.x);
                e.y = static_cast<float>(m->position.y);
                out.push_back(e);
            }
        } else if (const auto* w = event->getIf<sf::Event::MouseWheelScrolled>()) {
            e.kind = InputEvent::Kind::Wheel;
            e.delta = w->delta;
            e.x = static_cast<float>(w->position.x);
            e.y = static_cast<float>(w->position.y);
            out.push_back(e);
        }
    }
#else
    sf::Event event;
    while (window.pollEvent(event)) {
        InputEvent e{InputEvent::Kind::Closed};
        switch (event.type) {
            case sf::Event::Closed:
                out.push_back(e);
                break;
            case sf::Event::KeyPressed:
                e.kind = InputEvent::Kind::KeyPressed;
                e.key = event.key.code;
                out.push_back(e);
                break;
            case sf::Event::TextEntered:
                e.kind = InputEvent::Kind::TextEntered;
                e.unicode = event.text.unicode;
                out.push_back(e);
                break;
            case sf::Event::MouseButtonPressed:
                if (event.mouseButton.button == sf::Mouse::Button::Left) {
                    e.kind = InputEvent::Kind::LeftClick;
                    e.x = static_cast<float>(event.mouseButton.x);
                    e.y = static_cast<float>(event.mouseButton.y);
                    out.push_back(e);
                }
                break;
            case sf::Event::MouseWheelScrolled:
                e.kind = InputEvent::Kind::Wheel;
                e.delta = event.mouseWheelScroll.delta;
                e.x = static_cast<float>(event.mouseWheelScroll.x);
                e.y = static_cast<float>(event.mouseWheelScroll.y);
                out.push_back(e);
                break;
            default:
                break;
        }
    }
#endif
    return out;
}

// Size of the screen the window opens on.
sf::Vector2u desktopSize() {
    sf::VideoMode d = sf::VideoMode::getDesktopMode();
#if HOSPITAL_SFML3
    return d.size;
#else
    return sf::Vector2u(d.width, d.height);
#endif
}

sf::VideoMode makeVideoMode(unsigned w, unsigned h) {
#if HOSPITAL_SFML3
    return sf::VideoMode(sf::Vector2u(w, h));
#else
    return sf::VideoMode(w, h);
#endif
}

bool loadFont(sf::Font& font, const std::string& path) {
#if HOSPITAL_SFML3
    return font.openFromFile(path);
#else
    return font.loadFromFile(path);
#endif
}

sf::FloatRect makeFloatRect(float x, float y, float w, float h) {
#if HOSPITAL_SFML3
    return sf::FloatRect(sf::Vector2f(x, y), sf::Vector2f(w, h));
#else
    return sf::FloatRect(x, y, w, h);
#endif
}

float boundsRight(const sf::FloatRect& r) {
#if HOSPITAL_SFML3
    return r.position.x + r.size.x;
#else
    return r.left + r.width;
#endif
}

// ---------------------------------------------------------------------------
// Look and layout
// ---------------------------------------------------------------------------

constexpr unsigned kWidth = 1320;   // layout canvas; fits a 1366-pixel-wide laptop at zoom 1
constexpr unsigned kHeight = 720;
constexpr float kMinScale = 1.0f, kMaxScale = 2.0f, kScaleStep = 0.125f;
// Text smaller than this is hard to read; anything asked for smaller is drawn
// at this size.
constexpr unsigned kMinTextSize = 12;

// The largest zoom (in kScaleStep steps) whose window still fits on the
// screen with room for the title bar and task bar.
float fitScale() {
    sf::Vector2u d = desktopSize();
    float s = std::min(0.94f * static_cast<float>(d.x) / kWidth, 0.88f * static_cast<float>(d.y) / kHeight);
    s = std::floor(s / kScaleStep) * kScaleStep;
    return std::max(kMinScale, std::min(kMaxScale, s));
}

unsigned scaled(float v, float scale) { return static_cast<unsigned>(std::lround(v * scale)); }
constexpr float kAutoSecondsDefault = 0.5f;   // starting auto-play speed
constexpr float kAutoSecondsMin = 0.1f;       // fastest
constexpr float kAutoSecondsMax = 2.0f;       // slowest
constexpr float kAutoSecondsStep = 0.1f;
constexpr float kWaitingRowH = 42.f;   // row heights, shared by drawing and click handling
constexpr float kDoctorRowH = 37.f;    // tighter, so all 9 doctors of our dataset fit

const sf::Color kBg(24, 26, 32);
const sf::Color kPanel(36, 39, 48);
const sf::Color kRowAlt(42, 45, 56);
const sf::Color kEdge(60, 65, 78);
const sf::Color kText(232, 234, 238);
const sf::Color kMuted(150, 156, 170);
const sf::Color kAccent(96, 150, 245);
const sf::Color kGood(80, 190, 120);
const sf::Color kWarn(240, 175, 60);
const sf::Color kBad(235, 85, 85);
const sf::Color kButton(52, 57, 70);
const sf::Color kButtonHover(68, 74, 90);
const sf::Color kInput(28, 30, 38);
const sf::Color kCriticalRow(78, 36, 42);
const sf::Color kDark(22, 22, 26);
const sf::Color kHistory(186, 140, 245);   // history / chart events (purple)

sf::Color declineColor(DeclineRate r) {
    switch (r) {
        case DeclineRate::Fast: return kBad;
        case DeclineRate::Slow: return kWarn;
        case DeclineRate::Stable: return kGood;
    }
    return kMuted;
}

// Condition 0 is green, 5 amber, 10 red.
sf::Color conditionColor(int level) {
    level = std::max(0, std::min(10, level));
    const sf::Color green(70, 180, 100), amber(238, 182, 48), red(222, 60, 60);
    auto mix = [](sf::Color a, sf::Color b, float t) {
        auto ch = [t](std::uint8_t p, std::uint8_t q) {
            return static_cast<std::uint8_t>(static_cast<float>(p) + (static_cast<float>(q) - p) * t);
        };
        return sf::Color(ch(a.r, b.r), ch(a.g, b.g), ch(a.b, b.b));
    };
    return level <= 5 ? mix(green, amber, static_cast<float>(level) / 5.f)
                      : mix(amber, red, static_cast<float>(level - 5) / 5.f);
}

// "Sam Lee" -> "S.Lee/34", short enough to fit many keys in a tree node.
std::string shortLabel(const PersonKey& key) {
    const std::string& n = key.name();
    std::size_t lastSpace = n.find_last_of(' ');
    std::string label = (lastSpace == std::string::npos) ? n : n.substr(0, 1) + "." + n.substr(lastSpace + 1);
    return label + "/" + std::to_string(key.age());
}

std::string findFont() {
    const char* candidates[] = {
        "assets/font.ttf",
        // Windows
        "C:/Windows/Fonts/segoeui.ttf", "C:/Windows/Fonts/arial.ttf", "C:/Windows/Fonts/tahoma.ttf",
        // macOS
        "/System/Library/Fonts/Supplemental/Arial.ttf", "/Library/Fonts/Arial.ttf",
        "/System/Library/Fonts/Helvetica.ttc", "/System/Library/Fonts/SFNS.ttf",
        // Linux
        "/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf", "/usr/share/fonts/TTF/DejaVuSans.ttf",
        "/usr/share/fonts/dejavu/DejaVuSans.ttf", "/usr/share/fonts/truetype/liberation/LiberationSans-Regular.ttf",
        "/usr/share/fonts/liberation-sans/LiberationSans-Regular.ttf",
        "/usr/share/fonts/truetype/ubuntu/Ubuntu-R.ttf", "/usr/share/fonts/noto/NotoSans-Regular.ttf",
        "/usr/share/fonts/truetype/noto/NotoSans-Regular.ttf"};
    for (const char* path : candidates) {
        std::ifstream f(path, std::ios::binary);
        if (f.good()) return path;
    }
    return "";
}

void clampScroll(int& scroll, int total, int visible) {
    scroll = std::max(0, std::min(scroll, std::max(0, total - visible)));
}

}  // namespace

// ---------------------------------------------------------------------------
// Construction and main loop
// ---------------------------------------------------------------------------

HospitalGui::HospitalGui(Hospital& hospital, float scale)
    : hospital_(hospital),
      scale_(scale > 0.f ? std::max(0.5f, std::min(3.0f, scale)) : fitScale()),
      fitScale_(fitScale()),
      window_(makeVideoMode(scaled(kWidth, scale_), scaled(kHeight, scale_)), "Nota Hospital - ER Simulation",
              sf::Style::Titlebar | sf::Style::Close),
      canvas_(makeFloatRect(0.f, 0.f, static_cast<float>(kWidth), static_cast<float>(kHeight))) {
    window_.setFramerateLimit(60);
    window_.setView(canvas_);

    const float W = static_cast<float>(kWidth), H = static_cast<float>(kHeight);
    btnAuto_ = {W - 16 - 140, 14, 140, 36};
    btnHour_ = {btnAuto_.x - 8 - 120, 14, 120, 36};
    btnStep_ = {btnHour_.x - 8 - 150, 14, 150, 36};

    waitingBox_ = {12, 72, 420, 380};
    doctorsBox_ = {444, 72, 400, 380};
    logBox_ = {12, 464, 832, H - 464 - 12};
    rightBox_ = {856, 72, W - 856 - 12, H - 72 - 12};

    tabLookup_ = {rightBox_.x + 12, rightBox_.y + 10, 110, 28};
    tabTree_ = {tabLookup_.right() + 8, rightBox_.y + 10, 110, 28};
    tabShifts_ = {tabTree_.right() + 8, rightBox_.y + 10, 110, 28};
    queryBox_ = {rightBox_.x + 12, rightBox_.y + 50, rightBox_.w - 24, 34};
}

int HospitalGui::run() {
    fontPath_ = findFont();
    if (fontPath_.empty() || !loadFont(font_, fontPath_)) {
        std::cerr << "Could not find a font. Copy any .ttf file to assets/font.ttf and try again.\n";
        return 1;
    }

    while (window_.isOpen()) {
        for (const InputEvent& e : pollEvents(window_)) {
            switch (e.kind) {
                case InputEvent::Kind::Closed: window_.close(); break;
                case InputEvent::Kind::KeyPressed: handleKey(e.key); break;
                case InputEvent::Kind::TextEntered: handleText(e.unicode); break;
                case InputEvent::Kind::LeftClick: {
                    sf::Vector2f c = toCanvas(e.x, e.y);
                    handleClick(c.x, c.y);
                    break;
                }
                case InputEvent::Kind::Wheel: {
                    sf::Vector2f c = toCanvas(e.x, e.y);
                    handleWheel(c.x, c.y, e.delta);
                    break;
                }
            }
        }
        if (autoPlay_ && autoClock_.getElapsedTime().asSeconds() >= autoSeconds_) {
            advance(1);
            autoClock_.restart();
        }
        draw();
    }
    return 0;
}

// ---------------------------------------------------------------------------
// Input
// ---------------------------------------------------------------------------

sf::Vector2f HospitalGui::toCanvas(float px, float py) const {
    return window_.mapPixelToCoords(sf::Vector2i(static_cast<int>(px), static_cast<int>(py)), canvas_);
}

void HospitalGui::setScale(float scale) {
    scale = std::max(kMinScale * 0.75f, std::min(kMaxScale * 1.25f, scale));
    if (std::fabs(scale - scale_) < 0.001f) return;
    scale_ = scale;
    window_.setSize(sf::Vector2u(scaled(kWidth, scale_), scaled(kHeight, scale_)));
    window_.setView(canvas_);   // same layout, new number of pixels
}

void HospitalGui::advance(int ticks) {
    hospital_.advance(ticks);
    scrollLog_ = 0;   // jump back to the newest events
    if (hospital_.finished()) autoPlay_ = false;
    refreshLookup();   // the old result points at last tick's state
}

void HospitalGui::handleKey(sf::Keyboard::Key key) {
    using K = sf::Keyboard::Key;
    if (key == K::Tab) {
        tab_ = (tab_ == Tab::Lookup) ? Tab::Tree : (tab_ == Tab::Tree ? Tab::Shifts : Tab::Lookup);
        queryFocused_ = false;
        return;
    }
    if (queryFocused_) {   // typing is handled in handleText
        if (key == K::Escape) queryFocused_ = false;
        return;
    }
    if (key == K::Equal || key == K::Add) setScale(scale_ + kScaleStep);           // zoom in
    else if (key == K::Hyphen || key == K::Subtract) setScale(scale_ - kScaleStep);   // zoom out
    else if (key == K::Num0) setScale(fitScale_);                                    // fit the screen
    else if (key == K::Space || key == K::N || key == K::Right) advance(1);
    else if (key == K::H) advance(simtime::kTicksPerHour);
    // Up = faster auto-play, Down = slower (seconds between ticks)
    else if (key == K::Up) autoSeconds_ = std::max(kAutoSecondsMin, autoSeconds_ - kAutoSecondsStep);
    else if (key == K::Down) autoSeconds_ = std::min(kAutoSecondsMax, autoSeconds_ + kAutoSecondsStep);
    else if (key == K::A) {
        autoPlay_ = !autoPlay_;
        autoClock_.restart();
    } else if (key == K::F) {
        tab_ = Tab::Lookup;
        queryFocused_ = true;
        swallowNextText_ = true;   // the same key press also sends an 'f' text event
    }
}

void HospitalGui::handleText(std::uint32_t unicode) {
    if (swallowNextText_) {
        swallowNextText_ = false;
        if (unicode == 'f' || unicode == 'F') return;
    }
    if (!queryFocused_) return;
    if (unicode == 8) {   // backspace
        if (!query_.empty()) query_.pop_back();
    } else if (unicode == 13 || unicode == 10) {   // enter
        runLookup();
    } else if (unicode >= 32 && unicode < 127 && query_.size() < 60) {
        query_ += static_cast<char>(unicode);
    }
}

void HospitalGui::handleClick(float x, float y) {
    queryFocused_ = false;
    if (btnStep_.contains(x, y)) advance(1);
    else if (btnHour_.contains(x, y)) advance(simtime::kTicksPerHour);
    else if (btnAuto_.contains(x, y)) {
        autoPlay_ = !autoPlay_;
        autoClock_.restart();
    } else if (tabLookup_.contains(x, y)) tab_ = Tab::Lookup;
    else if (tabTree_.contains(x, y)) tab_ = Tab::Tree;
    else if (tabShifts_.contains(x, y)) tab_ = Tab::Shifts;
    else if (tab_ == Tab::Lookup && queryBox_.contains(x, y)) queryFocused_ = true;
    else if (waitingBox_.contains(x, y) || doctorsBox_.contains(x, y)) clickRow(x, y);
}

// Clicking a waiting patient or a doctor looks them up by their full key
// (an exact B-Tree search plus a hash lookup) and shows the Lookup tab.
void HospitalGui::clickRow(float x, float y) {
    const bool waiting = waitingBox_.contains(x, y);
    const float rowH = waiting ? kWaitingRowH : kDoctorRowH;
    const Box& b = waiting ? waitingBox_ : doctorsBox_;
    const float top = b.y + 36.f;
    if (y < top) return;
    const int row = static_cast<int>((y - top) / rowH) + (waiting ? scrollWaiting_ : scrollDoctors_);
    std::string key;
    if (waiting) {
        std::vector<const Patient*> list = hospital_.waitingInPriorityOrder();
        if (row >= 0 && row < static_cast<int>(list.size())) key = list[row]->key().toString();
    } else {
        const auto& list = hospital_.doctors();
        if (row >= 0 && row < static_cast<int>(list.size())) key = list[row]->key().toString();
    }
    if (key.empty()) return;
    query_ = key;
    tab_ = Tab::Lookup;
    runLookup();
}

void HospitalGui::handleWheel(float x, float y, float delta) {
    int rows = delta > 0 ? -1 : 1;
    if (waitingBox_.contains(x, y)) scrollWaiting_ += rows;
    else if (doctorsBox_.contains(x, y)) scrollDoctors_ += rows;
    else if (logBox_.contains(x, y)) scrollLog_ += rows * 3;
    else if (rightBox_.contains(x, y)) {
        if (tab_ == Tab::Lookup) scrollCards_ = std::max(0.f, scrollCards_ + rows * 40.f);
        else if (tab_ == Tab::Tree) scrollTree_ = std::max(0.f, scrollTree_ + rows * 40.f);
        else scrollShifts_ = std::max(0.f, scrollShifts_ + rows * 40.f);
    }
}

void HospitalGui::runLookup() {
    lookup_ = hospital_.lookup(query_);
    hasLookup_ = true;
    scrollCards_ = 0.f;
}

void HospitalGui::refreshLookup() {
    if (hasLookup_) lookup_ = hospital_.lookup(lookup_.query);
}

// ---------------------------------------------------------------------------
// Drawing primitives
// ---------------------------------------------------------------------------

// Text is rasterised at the window's real pixel size (size * scale_) and then
// scaled back down to layout units, so zooming makes text bigger AND sharper
// rather than stretching small glyphs.
sf::Text HospitalGui::makeText(const std::string& s, unsigned size, sf::Color color) const {
    sf::String str = sf::String::fromUtf8(s.begin(), s.end());
    const unsigned px = scaled(static_cast<float>(std::max(size, kMinTextSize)), scale_);
#if HOSPITAL_SFML3
    sf::Text text(font_, str, px);
#else
    sf::Text text(str, font_, px);
#endif
    text.setFillColor(color);
    text.setScale(sf::Vector2f(1.f / scale_, 1.f / scale_));
    return text;
}

float HospitalGui::textWidth(const std::string& s, unsigned size) const {
    return boundsRight(makeText(s, size, kText).getLocalBounds()) / scale_;   // local bounds are unscaled
}

void HospitalGui::drawRect(const Box& b, sf::Color fill, sf::Color outline, float thickness) {
    sf::RectangleShape r(sf::Vector2f(b.w, b.h));
    r.setPosition(sf::Vector2f(b.x, b.y));
    r.setFillColor(fill);
    if (thickness > 0.f) {
        r.setOutlineColor(outline);
        r.setOutlineThickness(thickness);
    }
    window_.draw(r);
}

void HospitalGui::drawText(const std::string& s, float x, float y, unsigned size, sf::Color color, float maxWidth) {
    std::string shown = s;
    if (maxWidth > 0.f && textWidth(shown, size) > maxWidth) {
        // Trim whole UTF-8 characters until "text..." fits.
        while (!shown.empty() && textWidth(shown + "...", size) > maxWidth) {
            while (!shown.empty() && (static_cast<unsigned char>(shown.back()) & 0xC0) == 0x80) shown.pop_back();
            if (!shown.empty()) shown.pop_back();
        }
        shown += "...";
    }
    sf::Text t = makeText(shown, size, color);
    t.setPosition(sf::Vector2f(x, y));
    window_.draw(t);
}

void HospitalGui::drawTextRight(const std::string& s, float right, float y, unsigned size, sf::Color color) {
    drawText(s, right - textWidth(s, size), y, size, color);
}

void HospitalGui::drawTextCentered(const std::string& s, float cx, float y, unsigned size, sf::Color color) {
    drawText(s, cx - textWidth(s, size) / 2.f, y, size, color);
}

void HospitalGui::drawPanel(const Box& b, const std::string& title, const std::string& note) {
    drawRect(b, kPanel, kEdge, 1.f);
    if (!title.empty()) drawText(title, b.x + 12, b.y + 8, 16, kText, b.w - 24);
    if (!note.empty()) drawTextRight(note, b.right() - 12, b.y + 11, 12, kMuted);
}

void HospitalGui::beginClip(const Box& b) {
    const float W = static_cast<float>(kWidth), H = static_cast<float>(kHeight);
    sf::View view(makeFloatRect(b.x, b.y, b.w, b.h));   // same coordinates as the window...
    view.setViewport(makeFloatRect(b.x / W, b.y / H, b.w / W, b.h / H));   // ...drawn only inside b
    window_.setView(view);
}

void HospitalGui::endClip() { window_.setView(canvas_); }

void HospitalGui::drawButton(const Box& b, const std::string& label, bool active) {
    sf::Vector2i m = sf::Mouse::getPosition(window_);
    sf::Vector2f c = toCanvas(static_cast<float>(m.x), static_cast<float>(m.y));
    bool hover = b.contains(c.x, c.y);
    drawRect(b, active ? kAccent : (hover ? kButtonHover : kButton), kEdge, 1.f);
    drawTextCentered(label, b.x + b.w / 2.f, b.y + b.h / 2.f - 10.f, 14, active ? kDark : kText);
}

bool HospitalGui::isHighlighted(const PersonKey& key) const {
    if (!hasLookup_) return false;
    for (const Patient* p : lookup_.patients)
        if (p->key() == key) return true;
    for (const Doctor* d : lookup_.doctors)
        if (d->key() == key) return true;
    for (const HistoryMatch& h : lookup_.histories)
        if (h.key == key) return true;
    return false;
}

// ---------------------------------------------------------------------------
// Panels
// ---------------------------------------------------------------------------

void HospitalGui::draw() {
    window_.clear(kBg);
    drawHeader();
    drawWaiting();
    drawDoctors();
    drawLog();
    drawRightPanel();
    window_.display();
}

void HospitalGui::drawHeader() {
    drawText("Nota Hospital ER", 16, 8, 22, kText);
    std::string sub = hospital_.clock() + "   " +
                      (hospital_.finished() ? std::string("(all patients done)")
                                            : "(" + std::to_string(simtime::kMinutesPerTick) + " min per tick)");
    drawText(sub, 16, 38, 14, kMuted);

    HospitalStats s = hospital_.stats();
    const float sx = 262;
    drawText("Waiting " + std::to_string(s.waiting) + "     In treatment " + std::to_string(s.inTreatment) +
                 "     Discharged " + std::to_string(s.discharged) + "     Not arrived " +
                 std::to_string(s.notYetArrived),
             sx, 12, 14, kText, btnStep_.x - sx - 10);
    const int avgWaitMinutes = static_cast<int>(s.averageWaitTicks * simtime::kMinutesPerTick + 0.5);
    std::string line2 = "Critical " + std::to_string(s.wentCritical) + "   Worse " +
                        std::to_string(s.deteriorations) + "   Handoffs " + std::to_string(s.handoffs) +
                        "   Avg wait " + std::to_string(avgWaitMinutes) + "m   Doctors " +
                        std::to_string(s.doctorsOnDuty) + "/" + std::to_string(hospital_.doctors().size());
    drawText(line2, sx, 36, 14, s.wentCritical > 0 ? kWarn : kMuted, btnStep_.x - sx - 10);

    drawButton(btnStep_, "Next tick  [Space]", false);
    drawButton(btnHour_, "+1 hour  [H]", false);
    // Show the current auto-play speed (seconds per tick) with one decimal.
    const int tenths = static_cast<int>(autoSeconds_ * 10.f + 0.5f);
    const std::string speed = std::to_string(tenths / 10) + "." + std::to_string(tenths % 10) + "s";
    drawButton(btnAuto_, autoPlay_ ? "Auto: " + speed + " [A]" : "Auto: off  [A]", autoPlay_);
}

void HospitalGui::drawWaiting() {
    const Box& b = waitingBox_;
    const int now = hospital_.tick();
    std::vector<const Patient*> waiting = hospital_.waitingInPriorityOrder();

    const float rowH = kWaitingRowH, top = b.y + 36.f;
    const int visible = static_cast<int>((b.h - 40.f) / rowH);
    const int n = static_cast<int>(waiting.size());
    clampScroll(scrollWaiting_, n, visible);
    std::string note = (n > visible) ? "rows " + std::to_string(scrollWaiting_ + 1) + "-" +
                                           std::to_string(std::min(n, scrollWaiting_ + visible)) + " of " +
                                           std::to_string(n) + " (scroll)"
                                     : "seen top to bottom; click for details";
    drawPanel(b, "Waiting room (" + std::to_string(n) + ")", note);
    if (n == 0) drawText("No one is waiting.", b.x + 14, top + 6, 14, kMuted);

    for (int i = 0; i < visible && scrollWaiting_ + i < n; ++i) {
        const int idx = scrollWaiting_ + i;
        const Patient& p = *waiting[idx];
        const float y = top + i * rowH;
        drawRect({b.x + 6, y, b.w - 12, rowH - 4}, p.isCritical() ? kCriticalRow : (idx % 2 ? kRowAlt : kPanel));

        drawRect({b.x + 12, y + 5, 28, 28}, conditionColor(p.condition()));
        drawTextCentered(std::to_string(p.condition()), b.x + 26, y + 9, 15, kDark);

        drawText(std::to_string(idx + 1) + ". " + p.name() + ", " + std::to_string(p.age()), b.x + 50, y + 2, 15,
                 kText, 176);
        // Decline rate, and how far they have got worse since arriving (e.g. "fast 4->7").
        std::string trend = toString(p.declineRate());
        if (p.condition() != p.initialCondition())
            trend += " " + std::to_string(p.initialCondition()) + "->" + std::to_string(p.condition());
        drawText(trend, b.x + 230, y + 5, 12, declineColor(p.declineRate()));
        drawTextRight("waited " + simtime::formatDuration(p.ticksWaited(now)), b.right() - 14, y + 4, 13, kMuted);
        drawText(p.ailment(), b.x + 50, y + 21, 12, kMuted, p.isReturning() ? 208 : 260);
        if (p.isReturning()) drawText("history", b.x + 266, y + 21, 11, kHistory);
        if (p.isCritical()) {
            drawTextRight("CRITICAL", b.right() - 14, y + 21, 12, kBad);
        } else {
            int left = p.ticksUntilCritical(now);
            drawTextRight("limit " + simtime::formatDuration(left), b.right() - 14, y + 21, 12,
                          left <= 2 ? kWarn : kMuted);
        }
    }
}

void HospitalGui::drawDoctors() {
    const Box& b = doctorsBox_;
    const auto& doctors = hospital_.doctors();

    const float rowH = kDoctorRowH, top = b.y + 36.f;
    const int visible = static_cast<int>((b.h - 40.f) / rowH);
    const int n = static_cast<int>(doctors.size());
    clampScroll(scrollDoctors_, n, visible);
    drawPanel(b, "Doctors", n > visible ? "scroll for more; click for details" : "click for details");

    for (int i = 0; i < visible && scrollDoctors_ + i < n; ++i) {
        const Doctor& d = *doctors[scrollDoctors_ + i];
        const float y = top + i * rowH;
        const bool onShift = d.onDuty();
        sf::Color stripe = d.isBusy() ? kAccent : (onShift ? kGood : kEdge);
        drawRect({b.x + 6, y, b.w - 12, rowH - 4}, (scrollDoctors_ + i) % 2 ? kRowAlt : kPanel);
        drawRect({b.x + 6, y, 4, rowH - 4}, stripe);

        sf::Color nameColor = (onShift || d.isBusy()) ? kText : kMuted;
        drawText("Dr. " + d.name(), b.x + 18, y + 1, 15, nameColor, 220);

        // Skill as a 10-segment bar.
        const float barX = b.right() - 14 - 10 * 7.f;
        drawTextRight("skill " + std::to_string(d.skill()), barX - 6, y + 3, 12, kMuted);
        for (int s = 0; s < 10; ++s)
            drawRect({barX + s * 7.f, y + 6, 5, 10}, s < d.skill() ? (onShift ? kAccent : kMuted) : kEdge);

        std::string status;
        sf::Color statusColor;
        if (d.isBusy()) {
            const Patient& p = *d.currentPatient();
            status = "Treating " + p.name() + ", level " + std::to_string(p.condition()) + " - " +
                     simtime::formatDuration(d.ticksRemaining()) + " left";
            statusColor = kAccent;
        } else if (onShift) {
            const int end = hospital_.scheduler().currentEndFor(&d);
            status = end >= 0 ? "Available until " + simtime::formatHHMM(simtime::minuteOfDay(end)) : "Available";
            statusColor = kGood;
        } else {
            const int next = hospital_.scheduler().nextStartFor(&d);
            status = next >= 0 ? "Off duty - back " + simtime::formatClock(next) : "Off duty";
            statusColor = kMuted;
        }
        drawText(d.shiftString(), b.x + 18, y + 18, 12, kMuted);
        drawText(status, b.x + 100, y + 18, 12, statusColor, b.w - 120);
    }
}

void HospitalGui::drawLog() {
    const Box& b = logBox_;
    const auto& log = hospital_.log();
    const float lineH = 20.f, top = b.y + 34.f;
    const int visible = static_cast<int>((b.h - 40.f) / lineH);
    const int n = static_cast<int>(log.size());
    clampScroll(scrollLog_, n, visible);
    drawPanel(b, "Event log (newest first)", "Space: tick   H: +1 h   A: auto   F: search   +/-: zoom");

    for (int i = 0; i < visible; ++i) {
        int idx = n - 1 - (scrollLog_ + i);
        if (idx < 0) break;
        const std::string& line = log[idx];
        sf::Color c = kText;
        if (line.find("CRITICAL") != std::string::npos) c = kBad;
        else if (line.find("Worse:") != std::string::npos || line.find("Handed back") != std::string::npos) c = kWarn;
        else if (line.find("Returning") != std::string::npos || line.find("chart") != std::string::npos ||
                 line.find("Follow-up") != std::string::npos)
            c = kHistory;
        else if (line.find("discharged") != std::string::npos) c = kGood;
        else if (line.find("shift") != std::string::npos) c = kMuted;
        else if (line.find("is seeing") != std::string::npos) c = kAccent;
        drawText(line, b.x + 12, top + i * lineH, 14, c, b.w - 24);
    }
}

void HospitalGui::drawRightPanel() {
    drawPanel(rightBox_, "");
    drawButton(tabLookup_, "Lookup", tab_ == Tab::Lookup);
    drawButton(tabTree_, "B-Trees", tab_ == Tab::Tree);
    drawButton(tabShifts_, "Shifts", tab_ == Tab::Shifts);

    Box area{rightBox_.x + 12, rightBox_.y + 48, rightBox_.w - 24, rightBox_.h - 56};
    if (tab_ == Tab::Lookup) drawLookup(area);
    else if (tab_ == Tab::Tree) drawTreeView(area);
    else drawShifts(area);
}

void HospitalGui::drawLookup(const Box& area) {
    // Search box
    drawRect(queryBox_, kInput, queryFocused_ ? kAccent : kEdge, queryFocused_ ? 2.f : 1.f);
    if (query_.empty() && !queryFocused_) {
        drawText("Click here (or press F) and type a name", queryBox_.x + 10, queryBox_.y + 7, 14, kMuted);
    } else {
        bool caret = queryFocused_ && static_cast<int>(blinkClock_.getElapsedTime().asSeconds() * 2) % 2 == 0;
        drawText(query_ + (caret ? "|" : ""), queryBox_.x + 10, queryBox_.y + 7, 15, kText, queryBox_.w - 20);
    }
    float y = queryBox_.bottom() + 8;
    drawText("e.g.  Robert    or    Robert Chen, 1959-04-22", area.x, y, 12, kMuted, area.w);
    y += 24;

    if (!hasLookup_) {
        const char* lines[] = {
            "Searches the people in the hospital now (patient",
            "and doctor B-Trees) and every patient's visit",
            "history (hash table).",
            "",
            "A name prefix range-searches the B-Trees and scans",
            "the history keys.",
            "",
            "\"name, date of birth\" is the full key (an age",
            "may be typed too but is ignored, since it changes",
            "on birthdays): one search in each B-Tree and one",
            "hash lookup. A patient's history is a stack,",
            "listed newest first; the top entry is what a",
            "doctor sees when they open the chart.",
            "",
            "Try: Robert Chen, 1959-04-22   or   Arthur.",
            "Or click any patient or doctor on the left.",
            "Press Enter to search. Matches are also highlighted",
            "in the B-Trees tab."};
        for (const char* l : lines) {
            drawText(l, area.x, y, 13, kMuted);
            y += 19;
        }
        return;
    }

    drawText(lookup_.message, area.x, y, 14, lookup_.ok ? kText : kBad, area.w);
    y += 20;
    if (lookup_.exact) {
        drawText("Patient B-Tree: " + std::to_string(lookup_.patientNodesVisited) + " of " +
                     std::to_string(hospital_.patientTree().nodeCount()) + " nodes visited.  Doctor B-Tree: " +
                     std::to_string(lookup_.doctorNodesVisited) + ".",
                 area.x, y, 12, kMuted, area.w);
        y += 16;
        drawText("History hash table: " + std::to_string(lookup_.historyKeysCompared) +
                     " key(s) compared in 1 of " + std::to_string(hospital_.history().bucketCount()) + " buckets.",
                 area.x, y, 12, kMuted, area.w);
        y += 18;
    }

    // Result cards, scrolled by pixels and clipped to the list area:
    // patients in the hospital, doctors on duty, then visit histories.
    const Box list{area.x, y + 2, area.w, area.bottom() - y - 2};
    const float cardH = 88.f, gap = 8.f;
    float total = 0.f;
    total += (cardH + gap) * static_cast<float>(lookup_.patients.size() + lookup_.doctors.size());
    for (const HistoryMatch& m : lookup_.histories) total += historyCardHeight(m) + gap;
    if (lookup_.ok && total == 0.f) {
        drawText("Nobody matched.", list.x, list.y + 4, 13, kMuted);
        return;
    }
    scrollCards_ = std::min(scrollCards_, std::max(0.f, total - list.h));
    if (total > list.h) drawTextRight("scroll for more", area.right(), y - 18, 12, kMuted);

    beginClip(list);
    float cy = list.y - scrollCards_;
    for (const Patient* p : lookup_.patients) {
        drawRect({list.x, cy, list.w, cardH}, kRowAlt, kEdge, 1.f);
        drawPatientCard(*p, list.x, cy, list.w);
        cy += cardH + gap;
    }
    for (const Doctor* d : lookup_.doctors) {
        drawRect({list.x, cy, list.w, cardH}, kRowAlt, kEdge, 1.f);
        drawDoctorCard(*d, list.x, cy, list.w);
        cy += cardH + gap;
    }
    for (const HistoryMatch& m : lookup_.histories) {
        const float h = historyCardHeight(m);
        if (cy + h >= list.y && cy <= list.bottom()) drawHistoryCard(m, list.x, cy, list.w);
        cy += h + gap;
    }
    endClip();
}

void HospitalGui::drawPatientCard(const Patient& p, float x, float y, float w) {
    const int now = hospital_.tick();
    drawRect({x + 10, y + 10, 26, 26}, conditionColor(p.condition()));
    drawTextCentered(std::to_string(p.condition()), x + 23, y + 13, 14, kDark);
    drawText("In hospital: " + p.name(), x + 46, y + 6, 15, kText, w - 56);
    drawText("Age " + std::to_string(p.age()) + "   DOB " + p.dob() + "   " + p.ailment(), x + 46, y + 26, 12, kMuted,
             w - 56);

    std::string status;
    sf::Color c = kText;
    switch (p.status()) {
        case PatientStatus::Waiting:
            status = "Waiting " + simtime::formatDuration(p.ticksWaited(now));
            if (p.isCritical()) status += " - CRITICAL";
            else status += " - limit in " + simtime::formatDuration(p.ticksUntilCritical(now));
            c = p.isCritical() ? kBad : kWarn;
            break;
        case PatientStatus::InTreatment:
            status = "In treatment with Dr. " + p.doctor()->name();
            c = kAccent;
            break;
        case PatientStatus::Discharged:
            status = "Discharged " + simtime::formatClock(p.dischargeTick());
            c = kGood;
            break;
        case PatientStatus::NotArrived:
            status = "Not arrived yet";
            c = kMuted;
            break;
    }
    drawText(status, x + 12, y + 46, 13, c, w - 24);
    std::string info = "Arrived " + simtime::formatClock(p.arrivalTick()) + " at level " +
                       std::to_string(p.initialCondition()) + ", " + toString(p.declineRate()) + " decline";
    if (p.timesWorsened() > 0) info += ", worse " + std::to_string(p.timesWorsened()) + "x";
    if (p.handoffs() > 0) info += ", " + std::to_string(p.handoffs()) + " handoff(s)";
    drawText(info, x + 12, y + 66, 12, kMuted, w - 24);
}

void HospitalGui::drawDoctorCard(const Doctor& d, float x, float y, float w) {
    const bool onShift = d.onDuty();
    drawRect({x + 10, y + 10, 26, 26}, onShift ? kGood : kEdge);
    drawTextCentered("Dr", x + 23, y + 13, 13, kDark);
    drawText("On duty: Dr. " + d.name(), x + 46, y + 6, 15, kText, w - 56);
    drawText("Age " + std::to_string(d.age()) + "   DOB " + d.dob() + "   Skill " + std::to_string(d.skill()) + "/10",
             x + 46, y + 26, 12, kMuted, w - 56);
    std::string status = d.isBusy() ? "Treating " + d.currentPatient()->name() + " (" +
                                          simtime::formatDuration(d.ticksRemaining()) + " left)"
                                    : (onShift ? "Available" : "Off duty");
    drawText(status, x + 12, y + 46, 13, d.isBusy() ? kAccent : (onShift ? kGood : kMuted), w - 24);
    drawText("Shift " + d.shiftString() + "   Patients seen: " + std::to_string(d.patientsSeen()), x + 12, y + 66, 12,
             kMuted, w - 24);
}

// Header (2 lines) + 2 lines per visit.
float HospitalGui::historyCardHeight(const HistoryMatch& m) const {
    return 46.f + 38.f * static_cast<float>(m.visits->size()) + 6.f;
}

void HospitalGui::drawHistoryCard(const HistoryMatch& m, float x, float y, float w) {
    const float h = historyCardHeight(m);
    drawRect({x, y, w, h}, kRowAlt, kEdge, 1.f);
    drawRect({x, y, 4, h}, kHistory);
    drawText("History: " + m.key.toString(), x + 12, y + 6, 15, kText, w - 24);
    drawText(std::to_string(m.visits->size()) + " visit(s), newest first (a stack: top = latest)", x + 12, y + 26, 12,
             kMuted, w - 24);

    float vy = y + 46.f;
    for (std::size_t i = 0; i < m.visits->size(); ++i) {
        const Visit& v = m.visits->fromTop(i);
        if (i > 0) drawRect({x + 12, vy - 3, w - 24, 1}, kEdge);
        float tx = x + 12;
        if (i == 0) {   // the entry peek() returns
            drawRect({tx, vy + 1, 30, 15}, kHistory);
            drawTextCentered("TOP", tx + 15, vy + 1, 11, kDark);
            tx += 36;
        }
        std::string when = v.date + (v.time.empty() ? "" : " " + v.time);
        drawText(when, tx, vy, 12, i == 0 ? kText : kMuted);
        float dx = tx + textWidth(when, 12) + 10;
        std::string diag = v.diagnosis;
        if (v.worstLevel >= 0) diag += " (level " + std::to_string(v.arrivalLevel) +
                                       (v.worstLevel != v.arrivalLevel ? "->" + std::to_string(v.worstLevel) : "") + ")";
        drawText(diag, dx, vy, 12, i == 0 ? kText : kMuted, x + w - 12 - dx);

        std::string line2 = v.treatment;
        if (!v.doctor.empty()) line2 += "  - Dr. " + v.doctor;
        if (!v.followUpOf.empty()) line2 = "Follow-up to " + v.followUpOf + ": " + line2;
        drawText(line2, x + 12, vy + 17, 12, v.followUpOf.empty() ? kMuted : kHistory, w - 24);
        vy += 38.f;
    }
}

// ---------------------------------------------------------------------------
// Shifts view (Addition 3)
// ---------------------------------------------------------------------------

void HospitalGui::drawShifts(const Box& area) {
    const ShiftScheduler& sched = hospital_.scheduler();
    const std::vector<const Doctor*> pool = hospital_.availableDoctorsInPriorityOrder();
    const std::vector<ShiftEvent> ends = sched.upcomingEnds();
    const std::vector<ShiftEvent> starts = sched.upcomingStarts();
    std::vector<const Doctor*> allDay;
    for (const auto& d : hospital_.doctors())
        if (d->worksAllDay()) allDay.push_back(d.get());

    const float rowH = 20.f;
    // Total height: 3 section headers + their rows + notes.
    const float total = 3 * 42.f + rowH * static_cast<float>(std::max<std::size_t>(1, pool.size()) +
                                                            std::max<std::size_t>(1, ends.size() + allDay.size()) +
                                                            std::max<std::size_t>(1, starts.size())) + 70.f;
    scrollShifts_ = std::min(scrollShifts_, std::max(0.f, total - area.h));

    beginClip(area);
    float y = area.y - scrollShifts_;

    auto header = [&](const std::string& title, const std::string& sub) {
        drawText(title, area.x, y, 14, kText, area.w);
        drawText(sub, area.x, y + 18, 11, kMuted, area.w);
        y += 38.f;
    };

    header("Available doctors (" + std::to_string(pool.size()) + ")",
           "Priority queue by skill. The top takes the sickest patient.");
    if (pool.empty()) {
        drawText("Everyone on duty is busy.", area.x + 8, y, 12, kMuted);
        y += rowH;
    }
    for (std::size_t i = 0; i < pool.size(); ++i) {
        const Doctor& d = *pool[i];
        drawText(std::to_string(i + 1) + ". Dr. " + d.name(), area.x + 8, y, 13, i == 0 ? kGood : kText, 220);
        const float barX = area.right() - 10 * 7.f;
        for (int s = 0; s < 10; ++s) drawRect({barX + s * 7.f, y + 4, 5, 10}, s < d.skill() ? kAccent : kEdge);
        drawTextRight("skill " + std::to_string(d.skill()), barX - 6, y + 1, 12, kMuted);
        y += rowH;
    }
    y += 4.f;

    header("On duty now (" + std::to_string(ends.size() + allDay.size()) + ")",
           "Min-heap by shift end. Ending mid-treatment = handoff.");
    for (const ShiftEvent& e : ends) {
        const Doctor& d = *e.doctor;
        drawText("ends " + simtime::formatClock(e.tick), area.x + 8, y, 12, kWarn);
        std::string who = "Dr. " + d.name() + (d.isBusy() ? "  (treating " + d.currentPatient()->name() + ")" : "");
        drawText(who, area.x + 128, y, 12, d.isBusy() ? kAccent : kText, area.w - 128);
        y += rowH;
    }
    for (const Doctor* d : allDay) {
        drawText("24 hours", area.x + 8, y, 12, kMuted);
        drawText("Dr. " + d->name(), area.x + 128, y, 12, kText, area.w - 128);
        y += rowH;
    }
    if (ends.empty() && allDay.empty()) {
        drawText("Nobody is on duty.", area.x + 8, y, 12, kBad);
        y += rowH;
    }
    y += 4.f;

    header("Shift start queue (" + std::to_string(starts.size()) + ")",
           "FIFO queue. A started shift rejoins the back for tomorrow.");
    for (std::size_t i = 0; i < starts.size(); ++i) {
        const ShiftEvent& e = starts[i];
        drawText(simtime::formatClock(e.tick), area.x + 8, y, 12, i == 0 ? kGood : kMuted);
        drawText("Dr. " + e.doctor->name() + "  " + e.doctor->shiftString(), area.x + 128, y, 12, kText,
                 area.w - 128);
        y += rowH;
    }
    y += 10.f;
    const HospitalStats st = hospital_.stats();
    drawText("Handoffs so far: " + std::to_string(st.handoffs) + ".   Doctor B-Tree: " +
                 std::to_string(hospital_.doctorTree().size()) + " on duty.",
             area.x, y, 12, kMuted, area.w);
    endClip();
}

// ---------------------------------------------------------------------------
// B-Tree view
// ---------------------------------------------------------------------------

void HospitalGui::drawTreeView(const Box& area) {
    // Copy each tree's nodes (level by level) so both trees use the same drawing code.
    std::vector<std::pair<int, std::vector<PersonKey>>> doctorNodes, patientNodes;
    hospital_.doctorTree().forEachNodeByLevel([&](int depth, const std::vector<Hospital::DoctorTree::Entry>& es) {
        std::vector<PersonKey> keys;
        for (const auto& e : es) keys.push_back(e.key);
        doctorNodes.push_back({depth, keys});
    });
    hospital_.patientTree().forEachNodeByLevel([&](int depth, const std::vector<Hospital::PatientTree::Entry>& es) {
        std::vector<PersonKey> keys;
        for (const auto& e : es) keys.push_back(e.key);
        patientNodes.push_back({depth, keys});
    });

    const auto& dt = hospital_.doctorTree();
    const auto& pt = hospital_.patientTree();
    auto deletes = [](const auto& stats) {
        return std::to_string(stats.deletes) + " deletes, " + std::to_string(stats.borrows) + " borrows, " +
               std::to_string(stats.merges) + " merges, " + std::to_string(stats.rootShrinks) + " shrinks";
    };
    float y = area.y - scrollTree_;
    if (y >= area.y) drawText("Only people in the hospital now. Discharged patients and off-duty", area.x, y, 12, kMuted);
    y += 16;
    if (y >= area.y) drawText("doctors are deleted (their history stays in the hash table).", area.x, y, 12, kMuted);
    y += 22;
    if (y >= area.y) drawText("Doctor tree: " + deletes(dt.deleteStats()), area.x, y, 12, kHistory, area.w);
    y += 16;
    if (y >= area.y) drawText("Patient tree: " + deletes(pt.deleteStats()), area.x, y, 12, kHistory, area.w);
    y += 24;
    y = drawTreeLevels("Doctor B-Tree (t = " + std::to_string(Hospital::kBTreeDegree) + "): " +
                           std::to_string(dt.size()) + " keys, " + std::to_string(dt.nodeCount()) + " nodes, height " +
                           std::to_string(dt.height()),
                       doctorNodes, area, y);
    y += 14;
    y = drawTreeLevels("Patient B-Tree (t = " + std::to_string(Hospital::kBTreeDegree) + "): " +
                           std::to_string(pt.size()) + " keys, " + std::to_string(pt.nodeCount()) + " nodes, height " +
                           std::to_string(pt.height()),
                       patientNodes, area, y);

    // Stop scrolling once the bottom of the drawing is in view.
    float contentBottom = y + scrollTree_;
    scrollTree_ = std::min(scrollTree_, std::max(0.f, contentBottom - area.bottom() + 10));
}

float HospitalGui::drawTreeLevels(const std::string& title,
                                  const std::vector<std::pair<int, std::vector<PersonKey>>>& nodes, const Box& area,
                                  float y) {
    auto visible = [&](float top, float h) { return top >= area.y && top + h <= area.bottom(); };
    const unsigned keySize = 11;
    const float nodeH = 20.f, pad = 5.f, sep = 9.f;

    if (visible(y, 20)) drawText(title, area.x, y, 13, kText, area.w);
    y += 22;
    if (nodes.empty() || nodes.front().second.empty()) {
        if (visible(y, 16)) drawText("(empty)", area.x, y, 12, kMuted);
        return y + 18;
    }

    int currentDepth = -1;
    float x = area.x;
    for (const auto& node : nodes) {
        if (node.first != currentDepth) {   // new level
            currentDepth = node.first;
            if (currentDepth > 0) y += nodeH + 6;
            if (visible(y, 14)) drawText("Level " + std::to_string(currentDepth), area.x, y, 11, kMuted);
            y += 15;
            x = area.x;
        }
        // Width of this node's keys.
        float w = pad;
        for (std::size_t i = 0; i < node.second.size(); ++i)
            w += textWidth(shortLabel(node.second[i]), keySize) + (i + 1 < node.second.size() ? sep : 0.f);
        w += pad;
        if (x > area.x && x + w > area.right()) {   // wrap to the next row
            x = area.x;
            y += nodeH + 4;
        }
        if (visible(y, nodeH)) {
            drawRect({x, y, w, nodeH}, kInput, kEdge, 1.f);
            float kx = x + pad;
            for (std::size_t i = 0; i < node.second.size(); ++i) {
                const PersonKey& k = node.second[i];
                std::string label = shortLabel(k);
                drawText(label, kx, y + 3, keySize, isHighlighted(k) ? kWarn : kText);
                kx += textWidth(label, keySize);
                if (i + 1 < node.second.size()) {
                    drawRect({kx + sep / 2.f - 0.5f, y + 3, 1, nodeH - 6}, kEdge);
                    kx += sep;
                }
            }
        }
        x += w + 6;
    }
    return y + nodeH + 4;
}
