#include "UI/Controls/Icons/DynIcon_Duration_TinyProtection.hpp"
#include "Managers/Animation/Utils/CooldownManager.hpp"

#include "Config/Config.hpp"

#include "UI/GTSMenu.hpp"
#include "UI/Controls/Text.hpp"
#include "UI/Core/ImColorUtils.hpp"
#include "UI/Core/ImFontManager.hpp"
#include "UI/Core/ImUtil.hpp"
#include "UI/Windows/Widgets/StatusBarWindow.hpp"
#include "Constants.hpp"

namespace ImGuiEx {

	DynIconTinyProtection::DynIconTinyProtection(uint32_t a_size) : IDynIcon(ImageList::DurationIcon_ProtectTinies, a_size) {
		m_transform = std::make_unique<GTS::ImGraphics::ImageTransform>();
		m_transform->transformDirection = GTS::ImGraphics::Direction::BottomToTop;
		m_transform->recolorEnabled = true;
		m_transform->gradientFadeEnabled = true;
	}

	// a_percent:     stamina fraction 0..1, drives the fill and the color
	// a_secondsLeft: estimated seconds until stamina runs out, drives visibility and the text
	bool DynIconTinyProtection::Draw(float a_percent, float a_secondsLeft, bool a_alwaysShow) const {

		if (a_secondsLeft <= 0.0001f && !a_alwaysShow) return false;

		a_percent = std::clamp(a_percent, 0.0f, 1.0f);

		float rel_scale = dynamic_cast<GTS::StatusBarWindow*>(GTS::GTSMenu::WindowManager->wStatusBar)->GetExtraSettings<WindowSettingsStatusBar_t>().fRelativeFontScale;
		GTS::ImFontManager::Push(GTS::ImFontManager::kIconText, (static_cast<float>(m_size) / static_cast<float>(m_referenceSize)) * rel_scale);
		{
			const float overflow = 0.5f;
			m_transform->targetColor = ImUtil::Colors::fRGBToImVec4(GTS::Config::UI.f3IconOverflowColor);
			m_transform->gradientStartPercent = std::min(a_percent, overflow) / overflow;
			m_transform->gradientTargetAlpha = 0.0f; //Target alpha at max fade

			const std::string txt = (a_secondsLeft > 900.0f) ? "∞" : fmt::format("{:.1f}s", std::max(a_secondsLeft, 0.0f));
			GTS::ImGraphics::RenderTransformed(m_name, *m_transform.get(), { static_cast<float>(m_size), static_cast<float>(m_size) });
			auto pos = ImUtil::GetCenteredTextPos(ImGui::GetItemRectMin(), ImGui::GetItemRectSize(), txt.c_str());

			ImGuiEx::TextShadowExNoDummy(pos, txt.c_str());
		}
		GTS::ImFontManager::Pop();

		return true;
	}
}