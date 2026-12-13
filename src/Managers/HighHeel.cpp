#include "Managers/HighHeel.hpp"
#include "Managers/Animation/AnimationManager.hpp"



#include "Config/Config.hpp"

using namespace GTS;

struct SDTAAlteration {
	std::string name;
	std::vector<float> pos;
};

// SDTA can vanish from the loaded model shortly after equip, so remember the last good value
struct CachedHH {
	RE::FormID shoe = 0;
	NiPoint3 offset{};
};

static std::unordered_map<RE::FormID, CachedHH> cache; // key: actor

namespace {
	bool DisableHighHeels(Actor* actor) {
		bool disable = (
			AnimationManager::HHDisabled(actor) || !Config::General.bEnableHighHeels ||
			BehaviorGraph_DisableHH(actor) || AnimationVars::Crawl::IsCrawling(actor) ||
			AnimationVars::Prone::IsProne(actor)
		);
		return disable;
	}


	bool DisableOnFurniture(Actor* actor) {
		const auto ActorState = actor->AsActorState()->GetSitSleepState();
		bool DisableFurniture = Config::General.bHighheelsFurniture;
		bool Sleeping = false;
		bool Sitting = false;
		
		switch (ActorState) {
			case SIT_SLEEP_STATE::kIsSitting:
				Sitting = true;
			break;
			case SIT_SLEEP_STATE::kIsSleeping:
			case SIT_SLEEP_STATE::kWaitingForSleepAnim:
			case SIT_SLEEP_STATE::kWantToWake:
				Sleeping = true;
			break;
		}
		
		bool ShouldBeDisabled = (DisableFurniture && Sitting) || (Sleeping);
		return ShouldBeDisabled;
	}

}

namespace GTS {

	std::string HighHeelManager::DebugName() {
		return "::HighHeelManager";
	}

	void HighHeelManager::HavokUpdate() {
		GTS_PROFILE_SCOPE("HHMgr: HavokUpdate");
		auto actors = FindSomeActors("HHHavokUpdate", 1);
		for (auto actor: actors) {
			ApplyHH(actor, false);
		}
	}

	void HighHeelManager::ActorEquip(Actor* actor) {
		ActorHandle actorHandle = actor->CreateRefHandle();
		std::string taskname = std::format("ActorEquip_{}", actor->formID);

		TaskManager::RunOnce(taskname, [=](auto& update){
			if (!actorHandle) {
				return;
			}

			auto get_actor = actorHandle.get().get();
			this->ApplyHH(get_actor, true);
		});
	}
	void HighHeelManager::ActorLoaded(Actor* actor) {
		ActorHandle actorHandle = actor->CreateRefHandle();
		std::string taskname = std::format("ActorLoaded_{}", actor->formID);

		TaskManager::RunOnce(taskname, [=](auto& update){
			if (!actorHandle) {
				return;
			}

			auto get_actor = actorHandle.get().get();
			this->ApplyHH(get_actor, true);
		});
	}

	void HighHeelManager::OnAddPerk(const AddPerkEvent& evt) {
		//log::info("Add Perk fired");
		if (evt.perk == Runtime::GetPerk(Runtime::PERK.GTSPerkHighHeels)) {
			for (auto actor: find_actors()) {
				if (actor) {
					this->data.try_emplace(actor);
					auto& hhData = this->data[actor];
					hhData.wasWearingHh = false;
				}
			}
		}
	}

