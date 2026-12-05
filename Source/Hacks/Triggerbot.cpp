#include "../Config.h"
#include "../Memory.h"
#include <CSGO/EngineTrace.h>
#include <CSGO/Entity.h>
#include <CSGO/GlobalVars.h>
#include <CSGO/LocalPlayer.h>
#include <CSGO/UserCmd.h>
#include <CSGO/WeaponData.h>
#include <CSGO/WeaponId.h>
#include "Triggerbot.h"

static bool keyPressed;

void Triggerbot::updateInput(const Config& config) noexcept
{
    // No bind set = always active; bind set = must hold it
    keyPressed = !config.triggerbotHoldKey.isSet() || config.triggerbotHoldKey.isDown();
}

void Triggerbot::run(const csgo::EngineTrace& engineTrace, const OtherInterfaces& interfaces, const Memory& memory, const Config& config, csgo::UserCmd* cmd) noexcept
{
    if (!keyPressed)
        return;

    if (!localPlayer || !localPlayer.get().isAlive())
        return;

    if (localPlayer.get().nextAttack() > memory.globalVars->serverTime())
        return;

    if (localPlayer.get().isDefusing() || localPlayer.get().waitForNoAttack())
        return;

    const auto activeWeapon = csgo::Entity::from(retSpoofGadgets->client, localPlayer.get().getActiveWeapon());
    if (activeWeapon.getPOD() == nullptr)
        return;

    if (!activeWeapon.clip() || activeWeapon.nextPrimaryAttack() > memory.globalVars->serverTime())
        return;

    if (localPlayer.get().shotsFired() > 0 && !activeWeapon.isFullAuto())
        return;

    // Find config slot: specific weapon -> weapon class -> global (slot 0)
    // weaponIndex==0 means "not found" but slot 0 IS the global config,
    // so we try specific first, then fall through to 0.
    int weaponIndex = getWeaponIndex(activeWeapon.itemDefinitionIndex());
    if (weaponIndex <= 0 || !config.triggerbot[weaponIndex].enabled) {
        int classIndex = getWeaponClass(activeWeapon.itemDefinitionIndex());
        if (classIndex > 0 && config.triggerbot[classIndex].enabled)
            weaponIndex = classIndex;
        else
            weaponIndex = 0; // global slot
    }

    const auto& cfg = config.triggerbot[weaponIndex];

    if (!cfg.enabled)
        return;

    static float lastShotTime = 0.0f;
    static float burstEndTime = 0.0f;

    const float now = memory.globalVars->realtime;

    // Still in burst window — keep firing
    if (now < burstEndTime) {
        cmd->buttons |= csgo::UserCmd::IN_ATTACK;
        return;
    }

    // Shot delay not elapsed yet
    if (now - lastShotTime < cfg.shotDelay / 1000.0f)
        return;

    if (!cfg.ignoreFlash && localPlayer.get().isFlashed())
        return;

    if (cfg.scopedOnly && activeWeapon.isSniperRifle() && !localPlayer.get().isScoped())
        return;

    const auto weaponData = activeWeapon.getWeaponData();
    if (!weaponData)
        return;

    const auto startPos = localPlayer.get().getEyePosition();
    const auto endPos   = startPos + csgo::Vector::fromAngle(cmd->viewangles + localPlayer.get().getAimPunch()) * weaponData->range;

    if (!cfg.ignoreSmoke && memory.lineGoesThroughSmoke(startPos, endPos, 1))
        return;

    csgo::Trace trace;
    engineTrace.traceRay({ startPos, endPos }, 0x46004009, localPlayer.get().getPOD(), trace);

    const auto entity = csgo::Entity::from(retSpoofGadgets->client, trace.entity);
    if (entity.getPOD() == nullptr || !entity.isPlayer())
        return;

    if (!cfg.friendlyFire && !localPlayer.get().isOtherEnemy(memory, entity))
        return;

    if (entity.gunGameImmunity())
        return;

    if (cfg.hitgroup != 0 && trace.hitgroup != cfg.hitgroup)
        return;

    // Damage calc
    float damage = (activeWeapon.itemDefinitionIndex() != WeaponId::Taser
        ? HitGroup::getDamageMultiplier(trace.hitgroup)
        : 1.0f) * weaponData->damage
        * std::pow(weaponData->rangeModifier, trace.fraction * weaponData->range / 500.0f);

    if (float armorRatio{ weaponData->armorRatio / 2.0f };
        activeWeapon.itemDefinitionIndex() != WeaponId::Taser
        && HitGroup::isArmored(trace.hitgroup, entity.hasHelmet()))
    {
        damage -= (entity.armor() < damage * armorRatio / 2.0f
            ? entity.armor() * 4.0f
            : damage) * (1.0f - armorRatio);
    }

    const int minDmg = cfg.killshot ? entity.health() : cfg.minDamage;
    if (damage < minDmg)
        return;

    cmd->buttons |= csgo::UserCmd::IN_ATTACK;
    lastShotTime = now;
    if (cfg.burstTime > 0.0f)
        burstEndTime = now + cfg.burstTime;
}
