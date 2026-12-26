#pragma once
#include "regions.h"

enum class GarageTab { Circuits, Car, Driver };
enum class BodyKit { Touring, Aero, Speedster, Rally, Classic };
enum class Hair { Crop, Bob, Fade, Curls, Bun, Shaved, Sweep, Buzz, Afro, Ponytail };
enum class Headwear { Natural, Shades, Cap, Jet, FullFace };

struct Roadster {
    const char *name, *type;
    float width, length, height, nose, haunch;
    V3 paint, accent;
    BodyKit kit;
};
inline constexpr Roadster ROADSTERS[] = {
    {"Vesper RS",      "MODERN GRAND TOURER", 1.00f,1.00f,1.00f, 0.00f, 0.00f, {0.14f,0.29f,0.54f}, {0.12f,0.78f,1.0f}, BodyKit::Touring},
    {"Coyote 7R",      "FRONT-ENGINE MUSCLE", 1.07f,1.09f,1.05f, 0.12f, 0.13f, {0.67f,0.18f,0.095f},{1.0f,0.37f,0.18f}, BodyKit::Aero},
    {"Aster 110",      "LIGHTWEIGHT SPEEDSTER",0.88f,0.91f,0.96f,-0.11f,-0.08f, {0.82f,0.67f,0.31f}, {1.0f,0.70f,0.18f}, BodyKit::Speedster},
    {"Tempest GT",     "WIDE-BODY TRACK CAR",1.08f,1.00f,0.94f,-0.13f, 0.20f, {0.15f,0.56f,0.49f}, {0.12f,0.96f,0.50f}, BodyKit::Aero},
    {"Mariner 64",     "HERITAGE ROADSTER",  0.95f,1.13f,1.07f, 0.05f,-0.03f, {0.75f,0.72f,0.61f}, {1.0f,0.82f,0.42f}, BodyKit::Classic},
    {"Kestrel S",      "COMPACT CLUB RACER", 0.93f,0.88f,1.01f, 0.04f, 0.08f, {0.46f,0.14f,0.58f}, {0.71f,0.28f,1.0f}, BodyKit::Touring},
    {"Stratos X",      "LOW-SLUNG SUPERCAR", 1.11f,1.05f,0.91f,-0.20f, 0.15f, {0.62f,0.17f,0.24f}, {1.0f,0.14f,0.46f}, BodyKit::Speedster},
    {"Ridgeline R",    "ALL-TERRAIN SPECIAL",1.01f,0.96f,1.12f, 0.09f, 0.04f, {0.28f,0.36f,0.16f}, {0.65f,0.87f,0.19f}, BodyKit::Rally},
    {"Sovereign V12",  "FLAGSHIP CABRIOLET", 1.04f,1.16f,1.04f, 0.14f,-0.03f, {0.13f,0.16f,0.23f}, {0.66f,0.75f,1.0f}, BodyKit::Touring},
    {"Ion Spyder",     "PURPOSE-BUILT PROTOTYPE",1.10f,0.96f,0.93f,-0.18f,0.25f,{0.79f,0.81f,0.90f}, {0.32f,0.43f,1.0f}, BodyKit::Aero},
};

