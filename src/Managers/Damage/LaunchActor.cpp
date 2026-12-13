#include "Managers/Damage/LaunchActor.hpp"
#include "Managers/GTSSizeManager.hpp"

#include "Config/Config.hpp"

#include "Managers/Damage/LaunchPower.hpp"
#include "Utils/DeathReport.hpp"

#include "Managers/CrushManager.hpp"

#include "Managers/HighHeel.hpp"
#include "Managers/Damage/LaunchObject.hpp"

#include "Managers/Animation//Utils/CooldownManager.hpp"
#include "Managers/Animation/Utils/AnimationUtils.hpp"
#include "Managers/Damage/Utils/SizeDamageUtils.hpp"

#include "Managers/Audio/MoansLaughs.hpp"
#include "Managers/Audio/GoreAudio.hpp"



using namespace GTS;

namespace {
	constexpr float BASE_CHECK_DISTANCE = 20.0f;
	constexpr std::array<std::string_view, 2> THIGH_NODES  = { "NPC L Thigh [LThg]", "NPC R Thigh [RThg]" };
	constexpr std::array<std::array<std::string_view, 2>, 2> BREAST_NODES = {{
		{ "L Breast03",   "R Breast03"   },   
		{ "NPC L Breast", "NPC R Breast" }    
	}};

	std::vector<NiPoint3> GetPairPoints(Actor* giant, const std::array<std::string_view, 2>& names) {
		std::vector<NiPoint3> points;
		for (auto name : names) {
			auto node = find_node(giant, name);
			if (!node) {
				return {};
			}
			points.push_back(node->world.translate);
		}
		return points;
	}

	bool ObliterateCheck(Actor* giant, Actor* tiny, float sizeRatio, float damage) {
		if (sizeRatio >= Overkills_Obliteration_Diff_Requirement && GetAV(tiny, ActorValue::kHealth) < damage * 0.5f) {
			if (CrushManager::GetSingleton().CanCrush(giant, tiny)) {
				if (!IsMechanical(tiny)) {
					float scale = get_corrected_scale(tiny);
					PlayCrushSoundOnTiny(giant, tiny, false, scale);
				}
				bool OnCooldown = IsActionOnCooldown(giant, CooldownSource::Emotion_Moan_Crush);
				if (!OnCooldown) {
					Task_FacialEmotionTask_Smile(giant, 1.25f, "ObliterateSmile", RandomFloat(0.0f, 0.7f));
					Sound_PlayLaughs(giant, 1.0f, 0.14f, EmotionTriggerSource::Overkill);
					ApplyActionCooldown(giant, CooldownSource::Emotion_Moan_Crush);
				}
				
				

				ReportDeath(giant, tiny, DamageSource::Shockwave, false);
				CrushManager::Crush(giant, tiny);

				return true;
			}
			return false;
		}
		return false;
	}

	float GetActorRagdollThreshold(Actor* giant) {
		float threshold = 8.0f;
		if (Runtime::HasPerkTeam(giant, Runtime::PERK.GTSPerkRumblingFeet)) {
			threshold *= 0.75f;
		}
		return threshold;
	}

	void LaunchAtCleavage(Actor* giant, float radius, float power) {
		auto BreastL = find_node(giant, "NPC L Breast");
		auto BreastR = find_node(giant, "NPC R Breast");
		auto BreastL03 = find_node(giant, "L Breast03");
		auto BreastR03 = find_node(giant, "R Breast03");
		if (BreastL03 && BreastR03) {
			LaunchActor::LaunchAtNode(giant, radius, power, BreastL03);
			LaunchActor::LaunchAtNode(giant, radius, power, BreastR03);
		} else if (BreastL && BreastR) {
			LaunchActor::LaunchAtNode(giant, radius, power, BreastL);
			LaunchActor::LaunchAtNode(giant, radius, power, BreastR);
		}
	}
}


namespace GTS {

