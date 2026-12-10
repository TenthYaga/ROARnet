#include "configuration.h"

#ifdef ENABLE_PRISM_LED_MODULE

#include "MeshService.h"
#include "NodeDB.h"
#include "PrismLEDModule.h"
#include <Arduino.h>
#include <Wire.h>
#include <cctype>
#include <cstring>

PrismLEDModule *prismLEDModule = nullptr;

PrismLEDModule::PrismLEDModule()
    : SinglePortModule("prismled", meshtastic_PortNum_TEXT_MESSAGE_APP),
      concurrency::OSThread("PrismLED"),
      prism(&Wire, PRISM_I2C_ADDRESS)
{
    // Receive broadcasts on any channel as well as direct messages
    isPromiscuous = true;
    // Stay idle until an animation with a non-zero timeout is active
    disable();
}

void PrismLEDModule::setup()
{
    initPrism();
}

bool PrismLEDModule::initPrism()
{
#if defined(I2C_SDA) && defined(I2C_SCL)
    Wire.begin(I2C_SDA, I2C_SCL);
#endif

    if (!prism.begin()) {
        LOG_WARN("PrismLED: goBILDA Prism not detected at I2C 0x%02X", PRISM_I2C_ADDRESS);
        prismInitialized = false;
        return false;
    }

    prismInitialized = true;
    prism.setStripLength(PRISM_LED_COUNT);
    prism.clearAllAnimations();
    LOG_INFO("PrismLED: initialized goBILDA Prism at 0x%02X (%u LEDs)", PRISM_I2C_ADDRESS, PRISM_LED_COUNT);
    return true;
}

bool PrismLEDModule::wantPacket(const meshtastic_MeshPacket *p)
{
    return (p && p->decoded.portnum == ourPortNum);
}

bool PrismLEDModule::containsKeywordCaseInsensitive(const char *msg, size_t msgLen, const char *keyword)
{
    if (!msg || !keyword) {
        return false;
    }

    const size_t keyLen = strlen(keyword);
    if (keyLen == 0 || keyLen > msgLen) {
        return false;
    }

    for (size_t i = 0; i <= msgLen - keyLen; i++) {
        size_t j = 0;
        while (j < keyLen &&
               std::tolower(static_cast<unsigned char>(msg[i + j])) ==
                   std::tolower(static_cast<unsigned char>(keyword[j]))) {
            j++;
        }
        if (j == keyLen) {
            return true;
        }
    }

    return false;
}

ProcessMessage PrismLEDModule::handleReceived(const meshtastic_MeshPacket &mp)
{
    // React to broadcasts on any channel and direct messages addressed to this node
    const uint32_t ourNode = nodeDB->getNodeNum();
    const bool isDM = (mp.to == ourNode);
    const bool isBcast = isBroadcast(mp.to);
    if (!isDM && !isBcast) {
        return ProcessMessage::CONTINUE;
    }

    const auto &payload = mp.decoded.payload;
    if (payload.size == 0) {
        return ProcessMessage::CONTINUE;
    }

    const char *text = reinterpret_cast<const char *>(payload.bytes);
    const size_t textLen = payload.size;

    for (size_t i = 0; i < PRISM_KEYWORD_COUNT; i++) {
        if (containsKeywordCaseInsensitive(text, textLen, PRISM_KEYWORD_TABLE[i].keyword)) {
            LOG_INFO("PrismLED: matched keyword '%s' (ch=%u, dm=%d, timeout=%lus)",
                     PRISM_KEYWORD_TABLE[i].keyword, mp.channel, isDM ? 1 : 0,
                     static_cast<unsigned long>(PRISM_KEYWORD_TABLE[i].timeoutSec));
            applyEntry(PRISM_KEYWORD_TABLE[i]);
            break;
        }
    }

    return ProcessMessage::CONTINUE;
}

