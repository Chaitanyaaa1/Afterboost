#pragma once
#include "math3d.h"
#include <array>

enum class Region { Coast, Pacific, Canyon, Fjord, Atlas };
inline constexpr int REGION_COUNT = 5;

struct RegionInfo {
    const char *name, *location, *description;
    V3 accent, ground, horizon, opposite, zenith, sun, sunlight;
    float fog, wetness, rain, night;
};

inline constexpr RegionInfo REGIONS[] = {
    {"Sunwater Coast", "FLORIDA GULF COAST", "Oceanfront boulevards and Art Deco blocks",
     {0.22f,0.85f,0.76f}, {0.74f,0.75f,0.65f}, {0.74f,0.32f,0.16f}, {0.24f,0.36f,0.60f},
     {0.047f,0.16f,0.41f}, {0.63f,0.35f,-0.69f}, {2.58f,1.76f,1.19f}, 0.00108f,0.11f,0.0f,0.10f},
    {"Kurohama", "JAPANESE PACIFIC COAST", "Rain-soaked avenues beneath a glass skyline",
     {0.36f,0.65f,1.00f}, {0.45f,0.51f,0.61f}, {0.10f,0.085f,0.18f}, {0.045f,0.105f,0.19f},
     {0.010f,0.023f,0.063f}, {-0.50f,0.46f,0.74f}, {0.74f,0.94f,1.43f}, 0.0019f,1.0f,0.78f,1.0f},
    {"Cinder Basin", "AMERICAN SOUTHWEST", "Long straights between red sandstone mesas",
     {1.00f,0.52f,0.31f}, {0.82f,0.59f,0.43f}, {0.86f,0.36f,0.19f}, {0.42f,0.39f,0.49f},
     {0.10f,0.22f,0.38f}, {-0.49f,0.46f,-0.74f}, {2.63f,1.77f,1.28f}, 0.00105f,0.0f,0.0f,0.05f},
    {"Northglass Fjord", "NORDIC COAST", "Pine forests, timber villages and glacial peaks",
     {0.53f,0.81f,1.0f}, {0.58f,0.67f,0.64f}, {0.31f,0.45f,0.65f}, {0.26f,0.32f,0.55f},
     {0.062f,0.16f,0.32f}, {-0.70f,0.49f,0.51f}, {1.47f,1.79f,2.17f}, 0.00112f,0.46f,0.22f,0.30f},
    {"Atlas Crossing", "NORTH AFRICA", "Sandstone courtyards at the foot of the dunes",
     {0.98f,0.72f,0.34f}, {0.86f,0.70f,0.48f}, {0.86f,0.56f,0.27f}, {0.52f,0.52f,0.58f},
     {0.085f,0.23f,0.44f}, {0.39f,0.62f,-0.68f}, {2.74f,2.13f,1.54f}, 0.00095f,0.0f,0.0f,0.04f},
};

inline const RegionInfo& regionInfo(Region region) { return REGIONS[(int)region]; }

struct Route { const V2* points; int count; float scale; };
template<size_t N> constexpr Route route(const V2 (&p)[N], float scale = 1) { return {p, (int)N, scale}; }

inline constexpr V2 ORIGINAL_ROUTE[] = {
    {-120,-165}, {0,-168}, {130,-162}, {200,-122}, {207,-42}, {152,0}, {82,12}, {62,62},
    {112,108}, {190,128}, {198,192}, {132,224}, {25,202}, {-38,142}, {-100,150}, {-170,205},
    {-232,165}, {-224,82}, {-155,40}, {-152,-22}, {-222,-72}, {-214,-140}
};

inline Route regionalRoute(Region region) {
    static constexpr V2 coast[] = {
        {-335,-375}, {-70,-375}, {215,-364}, {415,-300}, {522,-159}, {487,-20}, {348,54}, {310,170},
        {443,243}, {420,369}, {250,443}, {66,412}, {-31,274}, {-180,260}, {-300,369}, {-487,356},
        {-560,229}, {-524,81}, {-431,4}, {-446,-111}, {-566,-217}, {-514,-329}
    };
    static constexpr V2 pacific[] = {
        {-385,-390}, {-116,-391}, {119,-389}, {301,-330}, {391,-190}, {530,-140}, {579,8}, {542,139},
        {370,170}, {305,302}, {222,436}, {1,433}, {-153,336}, {-123,181}, {-194,103}, {-313,166},
        {-365,350}, {-503,355}, {-580,232}, {-563,70}, {-651,-65}, {-616,-243}, {-538,-357}
    };
    static constexpr V2 canyon[] = {
        {-306,-449}, {12,-448}, {329,-424}, {563,-345}, {638,-210}, {567,-93}, {399,-76}, {348,28},
        {443,142}, {612,193}, {641,339}, {516,445}, {260,493}, {80,417}, {15,270}, {-120,223},
        {-231,270}, {-254,427}, {-406,485}, {-547,386}, {-518,235}, {-406,148}, {-453,32},
        {-611,-44}, {-649,-181}, {-566,-339}
    };
    static constexpr V2 fjord[] = {
        {-466,-505}, {-275,-505}, {-100,-457}, {60,-335}, {261,-300}, {435,-213}, {542,-42}, {568,185},
        {492,343}, {550,488}, {445,634}, {268,632}, {158,531}, {189,397}, {126,291}, {8,317},
        {-119,470}, {-284,479}, {-464,392}, {-556,270}, {-551,132}, {-426,27}, {-468,-107}, {-580,-227},
        {-594,-403}
    };
    static constexpr V2 atlas[] = {
        {-409,-398}, {-118,-398}, {101,-393}, {186,-301}, {351,-329}, {538,-374}, {664,-258}, {651,-49},
        {548,113}, {586,279}, {479,431}, {273,493}, {112,500}, {17,376}, {-144,373}, {-287,491},
        {-516,481}, {-666,351}, {-672,164}, {-548,80}, {-431,117}, {-352,66}, {-367,-49}, {-499,-120},
        {-625,-184}, {-601,-322}
    };
    const Route courses[] = {route(coast), route(pacific), route(canyon), route(fjord), route(atlas)};
    return courses[(int)region];
}
