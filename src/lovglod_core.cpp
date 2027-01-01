#include "lovglod_core.h"

namespace {
LovGlodCore::Product gProduct = {"", "", "", "LovGlodCore", "0.0.0", "", "", "", nullptr, "", ""};
LovGlodCore::Hooks   gHooks   = {};
CoreSettings        *gSettings = nullptr;
Print               *gLog      = nullptr;
}  // namespace

namespace LovGlodCore {

void begin(const Product &p, const Hooks &h, CoreSettings &s, Print &l) {
    gProduct  = p;
    gHooks    = h;
    gSettings = &s;
    gLog      = &l;
}

const Product &product()  { return gProduct; }
const Hooks   &hooks()    { return gHooks; }
CoreSettings  *settings() { return gSettings; }
Print         &log()      { return gLog ? *gLog : Serial; }

}  // namespace LovGlodCore