void PrismLEDModule::applyEntry(const PrismKeywordEntry &entry)
{
    if (!prismInitialized && !initPrism()) {
        return;
    }

    prism.clearAllAnimations();

    if (entry.animation == PrismLEDAnimation::OFF) {
        disable();
        return;
    }

    goBILDA::AnimationBase *anim = nullptr;

    switch (entry.animation) {
    case PrismLEDAnimation::SOLID: {
        lastColor = entry.color;
        hasLastColor = true;
        anim = new goBILDA::Solid(entry.color);
        break;
    }
    case PrismLEDAnimation::BLINK: {
        lastColor = entry.color;
        hasLastColor = true;
        auto *blink = new goBILDA::Blink(entry.color, Color::Black);
        blink->setPeriod(1000);
        blink->setPrimaryColorPeriod(500);
        anim = blink;
        break;
    }
    case PrismLEDAnimation::URGENT_BLINK: {
        // Keep the last active color and blink it rapidly to indicate urgency
        const Color urgentColor = hasLastColor ? lastColor : entry.color;
        auto *blink = new goBILDA::Blink(urgentColor, Color::Black);
        blink->setPeriod(400);
        blink->setPrimaryColorPeriod(200);
        anim = blink;
        break;
    }
    case PrismLEDAnimation::PULSE: {
        lastColor = entry.color;
        hasLastColor = true;
        auto *pulse = new goBILDA::Pulse(entry.color, Color::Black);
        pulse->setPeriod(1500);
        anim = pulse;
        break;
    }
    case PrismLEDAnimation::DROID_SCAN: {
        lastColor = entry.color;
        hasLastColor = true;
        auto *scan = new goBILDA::DroidScan(entry.color);
        scan->setEyeWidth(2);
        scan->setTrailWidth(2);
        scan->setSpeed(0.5f);
        anim = scan;
        break;
    }
    case PrismLEDAnimation::SPARKLE: {
        lastColor = entry.color;
        hasLastColor = true;
        auto *sparkle = new goBILDA::Sparkle(entry.color);
        sparkle->setSecondaryColor(Color::Black);
        sparkle->setPeriod(100);
        anim = sparkle;
        break;
    }
    case PrismLEDAnimation::RAINBOW: {
        auto *rainbow = new goBILDA::Rainbow();
        rainbow->setSpeed(0.5f);
        rainbow->setRepeatAfter(PRISM_LED_COUNT);
        anim = rainbow;
        break;
    }
    case PrismLEDAnimation::POLICE_LIGHTS: {
        auto *police = new goBILDA::PoliceLights();
        police->setPeriod(600);
        anim = police;
        break;
    }
    case PrismLEDAnimation::MATCH_ALT_RED_BLUE: {
        // 6 alternating 2-LED pairs across the 12-LED strip:
        // pairs 0, 2, 4 blink Red (1s on / 1s off) while pairs 1, 3, 5 blink Blue (1s off / 1s on).
        constexpr uint8_t pairCount = PRISM_LED_COUNT / 2;
        for (uint8_t pair = 0; pair < pairCount && pair < 10; pair++) {
            const bool isRedPair = (pair % 2 == 0);
            auto *blink = isRedPair ? new goBILDA::Blink(Color::Red, Color::Black)
                                    : new goBILDA::Blink(Color::Black, Color::Blue);
            blink->setPeriod(2000);
            blink->setPrimaryColorPeriod(1000);
            blink->setBrightness(entry.brightness);
            blink->setIndexes(pair * 2, pair * 2 + 1);
            prism.insertAnimation(static_cast<LayerHeight>(pair), blink);
        }
        prism.updateAllAnimations();
        break;
    }
    case PrismLEDAnimation::OFF:
        break;
    }

    if (anim) {
        anim->setBrightness(entry.brightness);
        anim->setIndexes(0, PRISM_LED_COUNT - 1);
        prism.insertAndUpdateAnimation(LayerHeight::LAYER_0, anim);
    }

    if (entry.timeoutSec > 0) {
        enabled = true;
        setIntervalFromNow(entry.timeoutSec * 1000UL);
    } else {
        disable();
    }
}

int32_t PrismLEDModule::runOnce()
{
    if (prismInitialized) {
        prism.clearAllAnimations();
        LOG_INFO("PrismLED: animation timed out, LEDs cleared");
    }
    return disable();
}

#endif // ENABLE_PRISM_LED_MODULE
