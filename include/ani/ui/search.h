/*
 * Copyright (c) 2026 Mahadi Bin Iqbal
 * islammdmahadi943@gmail.com
 * MIT License
 */

#pragma once

#include <new>
#include <string>
#include <vector>

#include <nlohmann/json.hpp>

#include "imgui.h"
#include "imsearch.h"

namespace ani::ui {

using ImSearch::AddSynonym;
using ImSearch::BeginSearch;
using ImSearch::EndSearch;
using ImSearch::GetUserQuery;
using ImSearch::PopSearchable;
using ImSearch::PushCutoffStrength;
using ImSearch::PushScorer;
using ImSearch::PushSearchable;
using ImSearch::SetRelevancyBonus;
using ImSearch::SetUserQuery;
using ImSearch::Submit;
using ImSearch::SearchableItem;
using ImSearch::PopScorer;
using ImSearch::PopCutoffStrength;

inline bool searchBar(const char *name, const std::vector<std::string> &items,
                      int *selectedIndex = nullptr,
                      std::string *selectedValue = nullptr) {
    const char *label = (name && name[0]) ? name : "Search";
    bool clicked = false;
    ImGui::PushID(label);
    if (BeginSearch()) {
        ImSearch::SearchBar(label);
        for (size_t i = 0; i < items.size(); ++i) {
            const std::string &item = items[i];
            ImSearch::SearchableItem(item.c_str(), [&, i](const char *) {
                if (ImGui::Selectable(item.c_str())) {
                    clicked = true;
                    if (selectedIndex) {
                        *selectedIndex = static_cast<int>(i);
                    }
                    if (selectedValue) {
                        *selectedValue = item;
                    }
                }
            });
        }
        EndSearch();
    }
    ImGui::PopID();
    return clicked;
}

inline bool searchBar(const char *name, const nlohmann::json &data,
                      std::string *selectedKey = nullptr,
                      std::string *selectedValue = nullptr) {
    const char *label = (name && name[0]) ? name : "Search";
    if (data.is_array()) {
        std::vector<std::string> items;
        items.reserve(data.size());
        for (const auto &entry : data) {
            items.push_back(entry.is_string() ? entry.get<std::string>() : entry.dump());
        }
        int index = -1;
        std::string value;
        bool clicked = searchBar(label, items, &index, &value);
        if (clicked) {
            if (selectedKey) {
                *selectedKey = std::to_string(index);
            }
            if (selectedValue) {
                *selectedValue = value;
            }
        }
        return clicked;
    }
    if (!data.is_object()) {
        std::vector<std::string> items;
        if (!data.is_null()) {
            items.push_back(data.is_string() ? data.get<std::string>() : data.dump());
        }
        int index = -1;
        std::string value;
        bool clicked = searchBar(label, items, &index, &value);
        if (clicked) {
            if (selectedKey) {
                *selectedKey = "0";
            }
            if (selectedValue) {
                *selectedValue = value;
            }
        }
        return clicked;
    }

    bool clicked = false;
    ImGui::PushID(label);
    if (BeginSearch()) {
        ImSearch::SearchBar(label);
        for (auto it = data.begin(); it != data.end(); ++it) {
            const std::string key = it.key();
            const std::string value = it.value().is_string()
                                          ? it.value().get<std::string>()
                                          : it.value().dump();
            const std::string display = key + ": " + value;
            ImSearch::SearchableItem(key.c_str(), [&, key, value, display](const char *) {
                if (ImGui::Selectable(display.c_str())) {
                    clicked = true;
                    if (selectedKey) {
                        *selectedKey = key;
                    }
                    if (selectedValue) {
                        *selectedValue = value;
                    }
                }
            });
        }
        EndSearch();
    }
    ImGui::PopID();
    return clicked;
}

}
