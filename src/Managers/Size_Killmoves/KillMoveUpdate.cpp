#include "Managers/Size_Killmoves/KillmoveUpdate.hpp"
#include "Managers/Size_Killmoves/KillMoveHelper.hpp"
#include "Managers/Cameras/CamUtil.hpp"

using namespace REL;
using namespace GTS;

namespace GTS {

	std::string KillmoveUpdate::DebugName() {
		return "::KillmoveUpdate";
	}

	void KillmoveUpdate::PostPhysicsUpdate() {
		if (State::InGame()) {
			if (auto pc = PlayerCamera::GetSingleton()) {
				RecordKillMoveCameraPositions();
				UpdateAllKillMoves(); // Manages kill move camera position and rotation
			}
		}
	}
}
