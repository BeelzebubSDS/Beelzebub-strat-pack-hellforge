/* The Beelzebub's Strat Pack's entry point: registers the "Beelzebub's Strat Pack" selection heading, then every stratagem (beelzebub.h).
 * HellForge builds the sources before each session (docs/mods.md "Source mods"). */
#include "beelzebub.h"
#include "hf_frame.h"
#include "private_rows.h"

static uint64_t g_packages[32];
static int g_packageCount;
static uint32_t g_category;

uint32_t AddPackStratagem(const HfApi* hf, HfMod* mod, HfStratagem* stratagem, int32_t order)
{
    stratagem->selection_category = g_category;
    stratagem->selection_order = order;
    return hf->add_stratagem(mod, stratagem);
}

void HoldPackage(uint64_t package)
{
    for (int i = 0; i < g_packageCount; i++) if (g_packages[i] == package) return;
    if (g_packageCount < 32) g_packages[g_packageCount++] = package;
}

int PackFrame(const HfApi* hf, HfMod* mod, HfTickCallback cb, void* user) { return hf_frame_add(hf, mod, cb, user); }

static void Hold(HfMod* mod, HfEvent event, void* user)
{
    PrismReady(mod);   /* the EXO-51P's records, nodes and HUD hooks; it holds its packages, loaded below */
    RailTankReady(mod); /* (1.8.6) the TD-330 Hyperion's: after the Prism's (it shares the Prism's rounds hook) */
    for (int i = 0; i < g_packageCount; i++)
        if (!HF_API(mod)->load_package(mod, g_packages[i]))
            HF_API(mod)->log(mod, "package %016llx could not be loaded: %s", (unsigned long long)g_packages[i], HF_API(mod)->last_log(mod));
}

HF_MOD_EXPORT int hellforge_mod_init(const HfApi* hf, HfMod* mod)
{
    if (hf->version < 8 || hf->size < offsetof(HfApi, add_stratagem_category) + sizeof hf->add_stratagem_category) return 1;
    HfStratagemCategory category = {sizeof category, .name = "beelzebub_pack", .title = "Beelzebub's Strat Pack"};
    g_category = hf->add_stratagem_category(mod, &category);
    if (!g_category) hf->log(mod, "the Beelzebub's Strat Pack heading was refused (%s): its stratagems go in their vanilla sections", hf->last_log(mod));
    int refused = AddIncendiaryGatlingBarrage(hf, mod) + AddOrbitalArcBarrage(hf, mod) + AddOrbitalPlasmaBarrage(hf, mod) + AddBeltFedFlakCannon(hf, mod) + AddFlakSentry(hf, mod) + AddGasSentry(hf, mod)
        + AddFlameMortarSentry(hf, mod) + AddAirburstMortarSentry(hf, mod) + AddSanitiser(hf, mod) + AddPylonLauncher(hf, mod) + AddIncinerator(hf, mod) + AddPrismExosuit(hf, mod)
        + AddRailTank(hf, mod) + AddLaserTank(hf, mod);   /* (1.13.0: the Orbital Glassing Beam is its own mod while in development) */
    hf->on(mod, HF_EVENT_ENTITIES_READY, Hold, NULL);
    PrStart(hf, mod);   /* (1.9.0) the pack's own damage rows and explosions (private_rows.h), after every stratagem's */
    hf->log(mod, "Beelzebub's Strat Pack 1.13.1: %d of 14 stratagems refused (0: all fourteen added)", refused);
    return 0; /* the others still work when one is refused */
}
