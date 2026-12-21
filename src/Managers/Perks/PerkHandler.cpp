#include "Managers/Animation/Utils/CooldownManager.hpp"
#include "Managers/Animation/Utils/AnimationUtils.hpp"
#include "Managers/Audio/MoansLaughs.hpp"
#include "Managers/Perks/PerkHandler.hpp"

#include "Managers/Animation/AnimationManager.hpp"



using namespace GTS;

namespace {

    float Perk_Acceleration_GetBonus(Actor* giant) {
        float bonus = std::clamp(GetGtsSkillLevel(giant) - 75.0f, 0.0f, 25.0f) * 0.01f;
        return 1.05f + bonus;
    }

    float Perk_LifeAbsorption_GetBonus(Actor* giant) {
        float bonus = std::clamp(GetGtsSkillLevel(giant) - 75.0f, 0.0f, 25.0f) * 0.02f;
        return 0.30f + bonus;
    }

    void Superiority_Emotions(Actor* giant) {
        int rng = RandomInt(0, 3);
        if (rng >= 2 && !IsActionOnCooldown(giant, CooldownSource::Emotion_Laugh)) {
            ActorHandle actorHandle = giant->CreateRefHandle();
            std::string taskname = std::format("LaughCheck_{}", giant->formID);

            ApplyActionCooldown(giant, CooldownSource::Emotion_Laugh);

            TaskManager::RunOnce(taskname, [=](auto& update){
                if (!actorHandle) {
                    return;
                }

                auto giantref = actorHandle.get().get();
                if (!giantref->Is3DLoaded()) {
                    return;
                }
                Sound_PlayLaughs(giantref, 1.0f, 0.14f, EmotionTriggerSource::Superiority);
                Task_FacialEmotionTask_Smile(giantref, 1.4f, "Cataclysm", 0.25f);
            });
        }
    }

    void Perk_Catalysmic_CheckForLaugh(Actor* giant) {
        const float giantScale = get_visual_scale(giant);
        float maxFootDistance = 58.0f * giantScale;

		NiAVObject* node = find_node(giant, "NPC Root [Root]");
        if (node) {
            NiPoint3 point = node->world.translate;
			if (DebugDraw::CanDraw(giant, DebugDraw::DrawTarget::kAnyGTS)) {
				DebugDraw::DrawSphere(glm::vec3(point.x, point.y, point.z), maxFootDistance, 600, {0.0f, 0.0f, 1.0f, 1.0f});
			}

			for (auto otherActor: find_actors()) {
				if (otherActor != giant && !otherActor->IsDead()) {
					float tinyScale = get_visual_scale(otherActor);
					if (giantScale / tinyScale > 4.0f) {
						NiPoint3 actorLocation = otherActor->GetPosition();
                        float distance = (point - actorLocation).Length();
                        if (distance <= maxFootDistance) {
							Superiority_Emotions(giant);
						}
					}
				}
			}
		}
    }

