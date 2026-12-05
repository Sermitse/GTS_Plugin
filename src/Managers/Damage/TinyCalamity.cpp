#include "Managers/Damage/TinyCalamity.hpp"

#include "Config/Config.hpp"

#include "Managers/Animation/Controllers/VoreController.hpp"
#include "Managers/Size_Killmoves/SizeKillMove_WrathfulCalamity.hpp"
#include "Managers/Animation/Utils/TurnTowards.hpp"
#include "Managers/Animation/Utils/CooldownManager.hpp"
#include "Managers/Animation/Utils/AnimationUtils.hpp"
#include "Managers/Animation/TinyCalamity_Shrink.hpp"
#include "Managers/Animation/AnimationManager.hpp"
#include "Managers/Perks/PerkHandler.hpp"
#include "Managers/AttributeManager.hpp"
#include "Utils/MovementForce.hpp"
#include "Utils/Looting.hpp"
#include "Managers/Damage/CollisionDamage.hpp"
#include "Managers/AI/AIFunctions.hpp"
#include "Managers/GTSSizeManager.hpp"
#include "Magic/Effects/Common.hpp"


#include "Utils/DeathReport.hpp"
#include "Managers/Audio/MoansLaughs.hpp"

using namespace GTS;

namespace {
    static constexpr std::array<WeightedNode, 3> candidates = {{
        { "NPC Head [Head]",      0.50f },
        { "NPC R Hand [RHnd]",    0.30f },
        { "R Breast01",       0.20f },
    }};

    NiAVObject* GetRandomizedFocusNode(Actor* giant) {
        std::vector<std::pair<NiAVObject*, float>> nodes;

        for (const auto& candidate : candidates) {
            if (auto node = find_node(giant, candidate.name)) {
                nodes.emplace_back(node, candidate.weight);
            }
        }

        if (nodes.empty()) {
            return find_node(giant, "NPC R Hand [RHnd]");
        }

        float total = 0.0f;
        for (const auto& [_, weight] : nodes) {
            total += weight;
        }

        float r = RandomFloat(0.0f, total);

        for (const auto& [node, weight] : nodes) {
            if (r < weight) {
                return node;
            }
            r -= weight;
        }

        return nodes.back().first;
    }

    void ScareEnemies(Actor* giant)  {
		int FearChance = RandomInt(0, 2);
		if (FearChance <= 0) {
			Runtime::CastSpell(giant, giant, Runtime::SPEL.GTSSpellFear);
		}
	}

    void PlayGoreEffects(Actor* giant, Actor* tiny) {
        if (!IsLiving(tiny)) {
            SpawnDustParticle(tiny, giant, "NPC Root [Root]", 3.0f);
        } else {
            if (!Config::General.bLessGore) {
                auto root = find_node(tiny, "NPC Root [Root]");
                if (root) {
                    float currentSize = get_visual_scale(tiny);
                    SpawnParticle(tiny, 0.60f, "GTS/Damage/Explode.nif", root->world.rotate, root->world.translate, currentSize * 1.25f, 7, root);
                    SpawnParticle(tiny, 0.60f, "GTS/Damage/Explode.nif", root->world.rotate, root->world.translate, currentSize * 1.25f, 7, root);
                    SpawnParticle(tiny, 0.60f, "GTS/Damage/Crush.nif", root->world.rotate, root->world.translate, currentSize * 1.25f, 7, root);
                    SpawnParticle(tiny, 0.60f, "GTS/Damage/Crush.nif", root->world.rotate, root->world.translate, currentSize * 1.25f, 7, root);
                    SpawnParticle(tiny, 1.20f, "GTS/Damage/ShrinkOrCrush.nif", NiMatrix3(), root->world.translate, currentSize * 12.5f, 7, root);
                }
            }
            Runtime::PlayImpactEffect(tiny, Runtime::IDTS.GTSBloodSprayImpactSet, "NPC Root [Root]", NiPoint3{0, 0, -1}, 512, false, true);
            Runtime::PlayImpactEffect(tiny, Runtime::IDTS.GTSBloodSprayImpactSet, "NPC Root [Root]", NiPoint3{0, 0, -1}, 512, false, true);
            Runtime::PlayImpactEffect(tiny, Runtime::IDTS.GTSBloodSprayImpactSet, "NPC Root [Root]", NiPoint3{0, 0, -1}, 512, false, true);
            Runtime::CreateExplosion(tiny, get_visual_scale(tiny) * 0.5f, Runtime::EXPL.GTSExplosionBlood);
        }
    }

