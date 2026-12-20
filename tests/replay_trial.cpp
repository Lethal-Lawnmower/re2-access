// SPDX-License-Identifier: GPL-3.0-only
// replay_trial GOALS MAP PLAYLOG [close]   What the guide says and how near its beacon is along a really walked way (private data).
#include <cstdio>
#include <fstream>
#include <iterator>
#include <set>
#include <sstream>

#include "nav/guide.h"
#include "nav/objective.h"
using namespace re2a::nav;
static std::vector<uint8_t> load(const char* path) { std::ifstream f(path, std::ios::binary); return {std::istreambuf_iterator<char>(f), {}}; }
int main(int argc, char** argv) {
    Story story;
    const auto text = load(argv[1]);
    auto read = WalkMap::read(load(argv[2]));
    if (!story.read_goals({text.begin(), text.end()}) || !read) return 1;
    const auto map = std::make_shared<const WalkMap>(std::move(*read));
    story.add_map(map);
    story.settle();
    const auto off = [](const Id&) { return false; };
    for (const Objective& o : story.objectives()) {
        const auto targets = Story::open_targets(o, '*', off, [](int) { return false; });
        if (targets.empty() || targets[0].area != map->name()) continue;
        std::ifstream log(argv[3]);
        uint32_t now = 0;
        int sounds = 0, lost = 0;
        Live live;
        float least = kNoWay;
        Guide guide([&](const std::string& s, bool) { std::printf("  %u at %.1f %.1f: %s\n", now, live.feet.x, live.feet.z, s.c_str()); }, [&](Noise n, const Spot& at) { ++sounds; if (n == Noise::Way && flat(at, live.feet) > 2.8f) ++lost; });
        guide.set_map(map);
        std::string line;
        bool begun = false;
        while (std::getline(log, line)) {
            std::istringstream in(line);
            std::string kind, word;
            float y, lx, ly, lz;
            if (!(in >> now >> kind) || kind != "S" || !(in >> live.feet.x >> live.feet.y >> live.feet.z)) continue;
            while (in >> word && word != "look") {}
            if (!(in >> lx >> ly >> lz)) continue;
            (void)y;
            live.yaw = std::atan2(lx, lz), live.free = true;
            if (!begun) { begun = true; const Step s = story.next({map->name()}, live.feet, targets, '*', {}, [](int) { return false; }, off); guide.start({"a", "Objective", s.at, argc > 4}, now); std::printf("step kind %d\n", s.kind); }
            guide.tick(live, now);
            least = std::min(least, guide.left());
        }
        std::printf("%d sounds, %d beyond 2.8 m, nearest to the goal %.1f m\n", sounds, lost, least);
    }
}