struct Pilot {
    const char *name, *type;
    V3 skin, hair, suit;
    float build, face, height;
    Hair cut;
};
inline constexpr Pilot PILOTS[] = {
    {"Maya Vale",   "COASTAL SPRINT SPECIALIST",{0.61f,0.32f,0.20f},{0.056f,0.025f,0.018f},{0.09f,0.38f,0.42f},0.91f,0.93f,1.00f,Hair::Ponytail},
    {"Riku Sato",   "CITY CIRCUIT REGULAR",    {0.66f,0.39f,0.24f},{0.035f,0.026f,0.024f},{0.68f,0.15f,0.11f},1.03f,1.00f,1.01f,Hair::Sweep},
    {"Nia Okafor",  "ENDURANCE DRIVER",       {0.33f,0.15f,0.078f},{0.044f,0.024f,0.018f},{0.71f,0.48f,0.15f},0.96f,0.96f,1.06f,Hair::Afro},
    {"Luca Moretti","VINTAGE ROADSTER EXPERT", {0.68f,0.38f,0.24f},{0.115f,0.058f,0.028f},{0.43f,0.13f,0.24f},1.06f,1.05f,1.08f,Hair::Crop},
    {"Ingrid Sol",  "FJORD RALLY DRIVER",      {0.86f,0.60f,0.46f},{0.63f,0.40f,0.14f},{0.20f,0.38f,0.66f},0.93f,0.89f,1.02f,Hair::Bob},
    {"Omar Haddad", "DESERT NAVIGATOR",        {0.50f,0.26f,0.14f},{0.060f,0.039f,0.028f},{0.25f,0.38f,0.13f},1.11f,1.10f,1.11f,Hair::Buzz},
    {"Eden Brooks", "TRACK TEST DRIVER",      {0.77f,0.50f,0.34f},{0.52f,0.19f,0.066f},{0.60f,0.31f,0.14f},0.99f,0.94f,0.98f,Hair::Curls},
    {"Jae Min",     "QUALIFYING SPECIALIST",   {0.79f,0.55f,0.37f},{0.079f,0.045f,0.038f},{0.31f,0.24f,0.50f},0.90f,0.92f,0.96f,Hair::Bun},
    {"Andre Costa", "TOURING CAR CHAMPION",    {0.43f,0.22f,0.125f},{0.054f,0.028f,0.019f},{0.55f,0.58f,0.61f},1.12f,1.06f,1.11f,Hair::Fade},
    {"Sam Carter",  "MOUNTAIN STAGE VETERAN",  {0.73f,0.44f,0.28f},{0.32f,0.27f,0.23f},{0.19f,0.28f,0.33f},1.08f,1.11f,1.04f,Hair::Shaved},
};

struct Swatch { const char* name; V3 color; };
inline constexpr Swatch PAINTS[] = {
    {"Factory finish", {}}, {"Glacier silver",{0.73f,0.76f,0.81f}}, {"Rosso red",{0.77f,0.079f,0.10f}},
    {"Midnight blue",{0.095f,0.17f,0.41f}}, {"Pearl white",{0.90f,0.89f,0.83f}}, {"British green",{0.08f,0.33f,0.21f}},
    {"Burnt copper",{0.72f,0.33f,0.16f}}, {"Ultraviolet",{0.41f,0.16f,0.62f}}, {"Sunset gold",{0.90f,0.62f,0.16f}},
    {"Graphite black",{0.105f,0.12f,0.15f}}, {"Miami teal",{0.11f,0.68f,0.61f}},
};
inline constexpr Swatch SUITS[] = {
    {"Driver original", {}}, {"Ivory",{0.83f,0.80f,0.68f}}, {"Cobalt",{0.16f,0.31f,0.71f}},
    {"Papaya",{0.80f,0.30f,0.095f}}, {"Fern",{0.19f,0.51f,0.26f}}, {"Charcoal",{0.16f,0.19f,0.21f}},
    {"Crimson",{0.71f,0.14f,0.17f}}, {"Violet",{0.43f,0.22f,0.65f}}, {"Cadet blue",{0.18f,0.56f,0.67f}},
    {"Honey",{0.82f,0.64f,0.19f}}, {"Sand",{0.66f,0.50f,0.32f}},
};