    void RefreshDuration(Actor* giant) {
        if (Runtime::HasPerk(giant, Runtime::PERK.GTSPerkTinyCalamityAug)) {
            AttributeManager::OverrideSMTBonus(0.75f); // Reduce speed after crush
        } else {
            AttributeManager::OverrideSMTBonus(0.35f); // Reduce more speed after crush
        }
    }

    bool Collision_AllowTinyCalamityCrush(Actor* giant, Actor* tiny) {
        if (IsEssential(giant, tiny)) {
            return false;
        }
        float giantHp = GetAV(giant, ActorValue::kHealth);
		float tinyHp = GetAV(tiny, ActorValue::kHealth);

        float Multiplier = (get_visual_scale(giant) + 0.5f) / get_visual_scale(tiny);

        if (giantHp >= ((tinyHp / Multiplier) * 1.25f)) {
            return true;
        }
    	else {
            return false;
        }
    }

    void FullSpeed_ApplyEffect(Actor* giant, float speed) {
        auto transient = Transient::GetActorData(giant);
		if (transient) {
            bool& CanApplyEffect = transient->SMTReachedMaxSpeed;
            if (speed < 1.0f) {
                CanApplyEffect = true;
            } else if (speed >= 1.0f && CanApplyEffect) {
                CanApplyEffect = false;
                Runtime::PlaySoundAtNode(Runtime::SNDR.GTSSoundTinyCalamity_ReachedSpeed, giant, 1.0f, "NPC COM [COM ]");
            } 
        }
    }
}

namespace GTS {
    bool TinyCalamity_WrathfulCalamity(Actor* giant, std::vector<Actor*> preys) {
        if (preys.empty()) {
            return false;
        }
        bool perform = false;
        if (Runtime::HasPerkTeam(giant, Runtime::PERK.GTSPerkTinyCalamityRage) && TinyCalamityActive(giant) && !giant->IsSneaking()) {
            float threshold = 0.25f;
            float level_bonus = std::clamp(GetGtsSkillLevel(giant) - 70.0f, 0.0f, 0.30f);
            threshold += level_bonus;
            threshold *= GetCalamityPowerLevelScaled(giant, 0.5f);

            float duration = 0.35f;

            bool OnCooldown = IsActionOnCooldown(giant, CooldownSource::Misc_TinyCalamity_WrathfulCalamity);
            for (auto tiny: preys) {
                if (tiny) {
                    if ((IsHuman(tiny) || IsHumanoid(tiny)) && IsHostile(giant, tiny)) {
                        float health = GetHealthPercentage(tiny);

                        float gts_hp = GetMaxAV(giant, ActorValue::kHealth);
                        float tiny_hp = GetMaxAV(tiny, ActorValue::kHealth);

                        float min_cap = SizeManager::BalancedMode() ? 0.5f : 1.0f;
                        float difference = std::clamp(gts_hp / tiny_hp, min_cap, giant->IsPlayerRef() ? 2.0f : 4.0f); // Npc's can 1shot at full hp

                        threshold *= difference;

                        if (health <= threshold && !OnCooldown) {
                            if (IsBeingHeld(giant, tiny) || IsRagdolled(tiny)) {
                                return false;
                            }
                            ApplyActionCooldown(giant, CooldownSource::Misc_TinyCalamity_WrathfulCalamity);
                            Animation_TinyCalamity::AddToData(giant, tiny, 1.0f);

                            AnimationManager::StartAnim("InstaKill_Start_Tiny", tiny);
                            AnimationManager::StartAnim("InstaKill_Start_GTS", giant);

                            DisarmActor(giant);
                            DisarmActor(tiny);
                            FaceOpposite(giant, tiny);
 
                            auto node = GetRandomizedFocusNode(giant);
                        
                            StartWrathfulCalamityKillmove(giant, tiny, node, DamageSource::Overkill, 10000.0f, 0.05f, false, true);
                            perform = true;
                        } else {
                            if (giant->IsPlayerRef()) {
                                if (!OnCooldown) {
                                    std::string message = std::format("{} is too healthy for Wrathful Calamity", tiny->GetDisplayFullName());
                                    Notify("Health: {:.0f}%; Requirement: {:.0f}%", health * 100.0f, threshold * 100.0f);
                                    shake_camera(giant, 0.45f, 0.30f);
                                    NotifyWithSound(giant, message);
                                } else {
                                    std::string message = std::format("{} is on a cooldown: {:.1f} sec", "Wrathful Calamity", GetRemainingCooldown(giant, CooldownSource::Misc_TinyCalamity_WrathfulCalamity));
                                    shake_camera(giant, 0.45f, 0.30f);
                                    NotifyWithSound(giant, message);
                                }
                            } else {
                                Cprint("{} tried to start Wrathful Calamity", giant->GetDisplayFullName());
                                Cprint("On Cooldown:{} ", OnCooldown);
                                Cprint("Health: {:.0f}%; Requirement: {:.0f}%", health * 100.0f, threshold * 100.0f);
                                logger::info("{} tried to start Wrathful Calamity", giant->GetDisplayFullName());
                                logger::info("On Cooldown:{} ", OnCooldown);
                                logger::info("Health: {:.0f}%; Requirement: {:.0f}%", health * 100.0f, threshold * 100.0f);
                            }
                        }
                    } else {
                        if (giant->IsPlayer()) {
                            std::string message;
                            if (!IsHostile(giant, tiny)) {
                                message = std::format("{} is friendly", tiny->GetDisplayFullName());
                            } else if (bool nonHuman = !(IsHuman(tiny) || IsHumanoid(tiny))) {
                                message = std::format("{} isn't a human", tiny->GetDisplayFullName());
                            }
                            shake_camera(giant, 0.45f, 0.30f);
                            NotifyWithSound(giant, message);
                        }
                    }
                } 
            }  
        }
        return perform;
    }