	void HighHeelManager::ApplyHH(Actor* actor, bool force) {
		GTS_PROFILE_SCOPE("HHMgr: ApplyHH");
		if (actor) {

			if (!IsHumanoid(actor)) {
				return;
			}

			if (actor->Is3DLoaded()) {
				this->data.try_emplace(actor);
				auto& hhData = this->data[actor];
				float speedup = 1.0f;
				if (AnimationVars::Crawl::IsCrawling(actor) || AnimationVars::Prone::IsProne(actor) || BehaviorGraph_DisableHH(actor)) {
					speedup = 4.0f; // To shift down a lot faster
				}
				else if (!AnimationVars::General::IsGTSBusy(actor)) {
					speedup = 3.0f;
				}

				if (DisableHighHeels(actor) || DisableOnFurniture(actor)) {
					hhData.multiplier.target = 0.0f;
					hhData.multiplier.halflife = 1 / (AnimationManager::GetAnimSpeed(actor) * AnimationManager::GetHighHeelSpeed(actor) * speedup);
				} else {
					hhData.multiplier.target = 1.0f;
					hhData.multiplier.halflife = 1 / (AnimationManager::GetAnimSpeed(actor) * 1.0f * speedup);
					// Some GTS animations use smooth transitions between enabling/disabling HH and it looks ugly with halflife 0
					// Don't make halflife 0
				}

				if (!Config::General.bEnableHighHeels) {
					return;
				}

				GTS::HighHeelManager::UpdateHHOffset(actor);

				// With model scale do it in unscaled coords
				NiPoint3 new_hh = GTS::HighHeelManager::GetBaseHHOffset(actor) * hhData.multiplier.value;

				for (bool person: {false, true}) {
					auto npc_root_node = find_node(actor, "NPC", person);

					if (npc_root_node) {
						NiPoint3 current_value = npc_root_node->local.translate;
						NiPoint3 delta = current_value - new_hh;

						if (delta.Length() > 1e-5 || force) {
							npc_root_node->local.translate = new_hh;
							update_node(npc_root_node);
						}
						bool wasWearingHh = hhData.wasWearingHh;
						bool isWearingHH = fabs(new_hh.Length()) > 1e-4;
						if (isWearingHH != wasWearingHh) {
							// Just changed hh
							HighheelEquip hhEvent = HighheelEquip {
								.actor = actor,
								.equipping = isWearingHH,
								.hhLength = new_hh.Length(),
								.hhOffset = new_hh,
								.shoe = actor->GetWornArmor(BGSBipedObjectForm::BipedObjectSlot::kFeet),
							};
							EventDispatcher::DoHighheelEquip(hhEvent);
							hhData.wasWearingHh = isWearingHH;
						}
					}
				}
			}
		}
	}

	void HighHeelManager::UpdateHHOffset(Actor* actor) {
		GTS_PROFILE_SCOPE("HHMgr: UpdateHHOffset");
		auto models = GetModelsForSlot(actor, BGSBipedObjectForm::BipedObjectSlot::kFeet);
		NiPoint3 result{};

		for (auto model : models) {
			if (!model) continue;

			VisitExtraData<NiFloatExtraData>(model, "HH_OFFSET",
				[&result](NiAVObject&, NiFloatExtraData& data) {
					result.z = std::fabs(data.value);
					return false;
				}
			);

			VisitExtraData<NiStringExtraData>(model, "SDTA", [&result](NiAVObject&, NiStringExtraData& data) {
				std::string_view sv = data.value;

				// Quick reject
				if (sv.find("\"pos\"") == std::string_view::npos) {
					return true;
				}

				// Sanitize only if needed (check for malformed float pattern)
				std::string sanitized;
				bool needsSanitization = false;

				// Quick scan for double-dot pattern
				for (size_t i = 0; i + 2 < sv.size(); ++i) {
					if (sv[i] == '.' && std::isdigit(static_cast<unsigned char>(sv[i + 1]))) {
						size_t j = i + 1;
						while (j < sv.size() && std::isdigit(static_cast<unsigned char>(sv[j]))) ++j;
						if (j < sv.size() && sv[j] == '.') {
							needsSanitization = true;
							break;
						}
					}
				}

				std::string_view parseView = sv;
				if (needsSanitization) {
					sanitized.reserve(sv.size());
					sanitized = sv;

					// Sanitize malformed floats
					size_t i = 0;
					while (i < sanitized.size()) {
						if (std::isdigit(static_cast<unsigned char>(sanitized[i]))) {
							size_t numStart = i;
							while (i < sanitized.size() && std::isdigit(static_cast<unsigned char>(sanitized[i]))) ++i;

							if (i < sanitized.size() && sanitized[i] == '.') {
								++i; // First dot
								if (i < sanitized.size() && std::isdigit(static_cast<unsigned char>(sanitized[i]))) {
									while (i < sanitized.size() && std::isdigit(static_cast<unsigned char>(sanitized[i]))) ++i;

									// Second dot (malformed)
									if (i < sanitized.size() && sanitized[i] == '.') {
										size_t endPos = i;
										while (endPos < sanitized.size() &&
											(std::isdigit(static_cast<unsigned char>(sanitized[endPos])) || sanitized[endPos] == '.')) {
											++endPos;
										}
										sanitized.erase(i, endPos - i);
										continue;
									}
								}
							}
						}
						++i;
					}
					parseView = sanitized;
				}

				// Try glaze parsing
				std::vector<SDTAAlteration> alterations;
				auto ec = glz::read_json(alterations, parseView);

				if (!ec) {
					for (const auto& alt : alterations) {
						if (alt.name == "NPC" && alt.pos.size() >= 3) {
							result = NiPoint3(alt.pos[0], alt.pos[1], alt.pos[2]);
							return false;
						}
					}
					return true;
				}

				// Fallback manual parser for malformed JSON
				size_t posStart = parseView.find("\"pos\"");
				if (posStart == std::string_view::npos) {
					return true;
				}

				// Find opening bracket
				size_t bracketStart = parseView.find('[', posStart);
				if (bracketStart == std::string_view::npos) {
					return true;
				}

				// Find closing bracket
				size_t bracketEnd = parseView.find(']', bracketStart);
				if (bracketEnd == std::string_view::npos || bracketEnd <= bracketStart + 1) {
					return true;
				}

				// Extract array content safely
				std::string_view arrayContent = parseView.substr(bracketStart + 1, bracketEnd - bracketStart - 1);

				// Parse up to 3 floats, being defensive
				float vals[3] = { 0.0f, 0.0f, 0.0f };
				int parsed = 0;
				const char* ptr = arrayContent.data();
				const char* end = ptr + arrayContent.size();

				for (int i = 0; i < 3 && ptr < end; ++i) {
					// Skip whitespace and commas
					while (ptr < end && (*ptr == ',' || *ptr == ' ' || *ptr == '\t' || *ptr == '\n' || *ptr == '\r')) {
						++ptr;
					}
					if (ptr >= end) break;

					// Try to parse float
					char* endptr;
					errno = 0;
					float val = std::strtof(ptr, &endptr);

					// Validate parse was successful
					if (endptr == ptr || errno == ERANGE || !std::isfinite(val)) {
						break;
					}

					vals[i] = val;
					ptr = endptr;
					++parsed;
				}

				// Only accept if we got all 3 values
				if (parsed == 3) {
					result = NiPoint3(vals[0], vals[1], vals[2]);
					return false;
				}

				return true;
			});
		}

		if (auto wornShoe = actor->GetWornArmor(BGSBipedObjectForm::BipedObjectSlot::kFeet)) { 
			// Sometimes Equip gets called 2 times with Z = 10 and Z = 0, so we cache best result
			auto& cached = cache[actor->formID];

			if (result.Length() > 1e-4f) {
				cached = { wornShoe->GetFormID(), result };
			} else if (cached.shoe == wornShoe->GetFormID()) {
				result = cached.offset;
			}
		}

		auto npcNodeScale = get_npcparentnode_scale(actor);
		static auto& me = GetSingleton();
		me.data.try_emplace(actor);
		auto& hhData = me.data[actor];
		hhData.lastBaseHHOffset = result * npcNodeScale;
		hhData.InitialHeelHeight = result.z;

		///////////////////DEBUG
		// Sometimes Heels stop working for some reason, try to catch that
		std::string modelNames;
		for (auto model : models) {
			if (model) {
				modelNames += std::format("[{} {}] ", model->name.c_str(), static_cast<const void*>(model));
			}
		}

		auto shoe = actor->GetWornArmor(BGSBipedObjectForm::BipedObjectSlot::kFeet);
		std::string state = std::format("shoe={:08X}, models={}, z={}, npcScale={}, target={}",
			shoe ? shoe->GetFormID() : 0, modelNames, result.z, npcNodeScale, hhData.multiplier.target);

		static std::unordered_map<RE::FormID, std::string> lastState;
		if (lastState[actor->formID] != state) {
			lastState[actor->formID] = state;
			logger::info("HH {:08X}: {}, multiplier={}", actor->formID, state, hhData.multiplier.value);
		}
	}


