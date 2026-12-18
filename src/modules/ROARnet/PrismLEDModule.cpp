#include "configuration.h"

#ifdef ENABLE_PRISM_LED_MODULE

#include "NodeDB.h"
#include "PrismLEDKeywords.h"
#include "PrismLEDModule.h"

#include <Arduino.h>
#include <Wire.h>
#include <ctype.h>
#include <string.h>

PrismLEDModule *prismLEDModule = nullptr;

// The goBILDA library object that talks to the Prism over I2C
static goBILDA::Prism prism(&Wire, PRISM_I2C_ADDRESS);

PrismLEDModule::PrismLEDModule()
    : SinglePortModule("prismled", meshtastic_PortNum_TEXT_MESSAGE_APP), concurrency::OSThread("PrismLED")
{
    // Also react to messages typed on the phone connected to THIS node.
    // That makes it possible to test with only one radio.
    loopbackOk = true;

    // The timer only runs while a keyword with a timeout is showing
    disable();

    if (connectToPrism()) {
        prism.clearAllAnimations(); // Start with the LEDs off
    }
}

bool PrismLEDModule::connectToPrism()
{
    // Check that something answers at the Prism's address before using the library
    Wire.beginTransmission(PRISM_I2C_ADDRESS);
    if (Wire.endTransmission() != 0) {
        LOG_WARN("PrismLED: no Prism found at 0x%02X. Check SDA, SCL, GND and Prism power", PRISM_I2C_ADDRESS);
        return false;
    }

    bool isPrism = prism.begin();
    // The library speeds the I2C bus up to 400 kHz. Put it back to the normal
    // speed so the Prism and any other sensors sharing these two wires work reliably.
    Wire.setClock(100000);
    if (!isPrism) {
        LOG_WARN("PrismLED: the device at 0x%02X is not a Prism", PRISM_I2C_ADDRESS);
        return false;
    }

    // Tell the Prism how many LEDs are connected
    prism.setStripLength(PRISM_LED_COUNT);

    prismConfigured = true;
    LOG_INFO("PrismLED: Prism connected at 0x%02X, %u LEDs", PRISM_I2C_ADDRESS, PRISM_LED_COUNT);
    return true;
}

void PrismLEDModule::show(const PrismKeywordEntry &entry)
{
    // Make sure the Prism is still answering. If it is not, look for it again
    // next time (for example after its power was unplugged and plugged back in).
    if (prismConfigured) {
        Wire.beginTransmission(PRISM_I2C_ADDRESS);
        if (Wire.endTransmission() != 0) {
            prismConfigured = false;
            LOG_WARN("PrismLED: the Prism did not answer");
        }
    }
    if (!prismConfigured && !connectToPrism()) {
        return;
    }

    // Remove whatever was showing before
    prism.clearAllAnimations();

    // Work out the color. URGENT_BLINK re-uses the last color that was shown.
    Color color = entry.color;
    if (entry.animation == PrismLEDAnimation::URGENT_BLINK) {
        if (haveLastColor) {
            color = Color(lastRed, lastGreen, lastBlue);
        }
    } else if (entry.animation == PrismLEDAnimation::SOLID || entry.animation == PrismLEDAnimation::BLINK ||
               entry.animation == PrismLEDAnimation::PULSE || entry.animation == PrismLEDAnimation::DROID_SCAN ||
               entry.animation == PrismLEDAnimation::SPARKLE) {
        lastRed = color.red;
        lastGreen = color.green;
        lastBlue = color.blue;
        haveLastColor = true;
    }

    // Build the animation. The Prism library deletes it for us when it is replaced.
    goBILDA::AnimationBase *animation = nullptr;

    switch (entry.animation) {
    case PrismLEDAnimation::SOLID:
        animation = new goBILDA::Solid(color);
        break;
    case PrismLEDAnimation::BLINK: {
        auto *blink = new goBILDA::Blink(color, Color::Black);
        blink->setPeriod(1000); // One blink per second
        blink->setPrimaryColorPeriod(500);
        animation = blink;
        break;
    }
    case PrismLEDAnimation::URGENT_BLINK: {
        auto *blink = new goBILDA::Blink(color, Color::Black);
        blink->setPeriod(400); // Two and a half blinks per second
        blink->setPrimaryColorPeriod(200);
        animation = blink;
        break;
    }
    case PrismLEDAnimation::PULSE: {
        auto *pulse = new goBILDA::Pulse(color, Color::Black);
        pulse->setPeriod(1500);
        animation = pulse;
        break;
    }
    case PrismLEDAnimation::DROID_SCAN: {
        auto *scan = new goBILDA::DroidScan(color);
        scan->setEyeWidth(2);
        scan->setTrailWidth(2);
        scan->setSpeed(0.5f);
        animation = scan;
        break;
    }
    case PrismLEDAnimation::SPARKLE: {
        auto *sparkle = new goBILDA::Sparkle(color);
        sparkle->setSecondaryColor(Color::Black);
        sparkle->setPeriod(100);
        animation = sparkle;
        break;
    }
    case PrismLEDAnimation::RAINBOW: {
        auto *rainbow = new goBILDA::Rainbow();
        rainbow->setSpeed(0.5f);
        rainbow->setRepeatAfter(PRISM_LED_COUNT);
        animation = rainbow;
        break;
    }
    case PrismLEDAnimation::POLICE_LIGHTS: {
        auto *police = new goBILDA::PoliceLights();
        police->setPeriod(600);
        animation = police;
        break;
    }
    case PrismLEDAnimation::MATCH_ALT_RED_BLUE: {
        // Split the strip into pairs of LEDs. Even pairs blink red, odd pairs
        // blink blue, and they take turns: red for 1 second, then blue for 1 second.
        // Each pair is its own animation on its own layer (the Prism has 10 layers).
        const uint8_t pairs = PRISM_LED_COUNT / 2;
        for (uint8_t pair = 0; pair < pairs && pair < 10; pair++) {
            bool redPair = (pair % 2 == 0);
            auto *blink =
                redPair ? new goBILDA::Blink(Color::Red, Color::Black) : new goBILDA::Blink(Color::Black, Color::Blue);
            blink->setPeriod(2000);
            blink->setPrimaryColorPeriod(1000);
            blink->setBrightness(entry.brightness);
            blink->setIndexes(pair * 2, pair * 2 + 1);
            prism.insertAnimation((LayerHeight)pair, blink);
        }
        prism.updateAllAnimations();
        break;
    }
    case PrismLEDAnimation::OFF:
        break; // Already cleared above
    }

    if (animation != nullptr) {
        animation->setBrightness(entry.brightness);
        animation->setIndexes(0, PRISM_LED_COUNT - 1);
        prism.insertAndUpdateAnimation(LayerHeight::LAYER_0, animation);
    }

    // Start (or stop) the turn-off timer
    if (entry.animation != PrismLEDAnimation::OFF && entry.timeoutSec > 0) {
        enabled = true;
        setIntervalFromNow(entry.timeoutSec * 1000UL);
    } else {
        disable();
    }
}