    void ManageSpellPerks(const AddPerkEvent& evt) {
        if (evt.actor->IsPlayerRef()) {
            if (evt.perk == Runtime::GetPerk(Runtime::PERK.GTSPerkGrowthDesireAug)) {
                PrintMessageBox("You're now able to grow and shrink yourself manually at will. By default, press L.Shift + 1 or 2. You can affect followers by pressing L.Shift + Left Arrow + Arrow Up, and can also affect self by pressing Left Arrow + Arrow Up");
            }
            if (evt.perk == Runtime::GetPerk(Runtime::PERK.GTSPerkShrinkAdept) && !Runtime::HasSpell(evt.actor, Runtime::SPEL.GTSSpellShrinkBolt)) {
                Runtime::AddSpell(evt.actor, Runtime::SPEL.GTSSpellShrinkBolt);
            }
            if (evt.perk == Runtime::GetPerk(Runtime::PERK.GTSPerkShrinkExpert) && !Runtime::HasSpell(evt.actor, Runtime::SPEL.GTSSpellShrinkStorm)) {
                Runtime::AddSpell(evt.actor, Runtime::SPEL.GTSSpellShrinkStorm);
            }
            if (evt.perk == Runtime::GetPerk(Runtime::PERK.GTSPerkEnlargeAdept) && !Runtime::HasSpell(evt.actor, Runtime::SPEL.GTSSpellGrowAllyAdept)) {
                Runtime::AddSpell(evt.actor, Runtime::SPEL.GTSSpellGrowAllyAdept);
                Runtime::AddSpell(evt.actor, Runtime::SPEL.GTSSpellGrowthAdept);
            }
            if (evt.perk == Runtime::GetPerk(Runtime::PERK.GTSPerkEnlargeExpert) && !Runtime::HasSpell(evt.actor, Runtime::SPEL.GTSSpellGrowAllyExpert)) {
                Runtime::AddSpell(evt.actor, Runtime::SPEL.GTSSpellGrowAllyExpert);
                Runtime::AddSpell(evt.actor, Runtime::SPEL.GTSSpellGrowthExpert);
            }
            if (evt.perk == Runtime::GetPerk(Runtime::PERK.GTSPerkTinyCalamity)) {
                const auto wop = Runtime::GetWordOfPower(Runtime::WOOP.GTSWordCatastrophe1);
                if (wop) {
                    if (!wop->GetKnown()) {
                        AddCalamityPerk();
                    }
                }
            }

            if (evt.perk == Runtime::GetPerk(Runtime::PERK.GTSPerkCalamity_UnlockWOP1)) {
                for (auto word: {Runtime::WOOP.GTSWordAb2, Runtime::WOOP.GTSWordCatastrophe2}) {
                    const auto wop = Runtime::GetWordOfPower(word);
                    if (wop) {
                        if (!wop->GetKnown()) {
                            Runtime::TeachWord(word);
                            Runtime::UnlockWord(word);
                        }
                    }
                }
            }

            if (evt.perk == Runtime::GetPerk(Runtime::PERK.GTSPerkCalamity_UnlockWOP2)) {
                for (auto word: {Runtime::WOOP.GTSWordAb3, Runtime::WOOP.GTSWordCatastrophe3}) {
                    const auto wop = Runtime::GetWordOfPower(word);
                    if (wop) {
                        if (!wop->GetKnown()) {
                            Runtime::TeachWord(word);
                            Runtime::UnlockWord(word);
                        }
                    }
                }
            }
        }
    }

    void ManageOtherPerks(const AddPerkEvent& evt) {
        Actor* actor = evt.actor;
        if (actor) {
            if (actor->IsPlayerRef() || IsTeammate(actor)) {
                auto data = Transient::GetActorData(actor);
                if (data) {
                    if (evt.perk == Runtime::GetPerk(Runtime::PERK.GTSPerkAcceleration)) {
                        data->PerkBonusSpeed = Perk_Acceleration_GetBonus(actor);
                    }
                }
            }
        }
    }

    void Perks_UpdateAccelerationPerk(TransientActorData* data, Actor* giant) {
        if (data && Runtime::HasPerkTeam(giant, Runtime::PERK.GTSPerkAcceleration)) {
            data->PerkBonusSpeed = Perk_Acceleration_GetBonus(giant);
        }
    }

    void StartStackDecayTask(Actor* giant, float stack_power, TransientActorData* data) {
        double stack_duration = 300.0;
        if (data) {
            data->Stacks_Task_ID++; // We can kill multiple actors in single frame, this should make all these tasks unique

            std::string name = std::format(
                "StackDecay_{}_{}_{}", 
                giant->formID, 
                Time::WorldTimeElapsed(), 
                data->Stacks_Task_ID
            );

            ActorHandle gianthandle = giant->CreateRefHandle();
            double Start = Time::WorldTimeElapsed();

            if (data->PerkLifeForceStolen < 0.0f) {
                data->PerkLifeForceStolen = 0.0f;
            }
            if (data->Stacks_Perk_LifeForce < 0) {
                data->Stacks_Perk_LifeForce = 0;
            }

            data->Stacks_Perk_LifeForce += 1;
            data->PerkLifeForceStolen += stack_power;

            //log::info("Life force stolen: {}, added power: {}", data->Perk_lifeForceStolen, stack_power);

            TaskManager::Run(name, [=](auto& progressData) {
                if (!gianthandle) {
                    return false;
                }
                double Finish = Time::WorldTimeElapsed();

                if (Finish - Start >= stack_duration) {
                    if (data) {
                        if (data->Stacks_Perk_LifeForce > 0) {
                            data->Stacks_Perk_LifeForce -= 1;
                            data->PerkLifeForceStolen -= stack_power;
                        } else if (data->Stacks_Perk_LifeForce == 0) {
                            return false;
                        }
                    }
                    return false;
                }
                return true;
            });
        }
    }


