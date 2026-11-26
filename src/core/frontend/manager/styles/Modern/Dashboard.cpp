#include "core/frontend/manager/UIManager.hpp"
#include "game/frontend/Menu.hpp"
#include "game/frontend/submenus/Settings/GUISettings.hpp"

#include <algorithm>
#include <array>
#include <cctype>
#include <memory>
#include <string_view>

namespace YimMenu
{
	namespace
	{
		constexpr float kHeaderHeight = 62.0f;
		constexpr float kNavigationItemHeight = 42.0f;

		std::array<char, 64> g_SectionFilter{};

		bool ContainsIgnoreCase(std::string_view text, std::string_view query)
		{
			if (query.empty())
				return true;

			return std::search(text.begin(), text.end(), query.begin(), query.end(), [](char left, char right) {
				return std::tolower(static_cast<unsigned char>(left)) == std::tolower(static_cast<unsigned char>(right));
			}) != text.end();
		}

		bool DrawNavigationItem(const std::shared_ptr<Submenu>& submenu, int index, bool selected)
		{
			auto& style = ImGui::GetStyle();
			ImVec4 selectedBackground = style.Colors[ImGuiCol_ButtonActive];
			selectedBackground.w = 0.24f;

			ImGui::PushID(index);
			ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(10.0f, 7.0f));
			ImGui::PushStyleColor(ImGuiCol_Header, selectedBackground);
			ImGui::PushStyleColor(ImGuiCol_HeaderHovered, style.Colors[ImGuiCol_HeaderHovered]);
			ImGui::PushStyleColor(ImGuiCol_HeaderActive, style.Colors[ImGuiCol_ButtonActive]);

			const bool clicked = ImGui::Selectable("##navigation-item", selected, 0, ImVec2(0.0f, kNavigationItemHeight));
			const ImVec2 itemMin = ImGui::GetItemRectMin();
			const ImVec2 itemMax = ImGui::GetItemRectMax();
			const ImU32 labelColor = ImGui::GetColorU32(selected ? ImGuiCol_Text : ImGuiCol_TextDisabled);
			const ImU32 iconColor = ImGui::GetColorU32(selected ? ImGuiCol_ButtonActive : ImGuiCol_TextDisabled);
			auto* drawList = ImGui::GetWindowDrawList();

			if (selected)
				drawList->AddRectFilled(ImVec2(itemMin.x, itemMin.y + 8.0f), ImVec2(itemMin.x + 3.0f, itemMax.y - 8.0f), ImGui::GetColorU32(ImGuiCol_ButtonActive), 2.0f);

			const float textHeight = ImGui::GetTextLineHeight();
			const float textY = itemMin.y + (itemMax.y - itemMin.y - textHeight) * 0.5f;
			float labelX = itemMin.x + 14.0f;

			if (!submenu->m_Icon.empty())
			{
				if (auto* iconFont = Menu::Font::g_AwesomeFont)
				{
					constexpr float iconSize = 18.0f;
					const char* iconBegin = submenu->m_Icon.c_str();
					const char* iconEnd = iconBegin + submenu->m_Icon.size();
					const ImVec2 measured = iconFont->CalcTextSizeA(iconSize, 64.0f, 0.0f, iconBegin, iconEnd);
					const ImVec2 iconPos(itemMin.x + 15.0f, itemMin.y + (itemMax.y - itemMin.y - measured.y) * 0.5f);
					drawList->AddText(iconFont, iconSize, iconPos, iconColor, iconBegin, iconEnd);
				}
				labelX = itemMin.x + 46.0f;
			}

			drawList->AddText(ImVec2(labelX, textY), labelColor, submenu->m_Name.c_str());

			ImGui::PopStyleColor(3);
			ImGui::PopStyleVar();
			ImGui::PopID();
			return clicked;
		}

