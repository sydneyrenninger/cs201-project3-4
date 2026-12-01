// Gui.h
//
// Contributors:
//   GUI: Long Huynh (Project 3 window; Project 4 lookup panel, history cards and GUI updates)
//
// SFML front end for the hospital simulation. The window shows:
//   - a header with the clock, statistics and time-control buttons
//   - the waiting room in priority order, color coded green (0) to red (10),
//     with each patient's decline rate and how far they have got worse
//   - every doctor with their skill, shift and current patient / duty status
//   - an event log
//   - a right-hand panel with three tabs:
//       Lookup  - type a name, or name + age + date of birth, to search the
//                 active B-Trees and the history hash table; a patient's
//                 visits are listed newest first (top of their stack first)
//       B-Trees - a live drawing of both B-Trees, with insert/delete counts
//       Shifts  - the available-doctor priority queue, the shift-end heap and
//                 the shift-start queue
//
// Controls: Space/N = next tick, H = +1 hour, A = auto-play, F = search box,
//           Up/Down = faster/slower auto-play, Tab = next tab,
//           click a patient or doctor = look them up, mouse wheel = scroll a panel,
//           + / - = zoom the whole window in or out, 0 = fit the screen.
//
// Zoom: everything is laid out on a fixed 1320 x 720 canvas, and the window
// shows that canvas scaled to fit the screen (or to --scale N). Text is
// rendered at the scaled size, so it stays sharp instead of being stretched.
// Works with SFML 2.5+ and SFML 3.x.
#pragma once

#include <SFML/Graphics.hpp>

#include <cstdint>
#include <string>
#include <vector>

#include "Hospital.h"

class HospitalGui {
public:
    // scale 0 picks the largest zoom that fits the screen (between 1 and 2).
    explicit HospitalGui(Hospital& hospital, float scale = 0.f);

    // Opens the window and runs until it is closed. Returns a process exit code.
    int run();

private:
    struct Box {
        float x, y, w, h;
        bool contains(float px, float py) const { return px >= x && px < x + w && py >= y && py < y + h; }
        float right() const { return x + w; }
        float bottom() const { return y + h; }
    };
    enum class Tab { Lookup, Tree, Shifts };

    // Input
    void handleKey(sf::Keyboard::Key key);
    void handleText(std::uint32_t unicode);
    void handleClick(float x, float y);
    void clickRow(float x, float y);   // look up the clicked patient/doctor
    void handleWheel(float x, float y, float delta);
    void setScale(float scale);                        // resizes the window, keeps the layout
    sf::Vector2f toCanvas(float px, float py) const;   // window pixels -> layout coordinates
    void advance(int ticks);
    void runLookup();
    void refreshLookup();   // re-runs the last search so it shows the current tick

    // Drawing
    void draw();
    void drawHeader();
    void drawWaiting();
    void drawDoctors();
    void drawLog();
    void drawRightPanel();
    void drawLookup(const Box& area);
    void drawPatientCard(const Patient& p, float x, float y, float w);
    void drawDoctorCard(const Doctor& d, float x, float y, float w);
    float historyCardHeight(const HistoryMatch& m) const;
    void drawHistoryCard(const HistoryMatch& m, float x, float y, float w);
    void drawShifts(const Box& area);
    void drawTreeView(const Box& area);
    float drawTreeLevels(const std::string& title, const std::vector<std::pair<int, std::vector<PersonKey>>>& nodes,
                         const Box& area, float y);

    // Drawing primitives
    sf::Text makeText(const std::string& s, unsigned size, sf::Color color) const;
    float textWidth(const std::string& s, unsigned size) const;
    void drawRect(const Box& b, sf::Color fill, sf::Color outline = sf::Color::Transparent, float thickness = 0.f);
    void drawText(const std::string& s, float x, float y, unsigned size, sf::Color color, float maxWidth = 0.f);
    void drawTextRight(const std::string& s, float right, float y, unsigned size, sf::Color color);
    void drawTextCentered(const std::string& s, float cx, float y, unsigned size, sf::Color color);
    void drawPanel(const Box& b, const std::string& title, const std::string& note = "");
    // Everything drawn between beginClip and endClip is cut off at the box
    // edges (an sf::View with a matching viewport), for scrolling lists.
    void beginClip(const Box& b);
    void endClip();
    void drawButton(const Box& b, const std::string& label, bool active);
    bool isHighlighted(const PersonKey& key) const;

    Hospital& hospital_;
    float scale_;          // window pixels per layout unit (declared before window_)
    float fitScale_;       // the zoom that fits the screen, for the 0 key
    sf::RenderWindow window_;
    sf::View canvas_;      // the fixed 1320 x 720 layout, stretched over the window
    sf::Font font_;
    std::string fontPath_;

    // Layout (fixed window size)
    Box btnStep_, btnHour_, btnAuto_;
    Box waitingBox_, doctorsBox_, logBox_, rightBox_;
    Box tabLookup_, tabTree_, tabShifts_, queryBox_;

    // State
    Tab tab_ = Tab::Lookup;
    bool autoPlay_ = false;
    float autoSeconds_ = 0.5f;   // seconds between ticks while auto-play is on (Up/Down keys)
    sf::Clock autoClock_;
    sf::Clock blinkClock_;
    std::string query_;
    bool queryFocused_ = false;
    bool swallowNextText_ = false;
    bool hasLookup_ = false;
    LookupResult lookup_;

    // Scroll positions (rows for lists, pixels for the tree view)
    int scrollWaiting_ = 0;
    int scrollDoctors_ = 0;
    int scrollLog_ = 0;
    float scrollCards_ = 0.f;
    float scrollTree_ = 0.f;
    float scrollShifts_ = 0.f;
};