    void Perks_UpdateLifeForceAbsorptionPerk(TransientActorData* data, Actor* giant) {
        if (giant) {
            if (Runtime::HasPerkTeam(giant, Runtime::PERK.GTSPerkLifeAbsorption)) {
                int stack_limit = 25;
                if (data) {
                    if (data->Stacks_Perk_LifeForce < stack_limit) {
                        StartStackDecayTask(giant, Perk_LifeAbsorption_GetBonus(giant), data);
                    }
                }
            }
        }
    }
}

namespace GTS {

    std::string PerkHandler::DebugName() {
        return "::PerkHandler";
    }

    void PerkHandler::OnAddPerk(const AddPerkEvent& evt) {
        ManageSpellPerks(evt);
        ManageOtherPerks(evt);
    }

    void PerkHandler::OnRemovePerk(const RemovePerkEvent& evt) {
        Actor* actor = evt.actor;
        if (actor) {
            if (actor->IsPlayerRef() || IsTeammate(actor)) {
                auto data = Transient::GetActorData(actor);
                if (data) {
                    if (evt.perk == Runtime::GetPerk(Runtime::PERK.GTSPerkAcceleration)) {
                        data->PerkBonusSpeed = 1.0f;
                    }
                    if (evt.perk == Runtime::GetPerk(Runtime::PERK.GTSPerkLifeAbsorption)) {
                        data->PerkLifeForceStolen = 0.0f;
                        data->Stacks_Perk_LifeForce = 0;
                    }
                }
            }
        }
    }

    void PerkHandler::OnGTSLevelUp(Actor* a_actor) {
        if (a_actor) {
            if (const auto& data = Persistent::GetActorData(a_actor)) {
                if (!a_actor->IsPlayerRef()) { //Only NPC's
                    RuntimeGivePerksToNPC(a_actor, data->fGTSSkillLevel);
                }
            }
        }
    }

    void PerkHandler::ActorLoaded(RE::Actor* actor) {
        if (IsHuman(actor)) {
            SetNPCSkillLevelByPerk(actor);
            OnGTSLevelUp(actor);
        }
    }

    //GTS Skill Boosts For NPCs
    void PerkHandler::SetNPCSkillLevelByPerk(Actor* a_actor) {
        if (!a_actor) return;

        auto apply = [&](bool hasPerk, int minVal, int maxVal) {
            if (!hasPerk) return false;

            if (auto data = Persistent::GetActorData(a_actor); data) {
                if (static_cast<int>(data->fGTSSkillLevel) < minVal) {
                    data->fGTSSkillLevel = static_cast<float>(RandomInt(minVal, maxVal));
                    logger::trace("Setting skill level of: {} to: {}", a_actor->GetName(), data->fGTSSkillLevel);
                }
            }
            return true;
        };

        if (apply(Runtime::HasPerk(a_actor, Runtime::PERK.GTSNPCPerkSkilled100), 100, 100)) return;
        if (apply(Runtime::HasPerk(a_actor, Runtime::PERK.GTSNPCPerkSkilled90), 90, 95))    return;
        if (apply(Runtime::HasPerk(a_actor, Runtime::PERK.GTSNPCPerkSkilled70), 70, 75))    return;
        if (apply(Runtime::HasPerk(a_actor, Runtime::PERK.GTSNPCPerkSkilled50), 50, 55))    return;
        if (apply(Runtime::HasPerk(a_actor, Runtime::PERK.GTSNPCPerkSkilled30), 30, 35))    return;
        if (apply(Runtime::HasPerk(a_actor, Runtime::PERK.GTSNPCPerkSkilled10), 10, 15))    return;
    }

