#pragma once
#include <SDL.h>
#include "game.h"
#include "garage.h"

enum Quality { Low, Medium, High };
struct Options {
    Quality quality = High;
    bool rain = true, reflections = true, glow = true, motionBlur = true, vsync = true;
    float brightness = 1.0f;
    int grade = 4, camera = 0;

    bool operator==(const Options& other) const {
        return quality == other.quality && rain == other.rain && reflections == other.reflections &&
               glow == other.glow && motionBlur == other.motionBlur && vsync == other.vsync && brightness == other.brightness &&
               grade == other.grade && camera == other.camera;
    }
};

inline const char* qualityName(Quality quality) {
    return quality == Low ? "LOW" : quality == Medium ? "MEDIUM" : "HIGH";
}

inline const char* difficultyName(Difficulty difficulty) {
    constexpr const char* names[] = {"Peaceful", "Moderate", "Challenging"};
    return names[(int)difficulty];
}

enum class Page { Race, Title, Pause, Graphics, Controls };

inline float gaugeAngle(float ratio) {
    return (225.0f - 270.0f * clampf(ratio, 0, 1)) * PI / 180.0f;
}

struct MenuLayout {
    static constexpr float qualityWidth = 225;
    float u, x, w, top, screenW, screenH;
    int rows, firstRow;
    bool slider;

    MenuLayout(Page page, int width, int height)
        : u(std::min(height / 720.0f, width / 540.0f)), w(480 * u),
          screenW((float)width), screenH((float)height),
          rows(page == Page::Pause ? 5 : page == Page::Graphics ? 8 : 1),
          firstRow(page == Page::Controls ? 363 : 33),
          slider(page == Page::Graphics) {
        x = (width - w) / 2;
        top = (height - 720 * u) / 2 + 130 * u;
    }
    float left() const { return x + 24 * u; }
    float right() const { return x + w - 24 * u; }
    float rowTop(int row) const { return top + (firstRow + row * 46) * u; }
    float rowHeight() const { return 40 * u; }
    float valueStart() const { return right() - 170 * u; }
    float qualityStart() const { return right() - qualityWidth * u; }
    float navHeight() const { return 64 * u; }
    float tabCenter(int tab) const { return screenW * 0.5f + (tab - 1) * 156 * u; }
    float footer() const { return screenH - 46 * u; }
    float closeX() const { return screenW - 108 * u; }
    int tabHit(float px, float py) const {
        if (py < 0 || py >= navHeight()) return -1;
        for (int i=0; i<3; i++) if (std::fabs(px - tabCenter(i)) < 68 * u) return i;
        return -1;
    }
    bool closeHit(float px,float py) const {
        return px >= closeX() && px < screenW - 12 * u &&
               py >= footer() + 8 * u && py < footer() + 38 * u;
    }
    int hit(float px, float py) const {
        if (px < left() || px >= right()) return -1;
        for (int row = 0; row < rows; row++)
            if (py >= rowTop(row) && py < rowTop(row) + rowHeight()) return row;
        return -1;
    }
};

struct RaceSession {
    static constexpr float step = 1.0f / 120.0f;
    Page page = Page::Title;
    GarageTab garageTab = GarageTab::Circuits;
    GarageSetup garage;
    float accumulator = 0, visualTime = 0;
    bool frameBoundary = true, resetView = true, braking = false;
    int selected = 0;
    bool draggingBrightness = false;

    bool active() const { return page == Page::Race; }
    void show(Page next) { page = next; selected = 0; draggingBrightness = false; }
    void enterRace(Race& race) {
        race.reset();
        race.started = true;
        show(Page::Race);
        accumulator = visualTime = 0;
        frameBoundary = resetView = true;
        braking = false;
    }
    void quitRace(Race& race) {
        race.reset();
        show(Page::Title);
        showGarage(GarageTab::Circuits, race);
        accumulator = visualTime = 0;
        frameBoundary = resetView = true;
        braking = false;
    }
    void escape() {
        if (page == Page::Title) return;
        show(active() ? Page::Pause : Page::Race);
        frameBoundary = true;
    }

    template<class AfterStep>
    bool advance(Race& race, const Controls& in, bool autopilot, float dt, AfterStep afterStep) {
        if (frameBoundary) { frameBoundary = false; return false; }
        if (!active()) return false;
        accumulator += dt;
        bool stepped = false;
        while (accumulator >= step) {
            race.step(in, autopilot, step);
            visualTime += step;
            braking = in.brake > 0;
            afterStep();
            accumulator -= step;
            stepped = true;
        }
        return stepped;
    }

