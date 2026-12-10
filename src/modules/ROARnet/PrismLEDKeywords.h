#pragma once

#include <cstddef>
#include <cstdint>
#include <goBILDA_Prism.h>

// Hardware configuration for the goBILDA Prism RGB LED Driver
static constexpr uint8_t PRISM_I2C_ADDRESS = 0x38;
static constexpr uint8_t PRISM_LED_COUNT = 12;

// Animation modes supported by PrismLEDModule
enum class PrismLEDAnimation : uint8_t {
    SOLID,              // Solid color across all LEDs
    BLINK,              // Standard blink (1000 ms period, 50% duty)
    URGENT_BLINK,       // Keeps the last active color and blinks rapidly (400 ms period) to indicate urgency
    PULSE,              // Smooth breathing pulse
    DROID_SCAN,         // Scanning eye with trails
    SPARKLE,            // Twinkling sparkle effect
    RAINBOW,            // Moving rainbow across the strip (ignores color column)
    POLICE_LIGHTS,      // Emergency red/white/blue pattern (ignores color column)
    MATCH_ALT_RED_BLUE, // 6 alternating 2-LED Red/Blue pairs blinking at opposite 1-second intervals
    OFF                 // Turns all LEDs off
};

struct PrismKeywordEntry {
    const char *keyword;         // Case-insensitive substring matched against incoming text messages
    Color color;                 // Primary LED color (fallback color for URGENT_BLINK if no color was set yet)
    PrismLEDAnimation animation; // Animation to run on the 12-LED strip
    uint32_t timeoutSec;         // Auto-off timeout in seconds (0 = stay on until next keyword)
    uint8_t brightness;          // Strip brightness: 0 to 100
};

// FIRST FTC / FRC Event Keyword Lookup Table (ROARnet)
// Entries are checked in order from top to bottom; the first matching keyword wins.
// Available predefined colors include: Color::Red, Color::Green, Color::Blue, Color::Yellow,
// Color::Orange, Color::Amber, Color::Gold, Color::Purple, Color::Magenta, Color::Cyan,
// Color::White, Color::Black, or custom Color(r, g, b).
static const PrismKeywordEntry PRISM_KEYWORD_TABLE[] = {
    // keyword      color           animation                              timeoutSec  brightness
    // --- Queuing & Match Status (typically sent via DM to a team's node) ---
    {"!soon",       Color::Yellow,  PrismLEDAnimation::PULSE,              0,          80},  // Get ready, queuing soon
    {"!queue",      Color::Red,     PrismLEDAnimation::SOLID,              0,          90},  // Make your way to the queue
    {"!now",        Color::Red,     PrismLEDAnimation::URGENT_BLINK,       0,          100}, // Need you in queue line NOW (blinks last color)
    {"!urgent",     Color::Red,     PrismLEDAnimation::URGENT_BLINK,       0,          100}, // Alias for !now (blinks last color)
    {"!match",      Color::Red,     PrismLEDAnimation::MATCH_ALT_RED_BLUE, 300,        100}, // Competing in a match now (5 min timeout)

    // --- Event-Wide Breaks & Transitions (typically sent via channel broadcast) ---
    {"!lunch",      Color::Cyan,    PrismLEDAnimation::PULSE,              0,          70},  // Break: lunch time
    {"!playoffs",   Color::Purple,  PrismLEDAnimation::SPARKLE,            0,          80},  // Break: setting up for playoffs
    {"!return",     Color::Magenta, PrismLEDAnimation::BLINK,              0,          100}, // Please return Meshtastic hardware

    // --- Additional FTC / FRC Event Commands ---
    {"!judge",      Color::Gold,    PrismLEDAnimation::PULSE,              0,          80},  // Judges visiting / report to judging
    {"!inspect",    Color::Orange,  PrismLEDAnimation::DROID_SCAN,         0,          80},  // Robot or field inspection needed
    {"!alliance",   Color::Gold,    PrismLEDAnimation::SPARKLE,            0,          90},  // Send rep for Alliance Selection
    {"!meeting",    Color::Blue,    PrismLEDAnimation::PULSE,              0,          80},  // Drivers' meeting / opening ceremonies
    {"!delay",      Color::Amber,   PrismLEDAnimation::BLINK,              0,          80},  // Field reset / match hold
    {"!award",      Color::White,   PrismLEDAnimation::RAINBOW,            0,          80},  // Awards / closing ceremonies
    {"!test",       Color::White,   PrismLEDAnimation::RAINBOW,            10,         80},  // Morning radio/LED check (10s)

    // --- Standby & Off ---
    {"!standby",    Color::Green,   PrismLEDAnimation::SOLID,              0,          10},  // Dim "unit online" indicator
    {"!clear",      Color::Black,   PrismLEDAnimation::OFF,                0,          0},   // Turn LEDs off
    {"!off",        Color::Black,   PrismLEDAnimation::OFF,                0,          0},   // Turn LEDs off
};

static constexpr size_t PRISM_KEYWORD_COUNT = sizeof(PRISM_KEYWORD_TABLE) / sizeof(PRISM_KEYWORD_TABLE[0]);