    void TinyCalamity_ShrinkActor(Actor* giant, Actor* tiny, float shrink) {
       GTS_PROFILE_SCOPE("TinyCalamity: ShrinkActor");
        if (TinyCalamityActive(giant)) {
            bool HasPerk = Runtime::HasPerk(giant, Runtime::PERK.GTSPerkTinyCalamitySizeSteal);
            float limit = Minimum_Actor_Scale / GetSizeFromBoundingBox(tiny);
            if (HasPerk) {
				DamageAV(giant, ActorValue::kHealth, -shrink * 1.25f);
                shrink *= 1.25f;
			}
            
            shrink *= Config::Balance.fSizeDamageMult * 0.0001675f;
            float target_scale = get_target_scale(tiny);
            logger::info("Shrinking {} for: {}", tiny->GetDisplayFullName(), shrink);
            if (target_scale < limit) {
                set_target_scale(tiny, limit);
            } else {
                if (target_scale - shrink < limit) {
                    shrink = target_scale - limit;
                }
                if (shrink > 0.0f) {
                    ShrinkActor(tiny, shrink, 0.0f);
                }
            }
        }
    }

    void TinyCalamity_ExplodeActor(Actor* giant, Actor* tiny) {
        ModSizeExperience_Crush(giant, tiny, true);

        if (!tiny->IsDead()) {
            KillActor(giant, tiny);
        }

        PerkHandler::UpdatePerkValues(giant, PerkUpdate::Perk_LifeForceAbsorption);

        ActorHandle giantHandle = giant->CreateRefHandle();
        ActorHandle tinyHandle = tiny->CreateRefHandle();

        CrushBonuses(giant, tiny);                             // common.hpp
        PlayGoreEffects(tiny, giant);    
        MoveItems(giantHandle, tinyHandle, tiny->formID, DamageSource::Collision);

        tiny->Attacked(giant);
        
        ReportDeath(giant, tiny, DamageSource::Collision);

        float OldScale = AnimationVars::General::GiantessScale(giant);
        AnimationVars::General::SetGiantessScale(giant, 1.0f);

        int Random = RandomInt(1, 4);
		if (Random >= 4 && !IsActionOnCooldown(giant, CooldownSource::Emotion_Moan_Crush) && Runtime::HasPerk(giant, Runtime::PERK.GTSPerkGrowthDesire)) {
            Task_FacialEmotionTask_Smile(giant, 1.25f, "CollideSmile", RandomFloat(0.0f, 0.7f), 0.5f);
			Sound_PlayLaughs(giant, 1.0f, 0.14f, EmotionTriggerSource::Overkill);
		}

        shake_camera(giant, 1.7f, 0.8f);
        StaggerActor(giant, 0.5f);
        RefreshDuration(giant);

        Runtime::PlaySound(Runtime::SNDR.GTSSoundCrushDefault, giant, 1.0f, 1.0f);

        if (!tiny->IsPlayerRef()) {
            Disintegrate(tiny); // Set critical stage 4 on actors
        } else if (tiny->IsPlayerRef()) {
            TriggerScreenBlood(50);
            tiny->SetAlpha(0.0f); // Player can't be disintegrated, so we make player Invisible
        }
        
        Runtime::PlaySoundAtNode(Runtime::SNDR.GTSSoundTinyCalamity_Crush, giant, 1.0f, "NPC COM [COM ]");
        AnimationVars::General::SetGiantessScale(giant, OldScale);
        DecreaseShoutCooldown(giant);

        ScareEnemies(giant);
    }