	void LaunchActor::ApplyLaunchToActor(Actor* giant, Actor* tiny, float force, float launch_power) {
		GTS_PROFILE_SCOPE("LaunchActor: ApplyLaunchToActor");
		if (AnimationVars::Tiny::IsBeingShrunk(tiny)) {
			return;
		}
		if (IsBeingHeld(giant, tiny)) {
			return;
		}
		if (AnimationVars::Tiny::IsBeingGrinded(tiny)) {
			return; // Disallow to launch if we're grinding an actor
		}

		float BaseDamage = Damage_Shockwave_LaunchActor * Config::Balance.fSizeDamageMult;
		float giantSize = get_visual_scale(giant);
		float tinySize = std::clamp(get_visual_scale(tiny), 0.5f, 1000000.0f); // clamp else they will fly into the sky
		float highheel = GetHighHeelsBonusDamage(tiny, true);

		float startpower = Push_Actor_Upwards * highheel * (1.0f + Potion_GetMightBonus(giant)); // determines default power of launching someone
		
		if (Runtime::HasPerkTeam(giant, Runtime::PERK.GTSPerkRumblingFeet)) {
			startpower *= 1.25f;
		}

		float threshold = 6.0f;
		float SMT = 1.0f;

		bool OwnsPerk = false;

		if (TinyCalamityActive(giant)) {
			launch_power *= 0.5f;
			threshold = 0.92f / GetCalamityPowerLevelScaled(giant, 1.5f);
			force += 0.02f;

			if (GetCalamityPowerLevel(giant) > 1.5f) {
				BaseDamage *= GetCalamityPowerLevel(giant, 0.5f);
				launch_power *= 0.5f; // Reduce even more
			}
		}
		float Adjustment = GetSizeFromBoundingBox(tiny);
		
		float sizeRatio = giantSize/(tinySize * Adjustment);

		bool IsLaunching = IsActionOnCooldown(tiny, CooldownSource::Damage_Launch);
		if (!IsLaunching) {
			if (sizeRatio > threshold) {
				if (force >= 0.10f) {
					float power = (1.0f * launch_power) / Adjustment;
					if (Runtime::HasPerkTeam(giant, Runtime::PERK.GTSPerkDisastrousTremmor)) {
						float might = 1.0f + Potion_GetMightBonus(giant);
						BaseDamage *= 2.0f * might;
						OwnsPerk = true;
						power *= 1.5f;
					}

					ApplyActionCooldown(tiny, CooldownSource::Damage_Launch);

					if (Runtime::HasPerkTeam(giant, Runtime::PERK.GTSPerkDeadlyRumble) && CanDoDamage(giant, tiny, true)) {

						float damage = BaseDamage * BalanceSizeDamage(sizeRatio) * force * highheel;
						if (OwnsPerk) { // Apply only when we have DisastrousTremor perk
							update_target_scale(tiny, -(damage / 1500) * Config::Balance.fSizeDamageMult, SizeEffectType::kShrink);

							if (get_target_scale(tiny) < 0.12f/Adjustment) {
								set_target_scale(tiny, 0.12f/Adjustment);
							}
						}

						if (Runtime::HasPerkTeam(giant, Runtime::PERK.GTSPerkRuinousStride) || GetCalamityPowerLevel(giant) > 1.5f) {
							if ((tiny->IsDead() || GetAV(tiny,ActorValue::kHealth) <= 0.0f) && GetCalamityPowerLevel(giant) > 1.5f) {
								damage *= GetCalamityPowerLevel(giant, 5.0f);
								sizeRatio *= GetCalamityPowerLevel(giant, 9.0f);
							}
							if (ObliterateCheck(giant, tiny, sizeRatio, damage * 1.5f)) {
								return;
							}
							damage *= 1.5f;
						}
						
						InflictSizeDamage(giant, tiny, damage);
					}

					if (GetAV(tiny, ActorValue::kHealth) > 0.0f && (IsRagdolled(tiny) || IsinRagdollState(tiny))) { // Don't launch again
						return;
					}

					NiPoint3 Push = NiPoint3(0, 0, GetLaunchPowerFor(giant, sizeRatio, LaunchType::Actor_Launch, startpower * force * power));
					PushActorAway(giant, tiny, 1.0f);

					std::string name = std::format("LaunchOther_{}_{}", giant->formID, tiny->formID);
					ActorHandle tinyHandle = tiny->CreateRefHandle();
					double startTime = Time::WorldTimeElapsed();

					TaskManager::Run(name, [=](auto& update){
						if (tinyHandle) {
							double endTime = Time::WorldTimeElapsed();
							auto tinyref = tinyHandle.get().get();
							if ((endTime - startTime) > 0.05) {
								ApplyManualHavokImpulse(tinyref, Push.x, Push.y, Push.z, 1.0f);
								return false;
							}
							return true;
						}
						return true;
					});
				}
			} else if (sizeRatio > threshold * 0.86f && sizeRatio < threshold) {
				ApplyActionCooldown(tiny, CooldownSource::Damage_Launch);
				StaggerActor(tiny, 0.25f);
			}
		}
	}

