// SPDX-License-Identifier: GPL-3.0-only
// The mod's own settings: kept in re2_access\settings.ini, changed in the game's options under "Accessibility".
#pragma once
#include <string>
namespace re2a::settings {
enum Which { ObjectiveBeacon, BeaconVolume, ArrivalVolume, ItemVolume, ThingVolume, EnemyVolume, EnemyOnFloor, HealthCalls,
             HapticVision, HapticStrength, AimFeel, AimTarget, StickySights, HeightHum, FallThud, RiseScrape, GameRumble, GyroAiming, GyroSpeed, Count };
constexpr int kFirstHaptic = HapticVision;  // from here on: the second page
enum Target { Chest, Head, Legs };          // of AimTarget
enum Feel { NoFeel, Textures, Heartbeat };  // of AimFeel
enum Hum { NoHum, PlainHum, Hum3D };        // of HeightHum
void open(const std::wstring& file);
int get(Which which);
void set(Which which, int value);  // saves at once; values outside the range are ignored
int sticky_strength();              // percent; only in the file, not in the options
int most(Which which);             // 1: on or off
}
