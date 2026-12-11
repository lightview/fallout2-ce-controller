#ifndef FALLOUT_CONTROLLER_UI_H
#define FALLOUT_CONTROLLER_UI_H

#include "settings.h"

namespace fallout {

// Added interface text only. Game messages and fonts still come from game data.
inline bool controllerUiRussian()
{
    const auto& language = settings.system.controller_ui_language;
    return language == "russian" || (language != "english" && settings.system.language == "russian");
}

// Some legacy display APIs take char*, but never modify these labels.
inline char* controllerUiText(const char* english, const char* russian)
{
    return const_cast<char*>(controllerUiRussian() ? russian : english);
}

void controllerHelpShow();

} // namespace fallout
#endif