    void activate(Race& race, Options& opt) {
        switch (page) {
        case Page::Title: break;
        case Page::Pause:
            if (selected == 0) escape();
            else if (selected == 1) enterRace(race);
            else if (selected == 2) show(Page::Graphics);
            else if (selected == 3) show(Page::Controls);
            else quitRace(race);
            break;
        case Page::Graphics:
            switch (selected) {
            case 0: opt.quality = Quality((opt.quality + 1) % 3); break;
            case 1: opt.rain = !opt.rain; break;
            case 2: opt.reflections = !opt.reflections; break;
            case 3: opt.glow = !opt.glow; break;
            case 4: opt.motionBlur = !opt.motionBlur; break;
            case 6: opt.vsync = !opt.vsync; break;
            case 7: show(Page::Pause); selected = 2; break;
            }
            break;
        case Page::Controls: show(Page::Pause); selected = 3; break;
        case Page::Race: break;
        }
    }

    void setBrightness(Options& opt, float x, const MenuLayout& layout) {
        float value = (x - layout.valueStart()) / (layout.right() - 12 * layout.u - layout.valueStart());
        opt.brightness = 0.6f + clampf(value, 0, 1);
    }

    void showGarage(GarageTab tab, const Race& race) {
        garageTab = tab;
        selected = tab == GarageTab::Circuits ? (int)race.track.region : 0;
    }

    void selectRegion(Race& race, int index) {
        Region region = Region(index);
        if (race.track.region == region) return;
        race.track.build(region);
        race.reset();
        resetView = true;
    }

    void alterGarage(Race& race, const GarageLayout& layout, int dir, bool confirm) {
        if (selected == layout.launchIndex()) { if (confirm) enterRace(race); }
        else if (selected == layout.gearboxIndex()) race.manualTransmission = !race.manualTransmission;
        else if (selected == layout.difficultyIndex()) {
            race.difficulty = Difficulty(((int)race.difficulty + dir + DIFFICULTY_COUNT) % DIFFICULTY_COUNT);
        } else if (garageTab == GarageTab::Circuits) {
            if (!confirm) selected = ((int)race.track.region + dir + REGION_COUNT) % REGION_COUNT;
            selectRegion(race, selected);
        } else garage.cycle(garageTab, selected, dir);
    }

    void garageInput(const SDL_Event& e, Race& race, int w, int h) {
        GarageLayout layout(garageTab, w, h);
        if (e.type == SDL_KEYDOWN) {
            switch (e.key.keysym.scancode) {
            case SDL_SCANCODE_TAB: {
                int dir = (e.key.keysym.mod & KMOD_SHIFT) ? -1 : 1;
                if (!e.key.repeat) showGarage(GarageTab(((int)garageTab + dir + 3) % 3), race);
                break;
            }
            case SDL_SCANCODE_UP: selected = (selected + layout.controls() - 1) % layout.controls(); break;
            case SDL_SCANCODE_DOWN: selected = (selected + 1) % layout.controls(); break;
            case SDL_SCANCODE_LEFT: case SDL_SCANCODE_RIGHT:
                if (!e.key.repeat) alterGarage(race, layout, e.key.keysym.scancode == SDL_SCANCODE_LEFT ? -1 : 1, false);
                break;
            case SDL_SCANCODE_SPACE: case SDL_SCANCODE_RETURN:
                if (!e.key.repeat) alterGarage(race, layout, 1, true);
                break;
            default: break;
            }
        } else if (e.type == SDL_MOUSEBUTTONDOWN && e.button.button == SDL_BUTTON_LEFT) {
            float x = (float)e.button.x, y = (float)e.button.y;
            for (int i = 0; i < 3; i++) if (layout.tabButton(i).contains(x,y)) { showGarage(GarageTab(i),race); return; }
            for (int i = 0; i < layout.rows(); i++) {
                UiRect r = layout.field(i);
                if (!r.contains(x,y)) continue;
                selected = i;
                alterGarage(race, layout, x < r.x + 40 * layout.u ? -1 : 1, true);
                return;
            }
            if (layout.gearbox().contains(x,y)) {
                selected = layout.gearboxIndex();
                alterGarage(race, layout, 1, true);
            } else if (layout.difficulty().contains(x,y)) {
                selected = layout.difficultyIndex();
                for (int i = 0; i < DIFFICULTY_COUNT; ++i)
                    if (layout.difficultyButton(i).contains(x,y)) { race.difficulty = Difficulty(i); break; }
            } else if (layout.launch().contains(x,y)) enterRace(race);
        }
    }

