#include "lovglod_core.h"

namespace {
LovGlodCore::Product   gProduct = {"LovGlodCore", "0.0.0", "", "", "", nullptr, "", ""};
LovGlodCore::Hooks     gHooks   = {};
LovGlodCore::OtaStore *gStore   = nullptr;
LovGlodCore::StatsStore *gStats = nullptr;
Print               *gLog     = nullptr;
}  // namespace

namespace LovGlodCore {

void begin(const Product &p, const Hooks &h, OtaStore &s, Print &l, StatsStore *st) {
    gProduct = p;
    gHooks   = h;
    gStore   = &s;
    gStats   = st;
    gLog     = &l;
}

const Product &product() { return gProduct; }
const Hooks   &hooks()   { return gHooks; }
OtaStore      *store()   { return gStore; }
StatsStore    *stats()   { return gStats; }
Print         &log()     { return gLog ? *gLog : Serial; }

}  // namespace LovGlodCore
