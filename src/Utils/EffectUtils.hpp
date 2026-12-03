#pragma once

namespace GTS {
	void SpawnCustomParticleImpl(Actor* a_actor, ParticleType a_type, const NiPoint3& a_pos, float a_scaleMult);

	void SpawnHearts(Actor* giant, Actor* tiny, float Z, float scale, bool hugs, NiPoint3 CustomPos = {});
	void SpawnCustomParticle(Actor* a_actor, ParticleType a_type, NiPoint3 a_point, std::string_view a_node, float a_scaleMult);
	
	void SpawnCustomParticleAtPoint(Actor* a_actor, ParticleType a_type, const NiPoint3& a_point, float a_scaleMult);
	void SpawnCustomParticleAtNode(Actor* a_actor, ParticleType a_type, std::string_view a_nodeName, float a_scaleMult, const NiPoint3& a_offset = {});
	void SpawnCustomParticleAtNode(Actor* a_actor, ParticleType a_type, NiAVObject* a_node, float a_scaleMult, const NiPoint3& a_offset = {});
	void DoDustExplosion(Actor* giant, float modifier, FootEvent kind, std::string_view node);
	void SpawnParticle(Actor* actor, float lifetime, const char* modelName, const NiMatrix3& rotation, const NiPoint3& position, float scale, std::uint32_t flags, NiAVObject* target);
	void SpawnDustParticle(Actor* giant, Actor* tiny, std::string_view node, float size);
	void ShrinkOutburstExplosion(Actor* giant, bool WasHit);
}