	// Unscaled base .z offset of HH, takes Natural Scale into account
	NiPoint3 HighHeelManager::GetBaseHHOffset(Actor* actor) {  
		GTS_PROFILE_SCOPE("HHMgr: GetBaseHHOffset");
		auto& me = HighHeelManager::GetSingleton();
		me.data.try_emplace(actor);
		auto& hhData = me.data[actor];
		return hhData.lastBaseHHOffset;
	}

	NiPoint3 HighHeelManager::GetHHOffset(Actor* actor) { // Scaled .z offset of HH
		GTS_PROFILE_SCOPE("HHMgr: HHOffset");
		auto Scale = get_visual_scale(actor);
		return HighHeelManager::GetBaseHHOffset(actor) * Scale;
	}

	float HighHeelManager::GetInitialHeelHeight(Actor* actor) { // Get raw heel height, used in damage bonus for HH perk
		GTS_PROFILE_SCOPE("HH: GetInitHeight");
		auto& me = HighHeelManager::GetSingleton();
		me.data.try_emplace(actor);
		auto& hhData = me.data[actor];
		return hhData.InitialHeelHeight * 0.01f;
	}

	float HighHeelManager::GetHHMultiplier(Actor* actor) {
		auto& me = HighHeelManager::GetSingleton();
		me.data.try_emplace(actor);
		auto& hhData = me.data[actor];
		return hhData.multiplier.value;
	}

	bool HighHeelManager::IsWearingHH(Actor* actor) {
		return HighHeelManager::GetBaseHHOffset(actor).Length() > 1e-3;
	}
}