    void PerkHandler::RuntimeGivePerksToNPC(Actor* a_actor, float a_currentSkillLevel) {

        if (a_actor->GetActorBase()->UsesTemplate()) {
            logger::trace("Can't give perks to Templated NPC's");
            return;
        }


        static const re2::RE2 intRegex(R"((\d+))");

        for (const auto& perk : Runtime::PERK.List) {
            const auto& nam = str_tolower(perk.first);
            BGSPerk* perkptr = perk.second->Value;
            if (!perkptr) continue;
            if (perkptr->data.hidden || !perkptr->data.playable) continue;
            if (a_actor->HasPerk(perkptr)) continue;
            if (!nam.contains("gtsperk")) continue;
            
            TESConditionItem* cond = perkptr->perkConditions.head;

            //If null head: perk has no conditions

            //So there's a case (me <- (dumbass)) where if you use a synthesis patcher to remove all perk reqs the skilltree 
            //will obvs. not lock you out of later perks, BUT it will also mess up this condition checker.
            //So in the case that this happens we'll fall back to parsing the perk name itself as litterally all of them contain the req level.
            // eg. perkname (40).
            if (!cond) {
                std::string pname = perkptr->GetName();
                int reqLevel = -1;

                if (RE2::PartialMatch(pname, intRegex, &reqLevel)) {
                    if (reqLevel > 0 && a_currentSkillLevel >= reqLevel) {
                        a_actor->GetActorBase()->AddPerk(perkptr, 0);
                        logger::trace("Gave Conditionless Perk: {} to {}", perkptr->GetName(), a_actor->GetName());
                    }
                }

                continue;
            }

            //Traverse Condition Linked List and find the level req for the perk.
            while (cond) {
	            const FUNCTION_DATA& fd = cond->data.functionData;
                if (fd.function.get() == FUNCTION_DATA::FunctionID::kGetGlobalValue) {
                    if (TESGlobal* glob = static_cast<TESGlobal*>(cond->data.functionData.params[0])) {
                        if (glob->formID == Runtime::GLOB.GTSSkillLevel.Value->formID) {
                            float req = cond->data.comparisonValue.f;
                            
                            if (req <= a_currentSkillLevel) {
                                //If level req. met give the perk.
                                logger::trace("Gave Perk: {} to {}", perkptr->GetName(), a_actor->GetName());
                                a_actor->GetActorBase()->AddPerk(perkptr, 1);
                                a_actor->ApplyTemporaryPerk(perkptr);
                                break;
                            }
                        }
                    }
                }
                cond = cond->next;
            }
        }
        
        a_actor->ApplyPerksFromBase();
    }

    bool PerkHandler::Perks_Cataclysmic_HasStacks(Actor* giant) {
        auto transient = Transient::GetActorData(giant);
		if (transient) {
            bool HasPerk = Runtime::HasPerkTeam(giant, Runtime::PERK.GTSPerkCataclysmicStomp);
            return HasPerk && transient->Stacks_Perk_CataclysmicStomp > 0;
        }
        return false;
    }

    void PerkHandler::Perks_Cataclysmic_ManageStacks(Actor* giant, int add_stacks) {
		auto transient = Transient::GetActorData(giant);
		if (transient) {
            if (Runtime::HasPerkTeam(giant, Runtime::PERK.GTSPerkCataclysmicStomp)) {
                constexpr int stack_limit = 3;

                if (add_stacks > 0) {
                    transient->Stacks_Perk_CataclysmicStomp = std::min(transient->Stacks_Perk_CataclysmicStomp + add_stacks, stack_limit);
                }
                else {
                    if (transient->Stacks_Perk_CataclysmicStomp > 0) {
                        transient->Stacks_Perk_CataclysmicStomp -= 1;
                    }
                }
            }
		}
    }

