/*
 * Copyright (c) 2026 Mahadi Bin Iqbal
 * islammdmahadi943@gmail.com
 * MIT License
 */

#pragma once

#include <vector>

#include "ani/ui/notify.h"
#include "ani/ui/toggle.h"
#include "ani/ui/wheel.h"
#include "ani/ui/knob.h"
#include "ani/ui/spinner.h"
#include "ani/ui/search.h"
#include "ani/ui/filebrowser.h"
#include "ani/ui/datepicker.h"
#include "ani/ui/datepicker_emarti.h"
#include "ani/ui/datetime.h"
#include "ani/ui/volume.h"

namespace ani::ui {

struct UiModule {
    const char *name;
    const char *header;
};

inline const std::vector<UiModule> &uiModules() {
    static const std::vector<UiModule> modules = {
        {"notify", "ani/ui/notify.h"},
        {"toggle", "ani/ui/toggle.h"},
        {"wheel", "ani/ui/wheel.h"},
        {"knob", "ani/ui/knob.h"},
        {"spinner", "ani/ui/spinner.h"},
        {"search", "ani/ui/search.h"},
        {"filebrowser", "ani/ui/filebrowser.h"},
        {"datepicker", "ani/ui/datepicker.h"},
        {"datepicker_emarti", "ani/ui/datepicker_emarti.h"},
        {"datetime", "ani/ui/datetime.h"},
        {"volume", "ani/ui/volume.h"},
    };
    return modules;
}

inline const std::vector<UiModule> &libs() {
    return uiModules();
}

}
