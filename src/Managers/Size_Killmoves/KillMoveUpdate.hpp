#pragma once

// Module that handles AttributeValues

namespace GTS {

	class KillmoveUpdate : public EventListener, public CInitSingleton <KillmoveUpdate> {

		public:
		virtual std::string DebugName() override;
		virtual void PostPhysicsUpdate() override;
	};
}
