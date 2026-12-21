// SPDX-License-Identifier: GPL-3.0-only
#include "writing.h"

#include <cmath>
#include <iterator>

namespace re2a::writing {
namespace {
// Written down from the textures of the rooms, places from their meshes. In English in every language of the game: it is painted so.
const Line kLines[] = {
    {true, "rpd", {-32.1f, 1.59f, -13.05f}, -6, 4.0f, 0.7f, "Whiteboard: Locker Room, below it CAP in a circle"},
    {true, "rpd", {-18.03f, 0.79f, -1.75f}, -71, 2.5f, 1.7f, "Name plate, left desk of three: Neil Carlsen"},
    {true, "rpd", {-17.26f, 1.29f, -2.43f}, -27, 2.5f, 0.4f, "Name plate, middle desk of three: Elliot Edward"},
    {true, "rpd", {-15.45f, 1.29f, -2.24f}, 59, 2.5f, 0.4f, "Name plate, right desk of three: David Ford"},
    {true, "rpd", {-15.8f, 1.3f, -3.0f}, -149, 2.5f, 0.7f, "Name plate, left desk of three: Marvin Branagh"},
    {true, "rpd", {-17.44f, 1.3f, -2.72f}, 174, 2.5f, 0.8f, "Name plate, middle desk of three: Rita Phillips"},
    {true, "rpd", {-19.43f, 0.05f, -4.51f}, 143, 2.0f, 0.4f, "Name plate on the floor: George Scott"},
    {true, "rpd", {-14.18f, 0.79f, -2.31f}, 111, 2.5f, 0.9f, "Name plate: Leon S. Kennedy"},
    {true, "rpd", {18.09f, 1.18f, -33.86f}, 0, 4.0f, 0.4f, "Whiteboard: Someone lose a key? An arrow points to a circle"},
    {true, "rpd", {-3.72f, -4.28f, 7.06f}, 126, 4.0f, 0.4f, "Police car, number plate 7439"},
    {true, "rpd", {0.0f, 1.6f, -10.9f}, 0, 3.0f, 0.5f, "Plaque on the statue: In loving memory of those who served with the valor of lions, the nobility of unicorns, and whose ultimate sacrifice is as pure as the maidens of old"},
    {true, "rpd", {-29.75f, 0.87f, -19.7f}, kUp, 2.5f, 0.7f, "Two drawings on the table. Plan of the police station, the Safety Deposit Room and the office hatched in red. Sketch, title Barricade: a box circled in red, C4, put"},
    {true, "rpd", {-26.35f, 1.5f, -19.8f}, -90, 4.0f, 0.4f, "Whiteboard with a plan of the first floor. Barrier, in blue: between Operations Room and Safety Deposit Room, between Records Room and West Office, beside the Press Room. The east side is covered with blood"},
    {false, "rpd", {-1.24f, 2.4f, 1.25f}, 0, 10.0f, 0.4f, "Police Desk"},
    {false, "rpd", {-10.5f, 1.97f, 1.46f}, 0, 8.0f, 0.7f, "Information"},
    {false, "rpd", {-22.12f, 1.76f, 5.48f}, 0, 8.0f, 0.4f, "Reception Room, arrow right. Operations Room, arrow left and up"},
    {false, "rpd", {-34.64f, 1.78f, 0.71f}, -90, 8.0f, 0.4f, "Confiscated Items Storage"},
    {false, "rpd", {-21.74f, 1.57f, -6.52f}, 180, 6.0f, 0.4f, "West Office"},
    {false, "rpd", {-21.12f, 1.63f, -11.2f}, 0, 8.0f, 0.4f, "Safety Deposit Room"},
    {false, "rpd", {-23.55f, 2.06f, -17.06f}, -90, 8.0f, 0.4f, "Safety Deposit Room, arrow right and up. West Room, arrow right"},
    {false, "rpd", {-16.04f, 2.88f, -9.06f}, -90, 10.0f, 1.1f, "Stairs, arrow left"},
    {false, "rpd", {-13.53f, 1.92f, -13.65f}, 180, 6.0f, 0.8f, "Darkroom, arrow right"},
    {false, "rpd", {-15.55f, 1.92f, -13.21f}, 90, 6.0f, 0.8f, "Darkroom, arrow right"},
    {false, "rpd", {11.67f, 2.55f, 8.22f}, -90, 8.0f, 0.4f, "Press Room, arrow ahead. East Office, arrow left"},
    {false, "rpd", {27.7f, 2.54f, -4.85f}, -90, 10.0f, 1.1f, "Stairs, arrow left"},
    {false, "rpd", {28.69f, 1.91f, -11.69f}, -90, 6.0f, 0.4f, "Men"},
    {false, "rpd", {28.69f, 1.91f, -10.67f}, -90, 6.0f, 0.4f, "Women"},
    {false, "rpd", {-18.36f, 7.34f, -20.41f}, 90, 8.0f, 0.5f, "2F"},
    {false, "rpd", {-23.25f, 6.94f, -21.24f}, 0, 6.0f, 0.4f, "Men's Locker Room"},
    {false, "rpd", {-35.3f, 6.78f, -19.48f}, 0, 6.0f, 0.4f, "Women's Locker Room"},
    {false, "rpd", {-30.67f, 6.88f, 5.35f}, 0, 6.0f, 0.4f, "Linen Room"},
    {false, "rpd", {18.88f, 7.29f, 0.18f}, 180, 6.0f, 0.4f, "Waiting Room"},
    {false, "rpd", {18.88f, 7.29f, 0.19f}, 0, 6.0f, 0.4f, "Waiting Room"},
    {false, "rpd", {20.69f, 7.49f, -5.82f}, 180, 6.0f, 0.4f, "Art Room"},
    {false, "rpd", {20.69f, 7.49f, -5.79f}, 0, 6.0f, 0.4f, "Art Room"},
    {false, "rpd", {24.71f, 6.79f, -19.62f}, 90, 6.0f, 0.4f, "Chief's Office"},
    {false, "rpd", {5.96f, -2.59f, -5.91f}, 90, 8.0f, 0.4f, "Exit"},
    {false, "rpd", {-14.17f, -1.86f, -12.11f}, 0, 12.0f, 0.4f, "Exit, arrow ahead"},
    {false, "rpd", {-10.9f, -3.6f, -11.38f}, 0, 4.0f, 0.4f, "Machine with a slot: Insert card"},
    {false, "rpd", {-19.59f, 1.38f, -25.2f}, 0, 3.0f, 0.4f, "Weapons Locker, slot for a card"},
    {false, "gasstation2", {-20.71f, 1.57f, -7.72f}, 151, 5.0f, 0.4f, "Staff only, private"},
    {false, "gasstation2", {-18.64f, 1.57f, 4.78f}, 90, 5.0f, 0.4f, "Staff only, private"},
    {false, "rpd", {-17.12f, -1.86f, -12.11f}, 0, 12.0f, 0.4f, "No entry"},
    {true, "wastewater", {-33.45f, -47.45f, -20.78f}, -102, 2.5f, 0.5f, "Chalk on the side of the safe: arrow left, 2; arrow right, 12; arrow left, 8"},
    {true, "orphanasylum", {54.52f, 6.32f, -201.31f}, -90, 4.0f, 0.4f, "Child's drawing: a turtle, and the words: Don't run!!"},
    {true, "crocodiliaarea", {23.04f, -23.62f, 51.39f}, 0, 8.0f, 0.6f, "Sign on the pipe: Warning, flammable gas"},
    {true, "crocodiliaarea", {24.4f, -23.0f, -43.0f}, 180, 20.0f, 3.0f, "Heap of debris on one side of the way"},
    {true, "crocodiliaarea", {22.0f, -23.0f, -9.0f}, 180, 20.0f, 3.0f, "Heap of debris on one side of the way"},
    {false, "wastewater", {-46.0f, -50.0f, -20.6f}, 0, 6.0f, 0.4f, "Sign on the shutter: Waste disposal"},
    {false, "wastewater", {-47.9f, -50.0f, -20.8f}, 180, 6.0f, 0.4f, "Sign on the shutter: Waste disposal"},
    {false, "laboratory", {-17.82f, 2.95f, -51.87f}, 90, 10.0f, 1.1f, "Cutlery, arrow left. Toilets, arrow right"},
    {false, "laboratory", {-29.5f, 2.8f, -53.9f}, 90, 8.0f, 0.5f, "Menu board: Umbrella Cafeteria"},
    {false, "orphanapproach", {26.8f, 2.3f, -71.0f}, 0, 8.0f, 1.1f, "Banner: Ballistics Ammunition"},
    {false, "orphanapproach", {26.8f, 2.3f, -71.0f}, 180, 8.0f, 1.1f, "Banner: Ballistics Ammunition"},
};
}  // namespace

const Line* lines(int& count) { count = static_cast<int>(std::size(kLines)); return kLines; }

bool same_place(const std::string& area, const char* line) {
    const std::string in = line;
    return area == in || (in == "rpd" && area == "rpd_b1");  // one building, cut in two
}

bool readable(const Line& line, const nav::Spot& eye, const nav::Spot& ahead) {
    const nav::Spot to{line.at.x - eye.x, line.at.y - eye.y, line.at.z - eye.z};
    const float away = std::hypot(to.x, to.y, to.z), flat = std::hypot(to.x, to.z), look = std::hypot(ahead.x, ahead.y, ahead.z);
    if (away < 0.3f || flat > line.metres || look < 0.01f) return false;
    if (line.facing != kUp) {
        const float a = line.facing * 3.14159265f / 180;
        if (-(to.x * std::sin(a) + to.z * std::cos(a)) < 0.4f * flat) return false;  // within 66 degrees of straight on
    }
    return (to.x * ahead.x + to.y * ahead.y + to.z * ahead.z) / (away * look) > 0.9f;  // 25 degrees off the middle
}
}  // namespace re2a::writing
