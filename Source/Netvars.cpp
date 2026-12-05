#include <cassert>
#include <cstdint>
#include <string>
#include <unordered_map>

#include "InventoryChanger/InventoryChanger.h"
#include "Hacks/Misc.h"
#include "Hacks/Visuals.h"
#include "Netvars.h"

#include "CSGO/Constants/ClassId.h"
#include "CSGO/Client.h"
#include "CSGO/ClientClass.h"
#include "CSGO/Entity.h"
#include "CSGO/EntityList.h"
#include "CSGO/LocalPlayer.h"
#include "CSGO/Recv.h"

#include "GlobalContext.h"

// Forward declarations для proxy hooks (определены в Endpoints.h)
void CDECL_CONV spottedHook(csgo::recvProxyData* data, void* outStruct, void* arg3) noexcept;
void CDECL_CONV viewModelSequence(csgo::recvProxyData* data, void* outStruct, void* arg3) noexcept;

// Static offsets map (hazedumper offsets - 2026-10-31 16:46:03 UTC)
static const std::unordered_map<std::uint32_t, std::uint32_t> staticOffsets = {
    // Core entity offsets
    { fnv::hash("CBaseEntity->m_iTeamNum"), 0xF4 },
    { fnv::hash("CBaseEntity->m_iHealth"), 0x100 },
    { fnv::hash("CBaseEntity->m_fFlags"), 0x104 },
    { fnv::hash("CBaseEntity->m_vecOrigin"), 0x138 },
    { fnv::hash("CBaseEntity->m_vecVelocity"), 0x114 },
    { fnv::hash("CBaseEntity->m_vecViewOffset"), 0x108 },
    { fnv::hash("CBaseEntity->m_hOwnerEntity"), 0x14C },
    { fnv::hash("CBaseEntity->m_nModelIndex"), 0x258 },
    { fnv::hash("CBaseEntity->m_lifeState"), 0x25F },
    { fnv::hash("CBaseEntity->m_MoveType"), 0x25C },
    { fnv::hash("CBaseEntity->m_nRenderMode"), 0x25B }, // For moveType offset calculation
    { fnv::hash("CBaseEntity->m_flSimulationTime"), 0x268 },
    { fnv::hash("CBaseEntity->m_Collision"), 0x320 },
    { fnv::hash("CBaseEntity->m_CollisionGroup"), 0x474 },
    { fnv::hash("CBaseEntity->m_rgflCoordinateFrame"), 0x444 },
    { fnv::hash("CBaseEntity->m_clrRender"), 0x70 },
    { fnv::hash("CBaseEntity->m_bSpotted"), 0x93D },
    { fnv::hash("CBaseEntity->m_bSpottedByMask"), 0x980 },
    
    // CBaseAnimating
    { fnv::hash("CBaseAnimating->m_nBody"), 0x0 }, // Needs to be found if used
    { fnv::hash("CBaseAnimating->m_nHitboxSet"), 0x0 }, // Needs to be found if used
    { fnv::hash("CBaseAnimating->m_dwBoneMatrix"), 0x26A8 },
    { fnv::hash("CBaseAnimating->m_nForceBone"), 0x268C },
    { fnv::hash("CBaseAnimating->m_iMostRecentModelBoneCounter"), 0x2690 },
    { fnv::hash("CBaseAnimating->m_flLastBoneSetupTime"), 0x2928 },
    
    // CBaseCombatCharacter
    { fnv::hash("CBaseCombatCharacter->m_hMyWeapons"), 0x2E08 },
    { fnv::hash("CBaseCombatCharacter->m_hMyWearables"), 0x0 }, // Needs to be found if used
    { fnv::hash("CBaseCombatCharacter->m_flNextAttack"), 0x2D80 },
    
    // Player specific
    { fnv::hash("CBasePlayer->m_Local"), 0x2FCC },
    { fnv::hash("CBasePlayer->m_aimPunchAngle"), 0x303C },
    { fnv::hash("CBasePlayer->m_aimPunchAngleVel"), 0x3048 },
    { fnv::hash("CBasePlayer->m_viewPunchAngle"), 0x3030 },
    { fnv::hash("CBasePlayer->m_hViewModel"), 0x3308 },
    { fnv::hash("CBasePlayer->m_hViewModel[0]"), 0x3308 },
    { fnv::hash("CBasePlayer->m_szLastPlaceName"), 0x35C4 },
    { fnv::hash("CBasePlayer->m_iDefaultFOV"), 0x333C },
    { fnv::hash("CBasePlayer->m_iFOV"), 0x31F4 },
    { fnv::hash("CBasePlayer->m_iFOVStart"), 0x31F8 },
    { fnv::hash("CBasePlayer->m_flFallbackWear"), 0x31E0 },
    { fnv::hash("CBasePlayer->m_nFallbackPaintKit"), 0x31D8 },
    { fnv::hash("CBasePlayer->m_nFallbackSeed"), 0x31DC },
    { fnv::hash("CBasePlayer->m_nFallbackStatTrak"), 0x31E4 },
    { fnv::hash("CBasePlayer->m_OriginalOwnerXuidLow"), 0x31D0 },
    { fnv::hash("CBasePlayer->m_OriginalOwnerXuidHigh"), 0x31D4 },
    { fnv::hash("CBasePlayer->m_szCustomName"), 0x304C },
    { fnv::hash("CBasePlayer->m_iAccountID"), 0x2FD8 },
    { fnv::hash("CBasePlayer->m_fFlags"), 0x104 },
    { fnv::hash("CBasePlayer->m_nTickBase"), 0x3440 },
    { fnv::hash("CBasePlayer->m_vecVelocity[0]"), 0x114 },
    
    // CSPlayer specific
    { fnv::hash("CCSPlayer->m_flFlashDuration"), 0x10470 },
    { fnv::hash("CCSPlayer->m_flFlashMaxAlpha"), 0x1046C },
    { fnv::hash("CCSPlayer->m_bHasDefuser"), 0x117DC },
    { fnv::hash("CCSPlayer->m_bHasHelmet"), 0x117C0 },
    { fnv::hash("CCSPlayer->m_ArmorValue"), 0x117CC },
    { fnv::hash("CCSPlayer->m_bIsScoped"), 0x9974 },
    { fnv::hash("CCSPlayer->m_bIsDefusing"), 0x997C },
    { fnv::hash("CCSPlayer->m_bGunGameImmunity"), 0x9990 },
    { fnv::hash("CCSPlayer->m_iShotsFired"), 0x103E0 },
    { fnv::hash("CCSPlayer->m_angEyeAngles"), 0x117D0 },
    { fnv::hash("CCSPlayer->m_angEyeAnglesX"), 0x117D0 },
    { fnv::hash("CCSPlayer->m_angEyeAnglesY"), 0x117D4 },
    { fnv::hash("CCSPlayer->m_flLowerBodyYawTarget"), 0x9ADC },
    { fnv::hash("CCSPlayer->m_iCrosshairId"), 0x11838 },
    { fnv::hash("CCSPlayer->m_hActiveWeapon"), 0x2F08 },
    { fnv::hash("CCSPlayer->m_hMyWeapons"), 0x2E08 },
    { fnv::hash("CCSPlayer->m_nTickBase"), 0x3440 },
    { fnv::hash("CCSPlayer->m_flNextAttack"), 0x2D80 },
    { fnv::hash("CCSPlayer->m_iGlowIndex"), 0x10488 },
    { fnv::hash("CCSPlayer->m_thirdPersonViewAngles"), 0x31E8 },
    { fnv::hash("CCSPlayer->m_iAccount"), 0x0 }, // Needs to be found if used
    { fnv::hash("CCSPlayer->m_bInBombZone"), 0x0 }, // Needs to be found if used
    { fnv::hash("CCSPlayer->m_hRagdoll"), 0x0 }, // Needs to be found if used
    { fnv::hash("CCSPlayer->m_bWaitForNoAttack"), 0x0 }, // Needs to be found if used
    { fnv::hash("CCSPlayer->m_vecPlayerPatchEconIndices"), 0x0 }, // Needs to be found if used
    { fnv::hash("CCSPlayer->m_bStartedArming"), 0x3400 },
    
    // Weapon specific
    { fnv::hash("CBaseCombatWeapon->m_flNextPrimaryAttack"), 0x3248 },
    { fnv::hash("CBaseCombatWeapon->m_iClip1"), 0x3274 },
    { fnv::hash("CBaseCombatWeapon->m_iState"), 0x3268 },
    { fnv::hash("CBaseCombatWeapon->m_hOwner"), 0x29DC },
    { fnv::hash("CBaseCombatWeapon->m_bInReload"), 0x32B5 },
    { fnv::hash("CBaseCombatWeapon->m_iItemDefinitionIndex"), 0x2FBA },
    { fnv::hash("CBaseCombatWeapon->m_iEntityQuality"), 0x2FBC },
    { fnv::hash("CBaseCombatWeapon->m_iItemIDHigh"), 0x2FD0 },
    { fnv::hash("CBaseCombatWeapon->m_fAccuracyPenalty"), 0x3340 },
    { fnv::hash("CBaseCombatWeapon->m_zoomLevel"), 0x33E0 },
    { fnv::hash("CBaseCombatWeapon->m_iViewModelIndex"), 0x0 }, // Needs to be found if used
    { fnv::hash("CBaseCombatWeapon->m_iWorldModelIndex"), 0x0 }, // Needs to be found if used
    { fnv::hash("CBaseCombatWeapon->m_iWorldDroppedModelIndex"), 0x0 }, // Needs to be found if used
    { fnv::hash("CBaseCombatWeapon->m_hWeaponWorldModel"), 0x0 }, // Needs to be found if used
    { fnv::hash("CBaseCombatWeapon->m_iPrimaryReserveAmmoCount"), 0x0 }, // Needs to be found if used
    
    // CBaseAttributableItem
    { fnv::hash("CBaseAttributableItem->m_iAccountID"), 0x2FD8 },
    { fnv::hash("CBaseAttributableItem->m_iItemDefinitionIndex"), 0x2FBA },
    { fnv::hash("CBaseAttributableItem->m_iItemIDHigh"), 0x2FD0 },
    { fnv::hash("CBaseAttributableItem->m_iItemIDLow"), 0x0 }, // Needs to be found if used
    { fnv::hash("CBaseAttributableItem->m_iEntityQuality"), 0x2FBC },
    { fnv::hash("CBaseAttributableItem->m_bInitialized"), 0x0 }, // Needs to be found if used
    { fnv::hash("CBaseAttributableItem->m_Item"), 0x0 }, // Needs to be found if used
    { fnv::hash("CBaseAttributableItem->m_OriginalOwnerXuidLow"), 0x31D0 },
    { fnv::hash("CBaseAttributableItem->m_OriginalOwnerXuidHigh"), 0x31D4 },
    
    // C4 specific
    { fnv::hash("CPlantedC4->m_bBombTicking"), 0x2990 },
    { fnv::hash("CPlantedC4->m_nBombSite"), 0x2994 },
    { fnv::hash("CPlantedC4->m_flC4Blow"), 0x29A0 },
    { fnv::hash("CPlantedC4->m_flTimerLength"), 0x29A4 },
    { fnv::hash("CPlantedC4->m_flDefuseLength"), 0x29B8 },
    { fnv::hash("CPlantedC4->m_flDefuseCountDown"), 0x29BC },
    { fnv::hash("CPlantedC4->m_bBombDefused"), 0x29C0 },
    { fnv::hash("CPlantedC4->m_hBombDefuser"), 0x29C4 },
    
    // ViewModel
    { fnv::hash("CBaseViewModel->m_nViewModelIndex"), 0x29D0 },
    { fnv::hash("CBaseViewModel->m_nSequence"), 0x0 }, // Will be determined at runtime for hook
    { fnv::hash("CBaseViewModel->m_hOwner"), 0x0 }, // Needs to be found if used
    { fnv::hash("CBaseViewModel->m_hWeapon"), 0x0 }, // Needs to be found if used
    
    // C4
    { fnv::hash("CC4->m_bStartedArming"), 0x3400 },
    
    // Tablet
    { fnv::hash("CTablet->m_bTabletReceptionIsBlocked"), 0x0 }, // Needs to be found if used
    
    // Drone
    { fnv::hash("CDrone->m_hMoveToThisEntity"), 0x0 }, // Needs to be found if used
    
    // Grenade
    { fnv::hash("CBaseGrenade->m_hThrower"), 0x0 }, // Needs to be found if used
    
    // Game rules
    { fnv::hash("CCSGameRulesProxy->m_bMapHasBombTarget"), 0x0 }, // Needs to be found if used
    
    // Inferno
    { fnv::hash("CInferno->m_fireXDelta"), 0x0 }, // Needs to be found if used
    { fnv::hash("CInferno->m_fireYDelta"), 0x0 }, // Needs to be found if used
    { fnv::hash("CInferno->m_fireZDelta"), 0x0 }, // Needs to be found if used
    { fnv::hash("CInferno->m_bFireIsBurning"), 0x0 }, // Needs to be found if used
    { fnv::hash("CInferno->m_fireCount"), 0x0 }, // Needs to be found if used
    
    // Observer
    { fnv::hash("CBasePlayer->m_hObserverTarget"), 0x339C },
    { fnv::hash("CBasePlayer->m_iObserverMode"), 0x3388 },
    
    // Animating
    { fnv::hash("CBaseAnimating->m_dwBoneMatrix"), 0x26A8 },
    { fnv::hash("CBaseAnimating->m_nForceBone"), 0x268C },
    { fnv::hash("CBaseAnimating->m_iMostRecentModelBoneCounter"), 0x2690 },
    { fnv::hash("CBaseAnimating->m_flLastBoneSetupTime"), 0x2928 },
    
    // Player resource
    { fnv::hash("CCSPlayerResource->m_iCompetitiveRanking"), 0x1A84 },
    { fnv::hash("CCSPlayerResource->m_iCompetitiveWins"), 0x1B88 },
    { fnv::hash("CCSPlayerResource->m_bombsiteCenterA"), 0x0 }, // Needs to be found if used
    { fnv::hash("CCSPlayerResource->m_bombsiteCenterB"), 0x0 }, // Needs to be found if used
    { fnv::hash("CCSPlayerResource->m_nMusicID"), 0x0 }, // Needs to be found if used
    { fnv::hash("CCSPlayerResource->m_nActiveCoinRank"), 0x0 }, // Needs to be found if used
    
    // Game rules
    { fnv::hash("CCSGameRulesProxy->m_bFreezePeriod"), 0x20 },
    { fnv::hash("CCSGameRulesProxy->m_bIsValveDS"), 0x7C },
    { fnv::hash("CCSGameRulesProxy->m_bIsQueuedMatchmaking"), 0x74 },
    { fnv::hash("CCSGameRulesProxy->m_bBombPlanted"), 0x9A5 },
    
    // Tone mapping
    { fnv::hash("CEnvTonemapController->m_bUseCustomAutoExposureMin"), 0x9D8 },
    { fnv::hash("CEnvTonemapController->m_bUseCustomAutoExposureMax"), 0x9D9 },
    { fnv::hash("CEnvTonemapController->m_bUseCustomBloomScale"), 0x9DA },
    { fnv::hash("CEnvTonemapController->m_flCustomAutoExposureMin"), 0x9DC },
    { fnv::hash("CEnvTonemapController->m_flCustomAutoExposureMax"), 0x9E0 },
    { fnv::hash("CEnvTonemapController->m_flCustomBloomScale"), 0x9E4 },
    
    // Misc
    { fnv::hash("CCSPlayer->m_bStartedArming"), 0x3400 },
};