    void input(const SDL_Event& e, Race& race, Options& opt, int w, int h) {
        if (e.type == SDL_WINDOWEVENT && e.window.event == SDL_WINDOWEVENT_FOCUS_LOST) {
            draggingBrightness = false;
            if (active()) escape();
        }
        if (e.type == SDL_KEYDOWN && !e.key.repeat && e.key.keysym.scancode == SDL_SCANCODE_ESCAPE) {
            if (page == Page::Title) showGarage(GarageTab::Circuits, race);
            else escape();
            return;
        }
        if (page == Page::Title) { garageInput(e,race,w,h); return; }
        if (active()) {
            if (e.type == SDL_KEYDOWN && !e.key.repeat && race.manualTransmission && !race.cars[0].finished) {
                if (e.key.keysym.scancode == SDL_SCANCODE_E) race.cars[0].gear = std::min(5, race.cars[0].gear + 1);
                if (e.key.keysym.scancode == SDL_SCANCODE_Q) race.cars[0].gear = std::max(1, race.cars[0].gear - 1);
            }
            return;
        }

        MenuLayout layout(page, w, h);
        if (e.type == SDL_KEYDOWN) {
            switch (e.key.keysym.scancode) {
            case SDL_SCANCODE_UP: selected = (selected + layout.rows - 1) % layout.rows; break;
            case SDL_SCANCODE_DOWN: selected = (selected + 1) % layout.rows; break;
            case SDL_SCANCODE_SPACE:
                if (!e.key.repeat) activate(race, opt);
                break;
            case SDL_SCANCODE_LEFT: case SDL_SCANCODE_RIGHT: {
                int dir = e.key.keysym.scancode == SDL_SCANCODE_RIGHT ? 1 : -1;
                if (layout.slider && selected == 0) opt.quality = Quality(std::max(0, std::min(2, opt.quality + dir)));
                else if (layout.slider && selected == 5) opt.brightness = clampf(opt.brightness + dir * 0.05f, 0.6f, 1.6f);
                else if (!e.key.repeat && layout.slider && ((selected >= 1 && selected <= 4) || selected == 6)) activate(race, opt);
                break;
            }
            default: break;
            }
        } else if (e.type == SDL_MOUSEBUTTONDOWN && e.button.button == SDL_BUTTON_LEFT) {
            float x = (float)e.button.x, y = (float)e.button.y;
            if (layout.closeHit(x,y)) { escape(); return; }
            int tab = layout.tabHit(x,y);
            if (tab >= 0) {
                const Page tabs[] = {Page::Pause,Page::Graphics,Page::Controls};
                if (tabs[tab] != page) show(tabs[tab]);
                return;
            }
            int row = layout.hit(x,y);
            if (row < 0) return;
            selected = row;
            if (layout.slider && row == 5) {
                if (e.button.x >= layout.valueStart() - 6 * layout.u) {
                    draggingBrightness = true;
                    setBrightness(opt, (float)e.button.x, layout);
                }
            } else if (layout.slider && row == 0 && e.button.x >= layout.qualityStart()) {
                opt.quality = Quality(std::min(2, (int)((e.button.x - layout.qualityStart()) / (MenuLayout::qualityWidth * layout.u / 3))));
            } else activate(race, opt);
        } else if (e.type == SDL_MOUSEMOTION && draggingBrightness) {
            setBrightness(opt, (float)e.motion.x, layout);
        } else if (e.type == SDL_MOUSEBUTTONUP && e.button.button == SDL_BUTTON_LEFT) {
            draggingBrightness = false;
        }
    }

    Controls drivingInput(const Uint8* keys) const {
        Controls in;
        if (!active()) return in;
        in.throttle = keys[SDL_SCANCODE_W] || keys[SDL_SCANCODE_UP];
        in.brake = keys[SDL_SCANCODE_S] || keys[SDL_SCANCODE_DOWN];
        in.steer = (keys[SDL_SCANCODE_D] || keys[SDL_SCANCODE_RIGHT]) -
                   (keys[SDL_SCANCODE_A] || keys[SDL_SCANCODE_LEFT]);
        in.boost = keys[SDL_SCANCODE_LSHIFT];
        return in;
    }
};
