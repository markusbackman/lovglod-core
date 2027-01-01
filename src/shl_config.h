#pragma once
// Det som är samma för alla produkter: laget, SHL:s servrar och matchfönstret.

// Team-UUID för IF Björklöven i SHL:s eget API (verifierat 2026-08-24).
#define SHL_TEAM_UUID   "4519-4519Rdei6"
#define SHL_TEAM_CODE   "IFB"

#define SHL_API_HOST    "www.shl.se"
#define SHL_LIVE_HOST   "game-broadcaster.s8y.se"
// Klubbsajten listar matchen som pågår just nu — den finns varken i
// upcoming-games eller played-games. Enda vägen för en enhet som startar mitt
// i en match utan att veta om den.
#define SHL_CLUB_HOST   "www.bjorkloven.com"

// Matchfönstret: från 15 min före nedsläpp till fyra timmar efter.
#define LIVE_WINDOW_PRE_MS  (15UL * 60 * 1000)
#define LIVE_WINDOW_POST_MS (4UL * 60 * 60 * 1000)

// Skottrycket.
#define MOOD_SHOT_HALF_LIFE_S 180   // halveringstid
#define MOOD_SHOT_MAX_AGE_S   180   // äldre skott i en omsändningsskur räknas inte

// Utvisningar.
#define PP_MAX                12    // så många minns vi per match
#define PP_STALE_S            180   // äldre utvisningar i en omsändningsskur räknas inte

// Tv-fördröjning: sekunder som tv:n ligger efter arenan, räknat från när det
// hände (Shl::tvWaitMs). SHL:s egen fördröjning dras av.
#define GOAL_DELAY_DEFAULT_S 35
#define GOAL_DELAY_MAX_S     180
#define SHL_LAG_MAX_S        600    // större fördröjning än så är en felaktig tidsstämpel