static bool proxyHooksInitialized = false;

static void initProxyHooks(const csgo::Client& client) noexcept
{
    if (proxyHooksInitialized)
        return;

    for (auto clientClass = client.getAllClasses(); clientClass; clientClass = clientClass->next) {
        if (!clientClass->recvTable)
            continue;

        auto recvTable = clientClass->recvTable;
        for (int i = 0; i < recvTable->propCount; ++i) {
            auto& prop = recvTable->props[i];
            
            const auto hash = fnv::hashRuntime((std::string(clientClass->networkName) + "->" + prop.name).c_str());
            
            switch (hash) {
            case fnv::hash("CBaseEntity->m_bSpotted"):
                if (proxyHooks.spotted.addressOfOriginalProxy == nullptr) {
                    proxyHooks.spotted.addressOfOriginalProxy = &prop.proxy;
                    proxyHooks.spotted.originalProxy = prop.proxy;
                    prop.proxy = spottedHook;
                }
                break;
            case fnv::hash("CBaseViewModel->m_nSequence"):
                if (proxyHooks.viewModelSequence.addressOfOriginalProxy == nullptr) {
                    proxyHooks.viewModelSequence.addressOfOriginalProxy = &prop.proxy;
                    proxyHooks.viewModelSequence.originalProxy = prop.proxy;
                    prop.proxy = viewModelSequence;
                }
                break;
            }
        }
    }
    
    proxyHooksInitialized = true;
}

void Netvars::init(const csgo::Client& client) noexcept
{
    // Initialize proxy hooks only
    initProxyHooks(client);
}

void Netvars::restore() noexcept
{
    if (proxyHooks.spotted.addressOfOriginalProxy != nullptr)
        *proxyHooks.spotted.addressOfOriginalProxy = proxyHooks.spotted.originalProxy;

    if (proxyHooks.viewModelSequence.addressOfOriginalProxy != nullptr)
        *proxyHooks.viewModelSequence.addressOfOriginalProxy = proxyHooks.viewModelSequence.originalProxy;
    
    proxyHooksInitialized = false;
}

std::uint32_t Netvars::get(std::uint32_t hash) noexcept
{
    auto it = staticOffsets.find(hash);
    if (it != staticOffsets.end())
        return it->second;
    
    assert(false && "Netvar offset not found in static offsets table!");
    return 0;
}
