/* The game's own explosion request and its queue (build F5FEE03DCFDB; HD2Runtime's event natives research), shared by the
 * Orbital Arc Barrage (its layered arcs) and the ARC-11 Pylon Launcher (its pulses): explosion_request.c.
 *
 * Every machine requests its own copy, credited to the source, owner and peer it passes, as the game requests an
 * explosive's blast. Every pinned instruction is checked once before the first request; on another game build nothing
 * is requested and XqWhy says why. Call these on the game thread only (on_game_thread or an event listener). */
#pragma once
#include <stdint.h>
#include "hellforge_mod.h"

typedef struct XqEntry
{
    float position[3];
    uint32_t type;      /* its ExplosionSettings row */
    uint32_t source;    /* the entity it comes from */
    uint32_t owner;
    uint64_t peer;      /* the creditor */
} XqEntry;

/* 1 when the request can be used (checked once, the first call), 0 when not: XqWhy says why. */
int XqOpen(HfMod* mod);
const char* XqWhy(void);
/* The queue and its count this update (the requests queued since the game's last explosion kick), or 0. */
uintptr_t XqQueue(HfMod* mod, uint32_t* count);
int XqRead(HfMod* mod, uintptr_t queue, uint32_t index, XqEntry* out);
/* Requests an explosion: 1 queued, 0 not (not open, or the queue is nearly full: 8 places are always left free). */
int XqRequest(HfMod* mod, uint32_t type, const float position[3], uint32_t source, uint32_t owner, uint64_t peer);