int32_t PrismLEDModule::runOnce()
{
    // The timeout ran out: turn the LEDs off and stop the timer
    if (prismConfigured) {
        prism.clearAllAnimations();
        LOG_INFO("PrismLED: timeout reached, LEDs OFF");
    }
    return disable();
}

bool PrismLEDModule::containsKeyword(const char *msg, size_t msgLen, const char *keyword)
{
    if (!msg || !keyword) {
        return false;
    }

    const size_t keyLen = strlen(keyword);
    if (keyLen == 0 || keyLen > msgLen) {
        return false;
    }

    const char *p = msg;
    while ((p = strstr(p, keyword)) != nullptr) {
        const size_t pos = static_cast<size_t>(p - msg);
        const bool endsAtBoundary =
            (pos + keyLen == msgLen) || !isalnum(static_cast<unsigned char>(msg[pos + keyLen]));
        if (endsAtBoundary) {
            return true;
        }
        p += 1;
    }

    return false;
}

bool PrismLEDModule::extractTeamNumber(const char *longName, const char *&teamStart, size_t &teamLen)
{
    if (!longName) {
        return false;
    }

    const size_t len = strlen(longName);
    size_t i = 0;
    while (i < len) {
        if (isdigit(static_cast<unsigned char>(longName[i]))) {
            const size_t start = i;
            while (i < len && isdigit(static_cast<unsigned char>(longName[i]))) {
                i++;
            }
            teamStart = longName + start;
            teamLen = i - start;
            return true;
        }
        i++;
    }

    return false;
}

bool PrismLEDModule::messageAddressesTeam(const char *msg, size_t msgLen, const char *longName)
{
    if (!msg || msgLen == 0) {
        return false;
    }

    const char *teamStart = nullptr;
    size_t teamLen = 0;
    if (!extractTeamNumber(longName, teamStart, teamLen)) {
        return false;
    }

    size_t i = 0;
    while (i < msgLen) {
        if (isdigit(static_cast<unsigned char>(msg[i]))) {
            const size_t start = i;
            while (i < msgLen && isdigit(static_cast<unsigned char>(msg[i]))) {
                i++;
            }
            const size_t tokenLen = i - start;
            if (tokenLen == teamLen && memcmp(msg + start, teamStart, teamLen) == 0) {
                return true;
            }
        } else {
            i++;
        }
    }

    return false;
}

ProcessMessage PrismLEDModule::handleReceived(const meshtastic_MeshPacket &mp)
{
    // Copy the message text into our own buffer and make it lowercase,
    // so "!QUEUE" and "!queue" both work
    char msg[meshtastic_Constants_DATA_PAYLOAD_LEN + 1];
    size_t len = mp.decoded.payload.size;
    if (len > sizeof(msg) - 1) {
        len = sizeof(msg) - 1;
    }
    for (size_t i = 0; i < len; i++) {
        msg[i] = (char)tolower(mp.decoded.payload.bytes[i]);
    }
    msg[len] = '\0';

    // Find the first keyword in the table that appears in the message
    for (size_t i = 0; i < PRISM_KEYWORD_COUNT; i++) {
        const auto &entry = PRISM_KEYWORD_TABLE[i];
        if (containsKeyword(msg, len, entry.keyword)) {
            if (entry.requireTeamAddress && !messageAddressesTeam(msg, len, owner.long_name)) {
                LOG_DEBUG("PrismLED: ignoring team-specific \"%s\" (node \"%s\" not addressed)", entry.keyword,
                          owner.long_name);
                return ProcessMessage::CONTINUE;
            }
            LOG_INFO("PrismLED: got \"%s\"", entry.keyword);
            show(entry);
            break;
        }
    }

    // Let the rest of Meshtastic (the app, the screen) see the message too
    return ProcessMessage::CONTINUE;
}

#endif // ENABLE_PRISM_LED_MODULE