struct WheelStyle { const char* name; int spokes; float twist, width; bool split; V3 color; };
inline constexpr WheelStyle WHEELS[] = {
    {"Forged five",    5, 0.12f, 0.25f, true, {0.64f,0.68f,0.72f}},
    {"Silver mesh",   12, 0.21f, 0.15f, true, {0.75f,0.78f,0.80f}},
    {"Bronze star",    6, 0.04f, 0.39f, false,{0.59f,0.43f,0.25f}},
    {"Graphite six",   6,-0.15f, 0.33f, false,{0.22f,0.24f,0.27f}},
    {"Machined ten",  10,-0.16f, 0.32f, false,{0.84f,0.85f,0.85f}},
    {"White rally",    8, 0.00f, 0.49f, false,{0.78f,0.79f,0.72f}},
    {"Turbine",       13, 0.33f, 0.44f, false,{0.49f,0.57f,0.68f}},
    {"Classic four",   4, 0.03f, 0.46f, false,{0.73f,0.71f,0.64f}},
    {"Dark split",     8, 0.09f, 0.21f, true, {0.28f,0.29f,0.33f}},
    {"Champagne Y",    5,-0.10f, 0.30f, true, {0.78f,0.64f,0.43f}},
};
struct HeadStyle { const char* name; Headwear type; V3 shell, trim; };
inline constexpr HeadStyle HEADGEAR[] = {
    {"Natural", Headwear::Natural,{},{}},
    {"Smoke sunglasses",Headwear::Shades,{0.044f,0.051f,0.061f},{0.26f,0.29f,0.31f}},
    {"Gold aviators",Headwear::Shades,{0.23f,0.12f,0.077f},{0.72f,0.47f,0.19f}},
    {"Pit cap",Headwear::Cap,{0.12f,0.24f,0.47f},{0.56f,0.80f,0.90f}},
    {"Canvas cap",Headwear::Cap,{0.73f,0.65f,0.50f},{0.30f,0.18f,0.12f}},
    {"Pearl jet helmet",Headwear::Jet,{0.90f,0.87f,0.79f},{0.22f,0.24f,0.28f}},
    {"Midnight jet helmet",Headwear::Jet,{0.11f,0.19f,0.34f},{0.38f,0.63f,0.82f}},
    {"Scarlet jet helmet",Headwear::Jet,{0.74f,0.12f,0.092f},{0.94f,0.75f,0.37f}},
    {"Carbon full-face",Headwear::FullFace,{0.10f,0.11f,0.13f},{0.13f,0.32f,0.42f}},
    {"Ice full-face",Headwear::FullFace,{0.76f,0.88f,0.94f},{0.24f,0.48f,0.69f}},
};
template<class T, size_t N> constexpr int optionCount(const T (&)[N]) { return (int)N; }

struct CarLook { int model = 0, paint = 0, wheels = 0, roof = 0; };
struct DriverLook { int pilot = 0, suit = 0, head = 0; };
struct GarageSetup {
    CarLook car;
    DriverLook driver;

    int& field(GarageTab tab, int row) {
        if (tab == GarageTab::Car) {
            switch (row) { case 0: return car.model; case 1: return car.paint; case 2: return car.wheels; default: return car.roof; }
        }
        return row == 0 ? driver.pilot : row == 1 ? driver.suit : driver.head;
    }
    static int count(GarageTab tab, int row) {
        constexpr int vehicle[] = {optionCount(ROADSTERS), optionCount(PAINTS), optionCount(WHEELS), 2};
        constexpr int drivers[] = {optionCount(PILOTS), optionCount(SUITS), optionCount(HEADGEAR)};
        return tab == GarageTab::Car ? vehicle[row] : drivers[row];
    }
    void cycle(GarageTab tab, int row, int direction) {
        int& v = field(tab, row);
        int n = count(tab, row);
        v = (v + direction + n) % n;
    }
};

struct UiRect {
    float x, y, w, h;
    bool contains(float px, float py) const { return px >= x && py >= y && px < x + w && py < y + h; }
};

struct GarageLayout {
    static constexpr float width = 980, height = 644;
    GarageTab tab;
    float u, x, y;
    GarageLayout(GarageTab tab, int w, int h)
        : tab(tab), u(std::min(w / (width + 44), h / (height + 30))),
          x((w - width * u) * 0.5f), y((h - height * u) * 0.5f) {}

    int rows() const { return tab == GarageTab::Circuits ? REGION_COUNT : tab == GarageTab::Car ? 4 : 3; }
    int gearboxIndex() const { return rows(); }
    int difficultyIndex() const { return rows() + 1; }
    int launchIndex() const { return rows() + 2; }
    int controls() const { return launchIndex() + 1; }
    UiRect at(float a, float b, float w, float h) const { return {x + a*u, y + b*u, w*u, h*u}; }
    UiRect tabButton(int i) const { return at(i*122.0f, 99, 118, 38); }
    UiRect field(int i) const { return at(15, 218 + i*(tab == GarageTab::Circuits ? 55.0f : 63.0f), 304, tab == GarageTab::Circuits ? 49 : 56); }
    UiRect gearbox() const { return at(0, 528, 334, 61); }
    UiRect difficulty() const { return at(349, 528, 387, 61); }
    UiRect difficultyButton(int i) const { return at(357 + i*125.0f, 550, 121, 31); }
    UiRect launch() const { return at(751, 528, 229, 61); }
    UiRect preview() const { return at(349, 146, 631, 367); }
};