    void TinyCalamity_StaggerActor(Actor* giant, Actor* tiny, float giantHp) { // when we can't explode the target
        float OldScale = AnimationVars::General::GiantessScale(giant);
        AnimationVars::General::SetGiantessScale(giant, 1.0f);
        const float sizeDifference = get_scale_difference(giant, tiny, SizeType::VisualScale, false, false);
        logger::info("Size Diff: {}", sizeDifference);
        if (sizeDifference >= 0.4f) {
            PushForward(giant, tiny, 800);
            AddSMTDuration(giant, 2.5f);
            StaggerActor(giant, 0.5f); // play stagger on the player
        } else {
            if (sizeDifference >= 0.20f) {
                PushBackwards(giant, giant, 600);
                AddSMTDuration(giant, 0.5f);
                StaggerActor(tiny, 0.5f); // Now stagger 'Tiny' instead
            } else {
                PushBackwards(giant, giant, 1200);
            }
        }
        

        tiny->Attacked(giant);

        DamageAV(tiny, ActorValue::kHealth, giantHp * 0.75f);
        DamageAV(giant, ActorValue::kHealth, giantHp * 0.25f);

        float hpcalc = (giantHp * 0.75f)/800.0f;
        float xp = std::clamp(hpcalc, 0.0f, 0.12f);
        update_target_scale(tiny, -0.06f, SizeEffectType::kShrink);
        ModSizeExperience(giant, xp);

        Runtime::PlaySoundAtNode(Runtime::SNDR.GTSSoundTinyCalamity_Impact, giant, 1.0f, "NPC COM [COM ]");
        shake_camera_at_node(giant, "NPC COM [COM ]", 16.0f, 1.0f);
        
        if (IsEssential(giant, tiny)) {
            Notify("{} is essential", tiny->GetDisplayFullName());
        } else {
            Notify(sizeDifference < 0.4f ? "{} is too large to be crushed" : "{} is too tough to be crushed", tiny->GetDisplayFullName());
        }

        AnimationVars::General::SetGiantessScale(giant, OldScale);
        RefreshDuration(giant);
    }