    float PerkHandler::Perks_Cataclysmic_EmpowerStomp(Actor* giant) {
        constexpr float per_legendary_boost = 0.75f;
        constexpr float per_level_boost_mult = 0.5f;
        float Effect_Increase = 1.0f;
        if (PerkHandler::Perks_Cataclysmic_HasStacks(giant)) {
            float GTSLevel = GetGtsSkillLevel(giant) * 0.01f;
            float SkillLevel = std::clamp(GTSLevel - 0.6f, 0.0f, 0.4f) * per_level_boost_mult;
            float Legendary = std::clamp(GetLegendaryLevel(giant), 0.0f, 2.0f) * per_legendary_boost;
            
            float PowerBoost = 1.0f + ((0.15f + SkillLevel) * (Legendary + 1.0f));

            logger::info("Skill Level: {}, Legendary: {}", SkillLevel, Legendary);
            logger::info("Power Boost: {}", PowerBoost);

            Effect_Increase *= PowerBoost;

            PerkHandler::Perks_Cataclysmic_ManageStacks(giant);
            Perk_Catalysmic_CheckForLaugh(giant);
        }
        return Effect_Increase;
    }

    void PerkHandler::Perks_Cataclysmic_BuffStompSpeed(AnimationEventData& data, bool reset) {
		if (!reset && PerkHandler::Perks_Cataclysmic_HasStacks(&data.giant)) {
            float Legendary = std::clamp(GetLegendaryLevel(&data.giant), 0.0f, 2.0f);
			data.stage = 1;
			data.canEditAnimSpeed = true;
			data.animSpeed *= 1.265f + (0.265f * Legendary);
		} else {
			data.stage = 0;
            data.canEditAnimSpeed = false;
            data.animSpeed = 1.0f;
		}
	}

    void PerkHandler::KickPerk_ApplyKickSpeed(Actor* giant, float& speed) {
        constexpr float default_speed = 0.825f;
		speed = default_speed;
		if (Runtime::HasPerkTeam(giant, Runtime::PERK.GTSPerkKickPower)) {
			float bonus = std::max(0.0f, GetGtsSkillLevel(giant) - 65.0f) / 35.0f;
			bonus = 1.0f + std::min(bonus, 1.0f) * 0.35f;
            speed = default_speed * bonus;
		}
	}

	void PerkHandler::KickPerk_ChangeAnimSpeed(AnimationEventData& data, bool reset) {
        if (!reset) {
            data.stage = 1;
            data.canEditAnimSpeed = true;
            KickPerk_ApplyKickSpeed(&data.giant, data.animSpeed);
        } else {
            data.animSpeed = 1.0f;
            data.stage = 0;
            data.canEditAnimSpeed = false;
        }
	}

    void PerkHandler::KickPerk_ApplyDamage(Actor* giant, float& damage, float& power) {
		damage *= 0.85f;
		power *= 0.825f;
		if (Runtime::HasPerkTeam(giant, Runtime::PERK.GTSPerkKickPower)) {
			float bonus = std::max(0.0f, GetGtsSkillLevel(giant) - 65.0f) / 35.0f;
			bonus = 1.0f + std::min(bonus, 1.0f) * 0.30f;
            damage *= bonus;
            power *= bonus;
		}
	}

    void PerkHandler::UpdatePerkValues(Actor* giant, PerkUpdate Type) {
        if (giant) {
            auto data = Transient::GetActorData(giant);
            switch (Type) {
                case PerkUpdate::Perk_Acceleration: 
                    Perks_UpdateAccelerationPerk(data, giant);
                break;
                case PerkUpdate::Perk_LifeForceAbsorption:
                    Perks_UpdateLifeForceAbsorptionPerk(data, giant); 
                    // ^ Isn't called with 'KillActor' since it can be funny with Essential actors and grant more than 1 stack at once
                break;
                case PerkUpdate::Perk_None:
                break;
            }
        }
    }
}