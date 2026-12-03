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

	bool ObliterateCheck(Actor* giant, Actor* tiny, float sizeRatio, float damage) {
		if (sizeRatio >= Overkills_Obliteration_Diff_Requirement && GetAV(tiny, ActorValue::kHealth) < damage * 0.5f) {
			if (CrushManager::GetSingleton().CanCrush(giant, tiny)) {
				bool OnCooldown = IsActionOnCooldown(giant, CooldownSource::Emotion_Moan_Crush);
				if (!OnCooldown) {
					Task_FacialEmotionTask_Smile(giant, 1.25f, "ObliterateSmile", RandomFloat(0.0f, 0.7f));
					Sound_PlayLaughs(giant, 1.0f, 0.14f, EmotionTriggerSource::Overkill);
					ApplyActionCooldown(giant, CooldownSource::Emotion_Moan_Crush);
				}
				
				if (!IsMechanical(tiny)) {
					float scale = get_corrected_scale(tiny);
					PlayCrushSoundOnTiny(giant, tiny, false, scale);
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

	void LaunchAtThighs(Actor* giant, float radius, float power) {
		auto ThighL = find_node(giant, "NPC L Thigh [LThg]");
		auto ThighR = find_node(giant, "NPC R Thigh [RThg]");
		if (ThighL && ThighR) {
			LaunchActor::LaunchAtNode(giant, radius, power, ThighL);
			LaunchActor::LaunchAtNode(giant, radius, power, ThighR);
		}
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

	void LaunchWithDistance(Actor* giant, Actor* otherActor, float min_radius, float distance, float maxDistance, float power) {
		// Manually used with Hand Attacks. Goal of this function is to prevent launching if actor is inside the hand
		if (min_radius > 0.0f && distance < min_radius) {
			return;
		}
		if (AllowStagger(otherActor)) {
			float force = GetForceFromDistance(distance, maxDistance);
			LaunchActor::ApplyLaunchTo(giant, otherActor, force, power);
		}
	}
}


namespace GTS {

	void LaunchActor::ApplyLaunchTo(Actor* giant, Actor* tiny, float force, float launch_power) {
		GTS_PROFILE_SCOPE("LaunchActor: ApplyLaunchTo");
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
			if (GetCalamityPowerLevel(giant) > 1.5f) {
				BaseDamage *= GetCalamityPowerLevel(giant, 4.5f);
			}
			launch_power *= 0.5f;
			threshold = 0.92f / GetCalamityPowerLevelScaled(giant, 1.5f);
			force += 0.02f;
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
					LaunchAtFoot(giant, radius, power, false);
				break;
				case FootEvent::Right:
					LaunchAtFoot(giant, radius, power, true);
				break;
				case FootEvent::Butt: 
					LaunchAtThighs(giant, radius, power);
				break;
				case FootEvent::Breasts:
					LaunchAtCleavage(giant, radius, power);
				break;
			}
		}
	}


	void LaunchActor::LaunchAtNode(Actor* giant, float radius, float power, std::string_view node) {
		auto bone = find_node(giant, node);
		if (bone) {
			LaunchActor::LaunchAtCustomNode(giant, radius, 0.0f, power, bone);
		}
	}

	void LaunchActor::LaunchAtNode(Actor* giant, float radius, float power, NiAVObject* node) {
		LaunchActor::LaunchAtCustomNode(giant, radius, 0.0f, power, node);
	}

	void LaunchActor::LaunchAtCustomNode(Actor* giant, float radius, float min_radius, float power, NiAVObject* node) {
		GTS_PROFILE_SCOPE("LaunchActor: LaunchAtCustomNode");
		if (giant->IsPlayerRef() || IsTeammate(giant) || EffectsForEveryone(giant)) {
			if (!node) {
				return;
			}
			if (!giant) {
				return;
			}
			
			float giantScale = get_visual_scale(giant);

			float LAUNCH_UP_THRESHOLD = GetActorRagdollThreshold(giant);
			float STAGGER_THRESHOLD = Action_Stagger_MinSizeDiff;
			
			power *= CharState_GetLaunchPowerModifier(giant);
			float CalamityPower = GetCalamityPowerLevelScaled(giant, 5.0f);
			float CalamityPower_Radius = GetCalamityPowerLevelScaled(giant, 1.8f);

			if (TinyCalamityActive(giant)) {
				STAGGER_THRESHOLD = 0.8f / CalamityPower;
				LAUNCH_UP_THRESHOLD /= CalamityPower;
				radius *= 1.5f * CalamityPower_Radius;
			}

			NiPoint3 point = node->world.translate;

			float maxDistance = BASE_CHECK_DISTANCE * radius * giantScale;
			
			if (DebugDraw::CanDraw(giant, DebugDraw::DrawTarget::kAnyGTS)) {
				DebugDraw::DrawSphere(glm::vec3(point.x, point.y, point.z), maxDistance, 600, {0.0f, 0.0f, 1.0f, 1.0f});
			}
			
			std::vector<NiPoint3> LaunchObjectPoints = {point};

			NiPoint3 giantLocation = giant->GetPosition();

			bool IsFoot = (node->name == "NPC R Foot [Rft ]" || node->name == "NPC L Foot [Lft ]");

			PushObjectsUpwards(giant, LaunchObjectPoints, maxDistance, power, IsFoot);
			const bool Calamity = TinyCalamityActive(giant);

			for (auto otherActor: find_actors()) {
				if (otherActor != giant) {
					if (DisallowSizeDamage(giant, otherActor)) {
						continue;
					}
					float tinyScale = get_visual_scale(otherActor);
					if (giantScale / tinyScale > STAGGER_THRESHOLD) {
						NiPoint3 actorLocation = otherActor->GetPosition();
						float distance = (point - actorLocation).Length();

						const bool canStagger = (giantScale / tinyScale > STAGGER_THRESHOLD);
						const bool canRagdoll = (giantScale / tinyScale > LAUNCH_UP_THRESHOLD);

						if (distance <= maxDistance) {
							if (AllowStagger(otherActor)) {
								if (!(Calamity || CalamityPower > 1.5f) && canRagdoll) { // Never ragdoll in weak Calamity
									LaunchWithDistance(giant, otherActor, min_radius, distance, maxDistance, power);
									// min_radius prevents Launch from happening if Actor is inside specific radius of collider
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

	void LaunchActor::LaunchAtFoot(Actor* giant, float radius, float power, bool right_foot) {
		GTS_PROFILE_SCOPE("LaunchActor: LaunchAtFoot");
		if (!giant) {
			return;
		}
		float giantScale = get_visual_scale(giant);
		const float min_distance = Radius_Walk_Default * giantScale; // Enemies shouldn't be launched if they're in this radius

		float LAUNCH_UP_THRESHOLD = GetActorRagdollThreshold(giant);
		float STAGGER_THRESHOLD = Action_Stagger_MinSizeDiff;
		
		power *= CharState_GetLaunchPowerModifier(giant);
		float CalamityPower = GetCalamityPowerLevelScaled(giant, 5.0f);
		float CalamityPower_Radius = GetCalamityPowerLevelScaled(giant, 1.8f);

		if (TinyCalamityActive(giant)) {
			STAGGER_THRESHOLD = 0.8f / CalamityPower;
			LAUNCH_UP_THRESHOLD /= CalamityPower;
			radius *= 1.5f * CalamityPower_Radius;
		}

		radius *= GetHighHeelsBonusDamage(giant, true);

		float maxFootDistance = BASE_CHECK_DISTANCE * radius * giantScale;

		std::vector<NiPoint3> CoordsToCheck = GetFootCoordinates(giant, right_foot, false);
		float HH = HighHeelManager::GetHHOffset(giant).Length();

		if (!CoordsToCheck.empty()) {
			if (DebugDraw::CanDraw(giant, DebugDraw::DrawTarget::kAnyGTS)) {
				for (NiPoint3 footPoints : CoordsToCheck) {
					footPoints.z -= HH;
					DebugDraw::DrawSphere(glm::vec3(footPoints.x, footPoints.y, footPoints.z), maxFootDistance, 600, {0.0f, 0.0f, 1.0f, 1.0f});
				}
			}

			PushObjectsUpwards(giant, CoordsToCheck, maxFootDistance, power, true);
			const bool Calamity = TinyCalamityActive(giant);
			for (auto otherActor: find_actors()) {
				if (otherActor != giant) {
					if (DisallowSizeDamage(giant, otherActor)) {
						continue;
					}
					float tinyScale = get_visual_scale(otherActor);
					if (giantScale / tinyScale > STAGGER_THRESHOLD) {
						NiPoint3 actorLocation = otherActor->GetPosition();
						for (auto point: CoordsToCheck) {
							point.z -= HH;
							float distance = (point - actorLocation).Length();
							
							const bool canStagger = (giantScale / tinyScale > STAGGER_THRESHOLD);
							const bool canRagdoll = (giantScale / tinyScale > LAUNCH_UP_THRESHOLD);
							
							if (distance <= maxFootDistance && distance > min_distance) {
								if (AllowStagger(otherActor)) {
									if ((!Calamity || CalamityPower > 1.5f) && canRagdoll) { // Never ragdoll in weak Calamity
										float force = GetForceFromDistance(distance, maxFootDistance);
										ApplyLaunchTo(giant, otherActor, force, power);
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
