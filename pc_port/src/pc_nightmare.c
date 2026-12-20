#include "pc_nightmare.h"
#include "pc_config.h"
#include "sh_net_session.h"
#include "game.h"
#include "bodyprog/bodyprog.h"
#include "bodyprog/gfx/map_effects.h"
#include "bodyprog/gfx/world.h"
#include <SDL.h>

extern s_WorldEnvWork g_WorldEnvWork;
extern int            g_PcNightOverride;

/* Live prototype toggle (default ON; press F8 to toggle ON/OFF in-game). */
int g_PcNightmareAtmos = 1;

static s32 s_lastMapIdx = -1;

int PcNightmare_ShouldRain(s32 mapIdx)
{
    switch ((e_MapIdx)mapIdx)
    {
        /* Normal exteriors */
        case MapIdx_MAP0_S00: /* Old SH intro street/alley */
        case MapIdx_MAP2_S00: /* Old/Central SH streets */
        case MapIdx_MAP5_S00: /* Lakeside / Sewers exit exterior */
        case MapIdx_MAP6_S00: /* Resort Area streets (Otherworld) */
        case MapIdx_MAP6_S03: /* Lakeside Amusement Park */
        case MapIdx_MAP6_S04: /* Amusement Park / Carousel */
        case MapIdx_MAP6_S05: /* Docks / Boat area */
        /* Otherworld interiors (metal/grates) */
        case MapIdx_MAP1_S02: /* Midwich Otherworld 1F */
        case MapIdx_MAP1_S03: /* Midwich Otherworld 2F */
        case MapIdx_MAP1_S04: /* Midwich Otherworld basement */
        case MapIdx_MAP1_S05: /* Midwich Otherworld boiler/boss */
        case MapIdx_MAP3_S02: /* Alchemilla Otherworld 1F */
        case MapIdx_MAP3_S03: /* Alchemilla Otherworld 2F */
        case MapIdx_MAP3_S04: /* Alchemilla Otherworld 3F */
        case MapIdx_MAP3_S05: /* Alchemilla Otherworld B1 */
        case MapIdx_MAP4_S02: /* Otherworld Central SH streets */
        case MapIdx_MAP4_S03: /* Otherworld Town Center / Mall */
        case MapIdx_MAP4_S04: /* Otherworld Hospital exterior */
        case MapIdx_MAP4_S05: /* Otherworld Shopping/Green Lion */
        case MapIdx_MAP7_S01: /* Nowhere */
        case MapIdx_MAP7_S02: /* Nowhere */
        case MapIdx_MAP7_S03: /* Nowhere final boss */
            return 1;
        default:
            /* Normal interiors: Cafe (MAP0_S01), normal School, normal Hospital, etc. */
            return 0;
    }
}

void PcNightmare_ApplyAtmosphere(void)
{
    if (!g_PcNightmareAtmos)
    {
        return;
    }

    /* 1. Darkness + flashlight (force night presets via upstream's override). */
    g_PcNightOverride = 1;

    /* 2. Rain (only on exteriors & Otherworld maps; dry inside normal interiors). */
    {
        extern void sharedFunc_800D08B8_0_s00(s8 arg0, u32 arg1);
        if (PcNightmare_ShouldRain((s32)g_SavegamePtr->mapIdx))
        {
            g_MapOverlayHdr.field_16 = 2;
            g_MapOverlayHdr.field_17 = 6;
            sharedFunc_800D08B8_0_s00(6, 2);
        }
        else
        {
            g_MapOverlayHdr.field_16 = 2;
            g_MapOverlayHdr.field_17 = 0;
            sharedFunc_800D08B8_0_s00(0, 1);
        }
    }

    /* 3. Fog at night (dark blue-grey fog that coexists with darkness). */
    WorldEnv_FogParamsSet(true, 14, 18, 26);
    WorldEnv_FogDistanceSet(Q12(10.0f), Q12(28.0f));
}

void PcNightmare_OnUpdate(void)
{
    static int s_f8Prev = 0;
    const Uint8* ks = SDL_GetKeyboardState(NULL);
    int f8Now = ks && ks[SDL_SCANCODE_F8];

    /* Sync host -> guests via SHSESSION_WF_NIGHTMARE */
    if (!ShSession_IsHost() && (ShSession_WorldFlags() & SHSESSION_WF_NIGHTMARE))
    {
        if (!g_PcNightmareAtmos)
        {
            g_PcNightmareAtmos = 1;
            s_lastMapIdx = -1;
        }
    }
    else if (ShSession_IsHost() && g_PcConfig.nightmareMode)
    {
        if (!g_PcNightmareAtmos)
        {
            g_PcNightmareAtmos = 1;
            s_lastMapIdx = -1;
        }
    }

    if (f8Now && !s_f8Prev)
    {
        g_PcNightmareAtmos      = !g_PcNightmareAtmos;
        g_PcConfig.nightmareMode = g_PcNightmareAtmos;
        g_PcNightOverride       = g_PcNightmareAtmos;
        s_lastMapIdx            = -1;
        if (g_GameWork.gameState == GameState_InGame)
        {
            Gfx_MapEffectsAssign(&g_MapOverlayHdr);
        }
    }
    s_f8Prev = f8Now;

    if (!g_PcNightmareAtmos)
    {
        return;
    }

    if (g_GameWork.gameState == GameState_InGame ||
        g_GameWork.gameState == GameState_MapEvent)
    {
        /* Re-apply rain & dark fog on every map change. */
        if (s_lastMapIdx != (s32)g_SavegamePtr->mapIdx)
        {
            s_lastMapIdx = (s32)g_SavegamePtr->mapIdx;
            PcNightmare_ApplyAtmosphere();
        }

        /* Keep darkness + fog active every frame (so map scripts can't turn fog off). */
        g_PcNightOverride = 1;
        if (!g_WorldEnvWork.isFogEnabled)
        {
            WorldEnv_FogParamsSet(true, 14, 18, 26);
            WorldEnv_FogDistanceSet(Q12(10.0f), Q12(28.0f));
        }

        /* Keep flashlight on in dark outdoor/indoor areas. */
        if (!g_SysWork.field_2388.isFlashlightOn_15)
        {
            Game_TurnFlashlightOn();
        }
    }
}

void PcNightmare_UpdateParticles(s32 arg0, s32 mapIdx, s32 arg2)
{
    extern void Particle_SystemUpdate(s32 unused, e_MapIdx mapIdx, s32 arg3);
    extern void sharedFunc_800D08B8_0_s00(s8 arg0, u32 arg1);
    if (g_PcNightmareAtmos)
    {
        if (PcNightmare_ShouldRain(mapIdx))
        {
            if (arg2 != 1)
            {
                sharedFunc_800D08B8_0_s00(6, 2);
            }
            Particle_SystemUpdate(arg0, (e_MapIdx)mapIdx, arg2);
        }
        else if (arg2 != 1)
        {
            sharedFunc_800D08B8_0_s00(0, 1);
            Particle_SystemUpdate(arg0, (e_MapIdx)mapIdx, arg2);
        }
        return;
    }
    if (g_MapOverlayHdr.particlesUpdate != NULL)
    {
        g_MapOverlayHdr.particlesUpdate(arg0, (e_MapIdx)mapIdx, arg2);
    }
}

void PcNightmare_OnRender(void)
{
    /* Rain now uses SH1's native 3D rain system (MAP_PARTICLE_HAS_RAIN = 1). */
}
