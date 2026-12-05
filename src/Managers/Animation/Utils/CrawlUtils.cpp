#include "Managers/Animation/Utils/CrawlUtils.hpp"

#include "Config/Config.hpp"

#include "Managers/Damage/CollisionDamage.hpp"
#include "Managers/Damage/LaunchActor.hpp"
#include "Managers/Damage/LaunchPower.hpp"
#include "Managers/Audio/Footstep.hpp"
#include "Managers/Rumble.hpp"

#include "Systems/Rays/Raycast.hpp"
#include "Utils/MovementForce.hpp"
#include "Utils/Actions/VoreUtils.hpp"


using namespace GTS;

namespace {

	void SpawnCrawlParticle(Actor* actor, float scale, NiPoint3 position) {
		SpawnParticle(actor, 4.60f, "GTS/Effects/Footstep.nif", NiMatrix3(), position, scale * 1.8f, 7, nullptr);
	}

	std::string_view GetImpactNode(CrawlEvent kind) {
		if (kind == CrawlEvent::RightKnee) {
			return "NPC R Calf [RClf]";
		} else if (kind == CrawlEvent::LeftKnee) {
			return "NPC L Calf [LClf]";
		} else if (kind == CrawlEvent::RightHand) {
			return "NPC R Finger20 [RF20]";
		} else if (kind == CrawlEvent::LeftHand) {
			return "NPC L Finger20 [LF20]";
		} else {
			return "NPC L Finger20 [LF20]";
		}
	}
}

namespace GTS {

	void DoCrawlingSounds(Actor* actor, float scale, NiAVObject* node, FootEvent foot_kind) { // Call crawling sounds
		if (actor) {
			GTS_PROFILE_SCOPE("CrawlUtils: DoCrawlingSounds");
			auto player = PlayerCharacter::GetSingleton();
			if (TinyCalamityActive(actor)) {
				scale *= 1.85f * GetCalamityPowerLevelScaled(actor, 2.25f);
			}
			const bool LegacySounds = Config::Audio.bUseOldSounds; // Determine if we should play old pre 2.00 update sounds
			if (scale > 1.2f && !actor->AsActorState()->IsSwimming()) {
				float movement = FootStepManager::Volume_Multiply_Function(actor, foot_kind);
				scale *= 0.75f;

				if (node && Config::Audio.bFootstepSounds) {
					FootStepManager::PlayHighHeelSounds_Walk(movement, node, foot_kind, scale, false); // We have only HH sounds for now
				}
			}
		}
	}
	void DoCrawlingFunctions(Actor* actor, float scale, float multiplier, float damage, CrawlEvent kind, std::string_view tag, float launch_dist, float damage_dist, float crushmult, DamageSource Cause) { // Call everything
		std::string_view name = GetImpactNode(kind);

		auto node = find_node(actor, name);
		if (!node) {
			return; // Make sure to return if node doesn't exist, no CTD in that case
		}

		float smt = 1.0f;
		float minimal_scale = 1.5f;

		LaunchActor::LaunchAtCustomNode(actor, launch_dist, multiplier, LaunchSource::Normal, {node->world.translate}); // Launch actors
		// Order matters here since we don't want to make it even stronger during SMT, so that's why SMT check is after this function
		
		if (TinyCalamityActive(actor)) {
			smt = 2.0f; // Stronger Camera Shake
			multiplier *= 1.8f;
			minimal_scale = 1.0f;
			scale += 0.75f;
			damage *= 2.0f;
		}

		//std::string rumbleName = std::format("{}{}", tag, actor->formID);
		std::string rumbleName = std::format("CrawlRumble_{}", actor->formID);
		Rumbling::Once(rumbleName, actor, Rumble_Crawl_KneeHand_Impact * multiplier * smt, 0.02f, name, 0.0f); // Do Rumble

		DoDamageAtPoint(actor, damage_dist, damage, node, 20, 0.05f, crushmult, Cause); // Do size-related damage
		DoCrawlingSounds(actor, scale, node, FootEvent::Left);                      // Do impact sounds

		if (scale >= minimal_scale && !actor->AsActorState()->IsSwimming()) {
			NiPoint3 node_location = node->world.translate;

			NiPoint3 ray_start = node_location + NiPoint3(0.0f, 0.0f, MeterToGameUnit(-0.05f*scale)); // Shift up a little
			NiPoint3 ray_direction(0.0f, 0.0f, -1.0f);
			bool success = false;
			float ray_length = MeterToGameUnit(std::max(1.05f*scale, 1.05f));
			NiPoint3 explosion_pos = CastRay(actor, ray_start, ray_direction, ray_length, success);

			if (!success) {
				explosion_pos = node_location;
				explosion_pos.z = actor->GetPosition().z;
			}
			if (actor->IsPlayerRef() && Config::Gameplay.bPlayerAnimEffects) {
				SpawnCrawlParticle(actor, scale * multiplier, explosion_pos);
			}
			if (!actor->IsPlayerRef() && Config::Gameplay.bNPCAnimEffects) {
				SpawnCrawlParticle(actor, scale * multiplier, explosion_pos);
			}
		}
	}

