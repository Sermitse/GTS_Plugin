#pragma once
#include "UI/Controls/Icons/IDynIcon.hpp"


namespace ImGuiEx {

	class DynIconTinyProtection final : public IDynIcon {
	public:
		explicit DynIconTinyProtection(uint32_t a_size);
		bool Draw(float a_percent, float a_secondsLeft, bool a_alwaysShow) const;
	};
}
