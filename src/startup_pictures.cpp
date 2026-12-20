// SPDX-License-Identifier: GPL-3.0-only
#include "startup_pictures.h"

#include <map>

namespace re2a {
std::string startup_picture(const std::string& path) {
    // Read off the pictures of wakeupslideall.pfb. The game chooses by region which are shown; the last three are for Japan and given in English.
    static const std::map<std::string, std::string> pictures{
        {"startflow_000_im", "Capcom"},
        {"startflow_100_im", "RE Engine"},
        {"startflow_200_im", "Simplygon Studios. Uses Simplygon, copyright 2017 Microsoft Corporation"},
        {"logo_nvdia", "NVIDIA GameWorks"},
        {"healthwarning", "Health Warning. Some individuals may experience dizziness, seizures, or fainting due to strongly flashing lights during gameplay. "
                          "If you experience any of these symptoms, immediately stop playing and consult a doctor. "
                          "If you have experienced these symptoms before, please consult a doctor before playing."},
        {"startflow_300_im", "May contain content inappropriate for children. Visit www.esrb.org for rating information"},
        {"startflow_400_im", "CERO rating mark"},
        {"startflow_011_im", "Contains violent and grotesque scenes. For ages 18 and over only"},
        {"startflow_020_im", "Notice. Distributing this game over the internet without permission, or knowingly downloading it from illegal sources, is forbidden by Japanese law"},
    };
    std::string name = path.substr(path.find_last_of("/\\") + 1);
    name = name.substr(0, name.find('.'));
    for (char& c : name) if (c >= 'A' && c <= 'Z') c += 32;
    const auto at = pictures.find(name);
    return at == pictures.end() ? std::string() : at->second;
}
}