	void LaunchActor::ApplyLaunch_At(Actor* giant, float radius, float power, FootEvent kind) {
		if (giant->IsPlayerRef() || IsTeammate(giant) || EffectsForEveryone(giant)) {
			switch (kind) {
				case FootEvent::Left: 
					LaunchAtCustomNode(giant, radius, power, LaunchSource::Foot, GetFootCoordinates(giant, false, true));
				break;
				case FootEvent::Right:
					LaunchAtCustomNode(giant, radius, power, LaunchSource::Foot, GetFootCoordinates(giant, true, true));
				break;
				case FootEvent::Butt:
					LaunchAtCustomNode(giant, radius, power, LaunchSource::Normal, GetPairPoints(giant, THIGH_NODES));
				break;
				case FootEvent::Breasts:
					for (const auto& pair : BREAST_NODES) {
						if (auto points = GetPairPoints(giant, pair); !points.empty()) {
							LaunchAtCustomNode(giant, radius, power, LaunchSource::Normal, points);
							break;
						}
					}
				break;
			}
		}
	}

	void LaunchActor::LaunchAtNode(Actor* giant, float radius, float power, std::string_view node, LaunchSource source) {
		auto bone = find_node(giant, node);
		if (bone) {
			LaunchActor::LaunchAtCustomNode(giant, radius, power, source, {bone->world.translate});
		}
	}

	void LaunchActor::LaunchAtNode(Actor* giant, float radius, float power, NiAVObject* node, LaunchSource source) {
		if (node) {
			auto Coords = node->world.translate;
			LaunchActor::LaunchAtCustomNode(giant, radius, power, source, {Coords});
		}
	}

	void LaunchActor::LaunchAtCustomNode(Actor* giant, float radius, float power, LaunchSource source, const std::vector<NiPoint3> Coords) {
		GTS_PROFILE_SCOPE("LaunchActor: LaunchAtCustomNode");
		if (!giant) {
			return;
		}
		if (giant->IsPlayerRef() || IsTeammate(giant) || EffectsForEveryone(giant)) {
			float giantScale = get_visual_scale(giant);
			const float min_distance = Radius_Walk_Default * giantScale; // Enemies shouldn't be launched if they're in this radius

			float LAUNCH_UP_THRESHOLD = GetActorRagdollThreshold(giant);
			float STAGGER_THRESHOLD = Action_Stagger_MinSizeDiff;
			
			power *= CharState_GetLaunchPowerModifier(giant);
			float CalamityPower = GetCalamityPowerLevelScaled(giant, 5.0f);
			float CalamityPower_Radius = GetCalamityPowerLevelScaled(giant, 1.8f);

			const bool isFoot = source == LaunchSource::Foot;

			if (TinyCalamityActive(giant)) {
				STAGGER_THRESHOLD = 0.8f / CalamityPower;
				LAUNCH_UP_THRESHOLD /= CalamityPower;
				radius *= 1.5f * CalamityPower_Radius;
			}

			radius *= GetHighHeelsBonusDamage(giant, true);

			float maxFootDistance = BASE_CHECK_DISTANCE * radius * giantScale;

			float HH = HighHeelManager::GetHHOffset(giant).Length();

			if (!Coords.empty()) {
				if (DebugDraw::CanDraw(giant, DebugDraw::DrawTarget::kAnyGTS)) {
					for (NiPoint3 footPoints : Coords) {
						footPoints.z -= HH;
						DebugDraw::DrawSphere(glm::vec3(footPoints.x, footPoints.y, footPoints.z), maxFootDistance, 600, {0.0f, 0.0f, 1.0f, 1.0f});
					}
				}

				PushObjectsUpwards(giant, Coords, maxFootDistance, power, isFoot);
				const bool Calamity = TinyCalamityActive(giant);
				for (auto otherActor: find_actors()) {
					if (otherActor != giant) {
						if (DisallowSizeDamage(giant, otherActor)) {
							continue;
						}
						float tinyScale = get_visual_scale(otherActor);
						if (giantScale / tinyScale > STAGGER_THRESHOLD) {
							NiPoint3 actorLocation = otherActor->GetPosition();
							for (auto point: Coords) {
								if (isFoot) {
									point.z -= HH;
								}
								float distance = (point - actorLocation).Length();
								
								const bool canStagger = (giantScale / tinyScale > STAGGER_THRESHOLD);
								const bool canRagdoll = (giantScale / tinyScale > LAUNCH_UP_THRESHOLD);
								
								if (distance <= maxFootDistance && distance > min_distance) {
									if (AllowStagger(otherActor)) {
										const bool canCalamityRagdoll = CalamityPower > 1.5f && (AnimationVars::General::IsGTSBusy(giant) || AnimationVars::Other::IsJumping(giant));
										if ((!Calamity || canCalamityRagdoll) && canRagdoll) { // Never ragdoll in weak Calamity
											float force = GetForceFromDistance(distance, maxFootDistance);
											ApplyLaunchToActor(giant, otherActor, force, power);
										} else if (canStagger || Calamity) {
											StaggerOrRagdoll(giant, otherActor); // Stagger instead of launching, ragdolls are buggy at small sizes
										} 
									}
								}
							}
						}
					}
				}
			}
		}
	}
}