		void DrawDashboardHeader(const ImVec2& size, const ImVec4& accent)
		{
			const ImVec2 headerMin = ImGui::GetCursorScreenPos();
			ImGui::InvisibleButton("##dashboard-drag-area", size);
			const ImVec2 headerMax = headerMin + size;

			if (ImGui::IsItemActive() && ImGui::IsMouseDragging(ImGuiMouseButton_Left))
				ImGui::SetWindowPos(ImGui::GetWindowPos() + ImGui::GetIO().MouseDelta);

			auto* drawList = ImGui::GetWindowDrawList();
			const ImU32 headerColor = ImGui::GetColorU32(ImGuiCol_TitleBgActive);
			const ImU32 accentColor = ImGui::GetColorU32(accent);
			drawList->AddRectFilled(headerMin, headerMax, headerColor);
			drawList->AddRectFilled(headerMin, ImVec2(headerMin.x + 4.0f, headerMax.y), accentColor, 2.0f);
			drawList->AddLine(ImVec2(headerMin.x, headerMax.y), headerMax, ImGui::GetColorU32(ImGuiCol_Border));

			if (auto* font = ImGui::GetFont())
			{
				constexpr float brandSize = 21.0f;
				constexpr float hintSize = 13.0f;
				constexpr const char* brand = "YimMenuV2";
				constexpr const char* hint = "INSERT TO CLOSE";
				const ImVec2 brandSizePx = font->CalcTextSizeA(brandSize, 400.0f, 0.0f, brand);
				const ImVec2 hintSizePx = font->CalcTextSizeA(hintSize, 400.0f, 0.0f, hint);
				const float brandY = headerMin.y + (size.y - brandSizePx.y) * 0.5f;
				drawList->AddText(font, brandSize, ImVec2(headerMin.x + 22.0f, brandY), ImGui::GetColorU32(ImGuiCol_Text), brand);
				drawList->AddText(font, hintSize, ImVec2(headerMax.x - hintSizePx.x - 20.0f, headerMin.y + (size.y - hintSizePx.y) * 0.5f), ImGui::GetColorU32(ImGuiCol_TextDisabled), hint);
			}
		}
	}

	void RenderDashboardTheme()
	{
		SyncColorCommandsToStyle();

		auto& io = ImGui::GetIO();
		auto& style = ImGui::GetStyle();
		const auto& submenus = UIManager::GetSubmenus();
		auto activeSubmenu = UIManager::GetActiveSubmenu();

		const float maxWidth = std::max(360.0f, io.DisplaySize.x - 32.0f);
		const float minWidth = std::min(680.0f, maxWidth);
		const float windowWidth = std::clamp(io.DisplaySize.x * 0.78f, minWidth, maxWidth);
		const float maxHeight = std::max(300.0f, io.DisplaySize.y - 32.0f);
		const float minHeight = std::min(440.0f, maxHeight);
		const float windowHeight = std::clamp(io.DisplaySize.y * 0.76f, minHeight, maxHeight);
		const ImVec2 windowSize(windowWidth, windowHeight);
		const ImVec2 windowPos((io.DisplaySize.x - windowWidth) * 0.5f, (io.DisplaySize.y - windowHeight) * 0.5f);

		ImGui::SetNextWindowSize(windowSize, ImGuiCond_FirstUseEver);
		ImGui::SetNextWindowPos(windowPos, ImGuiCond_FirstUseEver);
		ImGui::SetNextWindowSizeConstraints(ImVec2(minWidth, minHeight), ImVec2(maxWidth, maxHeight));

		ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0.0f, 0.0f));
		const bool visible = ImGui::Begin("##ModernDashboard", nullptr, ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoCollapse);
		ImGui::PopStyleVar();

		if (visible)
		{
			ImVec4 accent = style.Colors[ImGuiCol_ButtonActive];
			DrawDashboardHeader(ImVec2(ImGui::GetContentRegionAvail().x, kHeaderHeight), accent);

			const float preferredSidebarWidth = std::clamp(windowWidth * 0.22f, 180.0f, 250.0f);
			const float sidebarWidth = std::min(preferredSidebarWidth, std::max(140.0f, windowWidth * 0.35f));
			ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(12.0f, 14.0f));
			const bool sidebarVisible = ImGui::BeginChild("##dashboard-sidebar", ImVec2(sidebarWidth, 0.0f), true, ImGuiWindowFlags_NoScrollbar);
			ImGui::PopStyleVar();

			if (sidebarVisible)
			{
				ImGui::TextDisabled("SECTIONS");
				ImGui::Spacing();
				ImGui::PushItemWidth(-1.0f);
				ImGui::InputTextWithHint("##section-filter", "Find a section...", g_SectionFilter.data(), g_SectionFilter.size());
				ImGui::PopItemWidth();
				ImGui::Spacing();
				ImGui::Separator();
				ImGui::Spacing();

				const std::string_view query(g_SectionFilter.data());
				for (std::size_t i = 0; i < submenus.size(); ++i)
				{
					const auto& submenu = submenus[i];
					if (!submenu || !ContainsIgnoreCase(submenu->m_Name, query))
						continue;

					if (DrawNavigationItem(submenu, static_cast<int>(i), submenu == activeSubmenu))
					{
						UIManager::SetActiveSubmenu(submenu);
						UIManager::SetShowContentWindow(true);
						activeSubmenu = submenu;
					}
				}
			}
			ImGui::EndChild();

			ImGui::SameLine(0.0f, 8.0f);
			ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(18.0f, 14.0f));
			const bool workspaceVisible = ImGui::BeginChild("##dashboard-workspace", ImVec2(0.0f, 0.0f), true);
			ImGui::PopStyleVar();

			if (workspaceVisible)
			{
				if (activeSubmenu)
				{
					ImGui::TextDisabled("WORKSPACE  /  %s", activeSubmenu->m_Name.c_str());
					ImGui::Spacing();
					ImGui::TextUnformatted(activeSubmenu->m_Name.c_str());
					if (auto activeCategory = activeSubmenu->GetActiveCategory())
					{
						ImGui::SameLine();
						ImGui::TextDisabled("/ %s", activeCategory->m_Name.c_str());
					}
					ImGui::Separator();
					ImGui::Spacing();

					ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0.0f, 0.0f));
					const bool categoriesVisible = ImGui::BeginChild("##dashboard-categories", ImVec2(0.0f, 52.0f), false, ImGuiWindowFlags_HorizontalScrollbar);
					ImGui::PopStyleVar();
					if (categoriesVisible)
						activeSubmenu->DrawCategorySelectors();
					ImGui::EndChild();

					ImGui::Spacing();
					ImGui::Separator();
					ImGui::Spacing();

					ImFont* optionsFont = UIManager::GetOptionsFont();
					if (optionsFont)
						ImGui::PushFont(optionsFont);
					activeSubmenu->Draw();
					if (optionsFont)
						ImGui::PopFont();
				}
				else
				{
					ImGui::TextDisabled("No sections are available.");
				}
			}
			ImGui::EndChild();
		}

		ImGui::End();
	}
}