	void DoDamageAtPoint(Actor* giant, float radius, float damage, NiAVObject* node, float random, float bbmult, float crushmult, DamageSource Cause) { // Apply damage to specific bone
		GTS_PROFILE_SCOPE("CrawlUtils: DoDamageAtPoint");
		if (!node) {
			return;
		}
		if (!giant) {
			return;
		}
		
		const float toHavok = CollisionDamage::ToHavok();
		constexpr float BASE_CHECK_DISTANCE = 220.0f;
		float giantScale = get_visual_scale(giant);

		float SCALE_RATIO = 1.25f;
		if (TinyCalamityActive(giant)) {
			SCALE_RATIO = 0.9f;
			giantScale *= 1.3f;
		}

		NiPoint3 NodePosition = node->world.translate;

		float maxDistance = radius * giantScale;
		
		// Make a list of points to check
		auto* world = giant->GetParentCell() ? giant->GetParentCell()->GetbhkWorld() : nullptr;
		if (!world) return;
		std::vector points = {NiPoint3(0.0f, 0.0f, 0.0f)};
		std::vector<NiPoint3> Points = {};

		for (NiPoint3 _: points) {
			Points.push_back(NodePosition);
		}

		float maxCheckDistance = BASE_CHECK_DISTANCE * giantScale;
		float maxCheckDistanceSq = maxCheckDistance * maxCheckDistance;
		
		const float sphereRadiusHk = maxDistance * toHavok;
		const float sphereRadiusSq = sphereRadiusHk * sphereRadiusHk;

		const bool Condition = DebugDraw::CanDraw(giant, DebugDraw::DrawTarget::kAnyGTS);
		CollisionDamage::DebugCollision(world, giant, Points, maxDistance, toHavok, Condition);
		
		NiPoint3 giantLocation = giant->GetPosition();

		for (auto otherActor: find_actors()) {
			if (otherActor == giant) {
				continue;
			}
			bool HitDetected = CollisionDamage::HasCollided(giant, otherActor, world, Points, giantLocation, giantScale, SCALE_RATIO, maxDistance, maxCheckDistanceSq, sphereRadiusSq, toHavok);
			if (HitDetected) {
				Utils_PushCheck(giant, otherActor, Get_Bone_Movement_Speed(giant, Cause)); 

				if (AnimationVars::ButtCrush::IsButtCrushing(giant) && !IsBeingEaten(otherActor) && get_scale_difference(giant, otherActor, SizeType::VisualScale, false, true) > 1.2f) {
					PushActorAway(giant, otherActor, 1.0f);
				}
				CollisionDamage::DoSizeDamage(giant, otherActor, damage, bbmult, crushmult, static_cast<int>(random), Cause, true);
			}
		}
	}

	

	void ApplyAllCrawlingDamage(Actor* giant, int random, float bonedamage) { // Applies damage to all 4 crawl bones at once
		auto LC = find_node(giant, "NPC L Calf [LClf]");
		auto RC = find_node(giant, "NPC R Calf [RClf]");
		auto LH = find_node(giant, "NPC L Finger20 [LF20]");
		auto RH = find_node(giant, "NPC R Finger20 [RF20]");
		if (!LC) {
			return;
		}
		if (!RC) {
			return;
		}
		if (!LH) {
			return;
		}
		if (!RH) {
			return;
		} // CTD protection


		DoDamageAtPoint(giant, Radius_Crawl_KneeIdle, Damage_Crawl_Idle, LC, static_cast<float>(random), bonedamage, 2.5f, DamageSource::KneeIdleL);         // Call Left Calf
		DoDamageAtPoint(giant, Radius_Crawl_KneeIdle, Damage_Crawl_Idle, RC, static_cast<float>(random), bonedamage, 2.5f, DamageSource::KneeIdleR);        // Call Right Calf

		if (!AnimationVars::Grab::HasGrabbedTiny(giant)) { // Only do if we don't have someone in our left hand
			DoDamageAtPoint(giant, Radius_Crawl_HandIdle, Damage_Crawl_Idle, LH, static_cast<float>(random), bonedamage, 2.5f, DamageSource::HandIdleL); // Call Left Hand
		}

		DoDamageAtPoint(giant, Radius_Crawl_HandIdle, Damage_Crawl_Idle, RH, static_cast<float>(random), bonedamage, 2.5f, DamageSource::HandIdleR);    // Call Right Hand
	}
}