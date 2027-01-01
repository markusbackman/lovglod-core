#pragma once
#include <Arduino.h>

// Nätverksdiagnostik. Skiljer på DNS, routing och portblockering, så att
// "det funkar inte" blir en konkret orsak. Körs om första hämtningen efter
// uppkoppling misslyckas, och på begäran ('n' i serieterminalen, /debug).
// Visas på enhetens /debug-sida.
namespace NetCheck {
// Anropas efter varje avklarat delprov. Proberna blockerar internt och går inte
// att avbryta, så det här är enda tillfället att flytta fram stapeln — mellan
// stegen, inte under dem.
using StepCb = void (*)(uint8_t done, uint8_t total);

// Kör alla test, skriver till loggen och returnerar rapporten. Driftstatistikens
// värd provas bara när produkten har en.
const String &run(StepCb onStep = nullptr);
// Senaste rapporten utan att köra om.
const String &report();
}