    void TinyCalamity_SeekActors(Actor* giant) {
       GTS_PROFILE_SCOPE("TinyCalamity: SeekActors");
        if (giant->IsPlayerRef()) {
            if (giant->AsActorState()->IsSprinting() && TinyCalamityActive(giant)) {
                auto node = find_node(giant, "NPC Pelvis [Pelv]");
                if (!node) {
                    return;
                }
                NiPoint3 NodePosition = node->world.translate;

                float giantScale = get_visual_scale(giant);

                constexpr float BASE_DISTANCE = 52.0f;
                float CheckDistance = BASE_DISTANCE*giantScale;

                if (DebugDraw::CanDraw(giant, DebugDraw::DrawTarget::kPlayerAndFollowers)) {
                    DebugDraw::DrawSphere(glm::vec3(NodePosition.x, NodePosition.y, NodePosition.z), CheckDistance, 100, {0.0f, 1.0f, 1.0f, 1.0f});
                }

                NiPoint3 giantLocation = giant->GetPosition();
                for (auto otherActor: find_actors()) {
                    if (otherActor != giant) {
                        NiPoint3 actorLocation = otherActor->GetPosition();
                        if ((actorLocation - giantLocation).Length() < BASE_DISTANCE*giantScale*3.0f) {
                            int nodeCollisions = 0;

                            auto model = otherActor->GetCurrent3D();

                            if (model) {
                                VisitNodes(model, [&nodeCollisions, NodePosition, CheckDistance](NiAVObject& a_obj) {
                                    float distance = (NodePosition - a_obj.world.translate).Length();
                                    if (distance < CheckDistance) {
                                        nodeCollisions += 1;
                                        return false;
                                    }
                                    return true;
                                });
                            }
                            if (nodeCollisions > 0) {
                                TinyCalamity_CrushCheck(giant, otherActor);
                            }
                        }
                    }
                }
            }
        }
    }

    void TinyCalamity_CrushCheck(Actor* giant, Actor* tiny) {
		GTS_PROFILE_SCOPE("TinyCalamity: CrushCheck");
		if (giant == tiny) {
			return;
		}
        if (IsBeingHeld(giant, tiny)) { // Don't explode the ones in our hand
            return;
        }

		if (const auto& Data = Persistent::GetActorData(giant)) {
            float giantHp = GetAV(giant, ActorValue::kHealth);
            if (giantHp > 0.0f) {
                if (Data->fSMTRunSpeed >= 1.0f) {
                    if (Collision_AllowTinyCalamityCrush(giant, tiny)) {
                        tiny->StartCombat(giant);
                        TinyCalamity_ExplodeActor(giant, tiny);
                    } else {
                        tiny->StartCombat(giant);
                        TinyCalamity_StaggerActor(giant, tiny, giantHp);
                    } 
                } else if (!IsActionOnCooldown(tiny, CooldownSource::Misc_TinyCalamity_RunPushAway)) { // Non max speed behavior
                    const float sizeDifference = get_scale_difference(giant, tiny, SizeType::VisualScale, false, false);
                    if (Data->fSMTRunSpeed >= 0.25f) { // Try to push away
                        if (sizeDifference >= 1.0f - Data->fSMTRunSpeed * 0.4f) {
                            ApplyActionCooldown(tiny, CooldownSource::Misc_TinyCalamity_RunPushAway);
                            PushForward(giant, tiny, std::clamp(400.0f * sizeDifference, 300.0f, 800.0f));
                        }
                    } else if (sizeDifference >= 0.85f - Data->fSMTRunSpeed * 0.25f) { // Try to just stagger
                        ApplyActionCooldown(tiny, CooldownSource::Misc_TinyCalamity_RunPushAway);
                        StaggerActor(tiny, 0.25f + Data->fSMTRunSpeed);
                    }
                }
            }
		}
	}

    // Manages SMT bonus speed
    void TinyCalamity_BonusSpeed(Actor* giant) {
		auto Attributes = Persistent::GetActorData(giant);
		float Gigantism = 1.0f + (Ench_Aspect_GetPower(giant) * 0.25f);

        float speed = 1.0f; 
        float decay = 1.0f;
        float cap = 1.0f;

		float& currentspeed = Attributes->fSMTRunSpeed;
        // SMT Active and sprinting
		if (giant->AsActorState()->IsSprinting() && TinyCalamityActive(giant)) {

			if (Runtime::HasPerk(giant, Runtime::PERK.GTSPerkTinyCalamityAug)) {
				speed = 1.25f;
                decay = 1.5f;
				cap = 1.10f;
			}

            // increase MS
			currentspeed += 0.004400f * speed * Gigantism * 10;

			currentspeed = std::min(currentspeed, cap);

			FullSpeed_ApplyEffect(giant, currentspeed);
		}
    	else { // else decay bonus speed over time
			if (currentspeed > 0.0f) {
				currentspeed -= (0.045000f * 10) / decay;
			} else if (currentspeed <= 0.0f) {
				currentspeed = 0.0f;
			} 
		}
    }
}