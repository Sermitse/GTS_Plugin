#pragma once

namespace GTS {
	class LaunchActor {
		public:
		static void ApplyLaunchToActor(Actor* giant, Actor* tiny, float force, float launch_power);
		static void ApplyLaunch_At(Actor* giant, float radius, float power, FootEvent kind);
		static void LaunchAtNode(Actor* giant, float radius, float power, std::string_view node, LaunchSource source = LaunchSource::Normal);
		static void LaunchAtNode(Actor* giant, float radius, float power, NiAVObject* node, LaunchSource source = LaunchSource::Normal);
		static void LaunchAtCustomNode(Actor* giant, float radius, float power, LaunchSource source, const std::vector<NiPoint3> Coords);
	};
}
