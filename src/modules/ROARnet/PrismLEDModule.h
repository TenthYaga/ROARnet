#pragma once

#include "configuration.h"

#ifdef ENABLE_PRISM_LED_MODULE

#include "PrismLEDKeywords.h"
#include "SinglePortModule.h"
#include "concurrency/OSThread.h"

class PrismLEDModule : public SinglePortModule, private concurrency::OSThread
{
  public:
    PrismLEDModule();

  protected:
    ProcessMessage handleReceived(const meshtastic_MeshPacket &mp) override;
    int32_t runOnce() override;

  private:
    bool prismConfigured = false;
    bool haveLastColor = false;
    uint8_t lastRed = 0, lastGreen = 0, lastBlue = 0;

    bool connectToPrism();
    void show(const PrismKeywordEntry &entry);

    static bool containsKeyword(const char *msg, size_t msgLen, const char *keyword);
    static bool extractTeamNumber(const char *longName, const char *&teamStart, size_t &teamLen);
    static bool messageAddressesTeam(const char *msg, size_t msgLen, const char *longName);
};

extern PrismLEDModule *prismLEDModule;

#endif // ENABLE_PRISM_LED_MODULE
