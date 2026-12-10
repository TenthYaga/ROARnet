#pragma once

#include "configuration.h"

#ifdef ENABLE_PRISM_LED_MODULE

#include "PrismLEDKeywords.h"
#include "SinglePortModule.h"
#include "concurrency/OSThread.h"
#include "mesh/generated/meshtastic/mesh.pb.h"
#include <goBILDA_Prism.h>

class PrismLEDModule : public SinglePortModule, private concurrency::OSThread
{
  public:
    PrismLEDModule();

    void setup() override;
    bool wantPacket(const meshtastic_MeshPacket *p) override;
    ProcessMessage handleReceived(const meshtastic_MeshPacket &mp) override;

  protected:
    int32_t runOnce() override;

  private:
    goBILDA::Prism prism;
    bool prismInitialized = false;
    bool hasLastColor = false;
    Color lastColor = Color::White;

    bool initPrism();
    void applyEntry(const PrismKeywordEntry &entry);
    static bool containsKeywordCaseInsensitive(const char *msg, size_t msgLen, const char *keyword);
};

extern PrismLEDModule *prismLEDModule;

#endif // ENABLE_PRISM_LED_MODULE
