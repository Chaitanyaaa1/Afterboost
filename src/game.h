// Track, vehicle physics, AI drivers and race rules. No graphics code here,
// so the whole race can be simulated headless (see --simtest).
#pragma once
#include "regions.h"
#include <vector>

constexpr float ROAD_HALF = 7.0f;      // metres from centre line to road edge
constexpr float BARRIER_OFF = 11.0f;   // barriers sit this far from the centre line
constexpr int TOTAL_LAPS = 3;
constexpr int NUM_CARS = 4;
constexpr int NUM_RAMPS = 4;
constexpr int NUM_BOOST_PADS = 5;
constexpr int NUM_ITEMS = 8;
constexpr int NUM_SHORTCUTS = 2;

// Closed Catmull-Rom circuit, resampled so neighbouring points are ~1 m apart.
struct Track {
    std::vector<V3> p, dir, side;   // position, forward tangent, right-hand normal
    std::vector<float> curv;        // unsigned curvature (1/m)
    Region region = Region::Coast;
    V2 min{}, max{}, center{};
    float mapRadius = 1;
    float length_ = 0;

    int size() const { return (int)p.size(); }
    int wrap(int i) const { int n = size(); i %= n; return i < 0 ? i + n : i; }

    void build(Region id = Region::Coast) {
        region = id;
        buildRoute(regionalRoute(id));
    }

    void buildRoute(Route route) {
        const int n = route.count;
        p.clear();
        std::vector<V3> fine;
        fine.reserve(n * 64);
        for (int i = 0; i < n; i++) {
            auto P = [&](int k) {
                V2 q = route.points[(k + n) % n];
                return V3(q.x * route.scale, 0, q.y * route.scale);
            };
            V3 a = P(i - 1), b = P(i), d = P(i + 1), e = P(i + 2);
            for (int s = 0; s < 64; s++) {
                float t = s / 64.0f, t2 = t * t, t3 = t2 * t;
                fine.push_back((b * 2 + (d - a) * t + (a * 2 - b * 5 + d * 4 - e) * t2 + (b * 3 - a - d * 3 + e) * t3) * 0.5f);
            }
        }
        std::vector<float> acc(fine.size() + 1, 0);
        for (size_t i = 0; i < fine.size(); i++) acc[i + 1] = acc[i] + length(fine[(i + 1) % fine.size()] - fine[i]);
        length_ = acc.back();
        int count = (int)length_;
        p.reserve(count);
        size_t j = 0;
        for (int i = 0; i < count; i++) {
            float s = length_ * i / count;
            while (acc[j + 1] < s) j++;
            float t = (s - acc[j]) / std::max(1e-5f, acc[j + 1] - acc[j]);
            p.push_back(fine[j] + (fine[(j + 1) % fine.size()] - fine[j]) * t);
        }
        min = max = {p.front().x, p.front().z};
        for (V3 q : p) {
            min = {std::min(min.x, q.x), std::min(min.y, q.z)};
            max = {std::max(max.x, q.x), std::max(max.y, q.z)};
        }
        center = {(min.x + max.x) * 0.5f, (min.y + max.y) * 0.5f};
        mapRadius = 1;
        for (V3 q : p) mapRadius = std::max(mapRadius, std::hypot(q.x - center.x, q.z - center.y));
        dir.resize(count); side.resize(count); curv.resize(count);
        for (int i = 0; i < count; i++) {
            dir[i] = normalize(p[wrap(i + 2)] - p[wrap(i - 2)]);
            side[i] = normalize(cross(dir[i], V3(0, 1, 0)));
        }
        for (int i = 0; i < count; i++) {
            V3 a = dir[wrap(i - 4)], b = dir[wrap(i + 4)];
            curv[i] = std::acos(clampf(dot(a, b), -1, 1)) / 8.0f;
        }
    }

    // Local search around the previous index: cheap, and cannot jump across the circuit.
    int nearest(const V3& q, int hint) const {
        int best = hint; float bd = 1e30f;
        for (int k = -30; k <= 30; k++) {
            int i = wrap(hint + k); V3 d = q - p[i]; float dd = d.x * d.x + d.z * d.z;
            if (dd < bd) { bd = dd; best = i; }
        }
        return best;
    }
    float distanceTo(const V3& q) const {
        float bd = 1e30f;
        for (const V3& s : p) { float dx = q.x - s.x, dz = q.z - s.z; bd = std::min(bd, dx * dx + dz * dz); }
        return std::sqrt(bd);
    }
    int rampIndex(int k) const { return size() * (k + 1) / (NUM_RAMPS + 1); }
    int boostIndex(int k) const { return size() * (k + 1) / (NUM_BOOST_PADS + 1); }
    int itemIndex(int k) const { return size() * (k + 1) / (NUM_ITEMS + 1); }
    int shortcutStart(int k) const { return size() * (k == 0 ? 1 : 3) / 4; }
    int shortcutEnd(int k) const { return wrap(shortcutStart(k) + size() / (k == 0 ? 22 : 28)); }
    int shortcutSide(int k) const { return k == 0 ? 1 : -1; }
};

struct Controls {
    float throttle = 0, brake = 0, steer = 0;
    bool handbrake = false, boost = false, shortcut = false, manual = false;
    int gear = 1;
}; // steer: +1 = right

struct Car {
    V3 pos, vel;
    float heading = 0, steer = 0, wheelSpin = 0, offset = 0;
    int idx = 0;
    float progress = 0;          // metres travelled along the track from the start line
    int lapsDone = 0;
    float lapStart = 0, lastLap = 0, bestLap = 0, finishTime = 0;
    bool finished = false;
    float aiLane = 0, aiSkill = 1;
    float stuckTime = 0;
    float airHeight = 0, airVelocity = 0, airtime = 0, jumpCooldown = 0;
    float boost = 1.0f, boostPadCooldown = 0, rpm = 900, driftRemainder = 0;
    int gear = 1, score = 0;
    unsigned int collectedItems = 0;
    bool landed = false, boosting = false;

    V3 forward() const { return V3(std::sin(heading), 0, std::cos(heading)); }
    V3 right() const { return V3(-std::cos(heading), 0, std::sin(heading)); }
    float speed() const { return dot(vel, forward()); }
};

inline void stepCar(Car& c, const Controls& in, const Track& t, float dt) {
    c.steer += clampf(in.steer - c.steer, -5 * dt, 5 * dt);

    c.landed = false;
    c.jumpCooldown = std::max(0.0f, c.jumpCooldown - dt);
    c.boostPadCooldown = std::max(0.0f, c.boostPadCooldown - dt);
    float vf = c.speed();
    static const float shiftAt[] = {0, 14, 26, 39, 54};
    static const float gearTop[] = {0, 18, 31, 45, 60, 78};
    static const float torque[] = {0, 1.25f, 1.0f, 0.83f, 0.70f, 0.60f};
    if (in.manual) c.gear = (int)clampf((float)in.gear, 1, 5);
    else {
        while (c.gear < 5 && vf > shiftAt[c.gear]) c.gear++;
        while (c.gear > 1 && vf < shiftAt[c.gear - 1] - 3.0f) c.gear--;
    }
    c.gear = (int)clampf((float)c.gear, 1, 5);
    bool boosting = in.boost && c.boost > 0.0f;
    c.boosting = boosting;
    if (boosting) c.boost = std::max(0.0f, c.boost - dt * 0.34f);
    float grip = std::fabs(vf) / (std::fabs(vf) + 5.0f);
    float maxYaw = 2.5f / (1.0f + std::fabs(vf) / 38.0f);
    float yaw = c.steer * maxYaw * grip * (vf >= 0 ? 1.0f : -1.0f) * (in.handbrake ? 1.35f : 1.0f);
    c.heading -= yaw * dt;

    // Split velocity along the new heading; the sideways part is what the tyres resist.
    V3 f = c.forward(), r = c.right();
    vf = dot(c.vel, f);
    float vr = dot(c.vel, r);
    bool offroad = std::fabs(c.offset) > ROAD_HALF + 1.2f;

    if (in.throttle > 0) {
        float limit = gearTop[c.gear] + (boosting ? 14.0f : 0.0f);
        vf += in.throttle * 19.0f * torque[c.gear] * (boosting ? 1.55f : 1.0f) *
              std::max(0.0f, 1.0f - vf / limit) * dt;
    }
    if (in.brake > 0) {
        if (vf > 0.5f) vf = std::max(0.0f, vf - in.brake * 30.0f * dt);
        else vf = std::max(-12.0f, vf - in.brake * 8.0f * dt);
    }
    vf -= (0.0009f * vf * std::fabs(vf) + 0.03f * vf) * dt;
    if (offroad) vf -= vf * 0.7f * dt;
    if (in.handbrake) vf -= vf * 0.45f * dt;
    float lateral = in.handbrake ? 1.8f : (offroad ? 4.0f : 9.0f);
    vr *= std::exp(-lateral * dt);

    c.vel = f * vf + r * vr;
    c.pos += c.vel * dt;
    c.wheelSpin += vf / 0.42f * dt;

    int old = c.idx, n = t.size();
    if (in.shortcut && std::fabs(c.offset) < ROAD_HALF && std::fabs(vf) > 5.0f) {
        for (int k = 0; k < NUM_SHORTCUTS; k++) {
            int start = t.shortcutStart(k), delta = start - c.idx;
            if (delta > n / 2) delta -= n;
            if (delta < -n / 2) delta += n;
            if (std::abs(delta) <= 3) {
                int end = t.shortcutEnd(k);
                c.heading = std::atan2(t.dir[end].x, t.dir[end].z);
                c.vel = t.dir[end] * vf + t.side[end] * vr;
                c.pos = t.p[end] + t.side[end] * c.offset + c.vel * dt;
                c.idx = end;
                c.score += 200;
                break;
            }
        }
    }
    c.idx = t.nearest(c.pos, c.idx);
    int delta = c.idx - old;
    if (delta > n / 2) delta -= n;
    if (delta < -n / 2) delta += n;
    c.progress += delta * (t.length_ / n);

    // Barrier collision: push back inside and reflect part of the outward velocity.
    V3 side = t.side[c.idx];
    c.offset = dot(c.pos - t.p[c.idx], side);
    float limit = BARRIER_OFF - 1.4f;
    if (std::fabs(c.offset) > limit) {
        float s = c.offset > 0 ? 1.0f : -1.0f;
        c.pos -= side * (c.offset - s * limit);
        float out = dot(c.vel, side) * s;
        if (out > 0) c.vel -= side * (s * out * 1.3f);
        c.vel = c.vel * (1.0f - 0.6f * dt);
        c.offset = s * limit;
    }

    if (c.airtime > 0.0f || c.airHeight > 0.0f) {
        c.airtime = std::max(0.0f, c.airtime - dt);
        c.airVelocity -= 9.8f * dt;
        c.airHeight += c.airVelocity * dt;
        if (c.airHeight <= 0.0f) {
            c.airHeight = 0.0f;
            c.airVelocity = 0.0f;
            c.landed = true;
            c.score += 100 + (int)(c.jumpCooldown * 35.0f);
            c.jumpCooldown = 1.4f;
        }
    } else if (c.jumpCooldown <= 0.0f && std::fabs(c.offset) < 5.2f && vf > 12.0f) {
        for (int k = 0; k < NUM_RAMPS; k++) {
            int d = std::abs(c.idx - t.rampIndex(k));
            d = std::min(d, n - d);
            if (d <= 2) {
                c.airtime = 1.25f;
                c.airVelocity = 8.4f + std::min(vf, 35.0f) * 0.06f;
                c.jumpCooldown = 2.0f;
                break;
            }
        }
    }
    c.pos.y = c.airHeight;

    if (c.boostPadCooldown <= 0.0f) {
        for (int k = 0; k < NUM_BOOST_PADS; k++) {
            int d = std::abs(c.idx - t.boostIndex(k));
            d = std::min(d, n - d);
            if (d <= 2 && std::fabs(c.offset) < 3.2f) {
                c.boost = std::min(1.0f, c.boost + 0.55f);
                c.score += 50;
                c.boostPadCooldown = 2.0f;
                break;
            }
        }
    }
    c.rpm = clampf(900.0f + std::fabs(vf) / gearTop[c.gear] * 6600.0f, 900.0f, 8500.0f);
}

enum class Difficulty { Peaceful, Moderate, Challenging };
inline constexpr int DIFFICULTY_COUNT = 3;

inline Controls aiControls(const Car& c, const Track& t, bool rival, Difficulty difficulty) {
    Controls out;
    float v = std::max(0.0f, c.speed());
    int look = t.wrap(c.idx + (int)(7 + v * 0.38f));
    V3 target = t.p[look] + t.side[look] * c.aiLane;
    V3 to = normalize(target - c.pos);
    float turnRight = std::atan2(dot(to, c.right()), dot(to, c.forward()));
    out.steer = clampf(turnRight * 2.6f, -1, 1);

    // Brake early enough for the slowest corner within the next 110 m.
    float allowed = 74.0f * c.aiSkill;
    for (int d = 4; d < 110; d += 3) {
        float k = t.curv[t.wrap(c.idx + d)];
        float corner = std::sqrt(21.0f / std::max(k, 0.0015f)) * c.aiSkill;
        allowed = std::min(allowed, std::sqrt(corner * corner + 2 * 19.0f * d));
    }
    if (v < allowed) out.throttle = 1;
    else if (v > allowed + 2) out.brake = 1;
    if (rival && v > 20.0f) {
        if (difficulty == Difficulty::Moderate) out.boost = c.boost > 0.25f;
        if (difficulty == Difficulty::Challenging) out.boost = !c.finished && c.boost > 0 && v + 4.0f < allowed;
    }
    return out;
}

struct Race {
    Track track;
    Car cars[NUM_CARS];         // cars[0] is the player
    float countdown = 3.2f, time = 0;
    int finishers = 0, playerPlace = 0;
    int score = 0;
    bool started = false, manualTransmission = false;
    Difficulty difficulty = Difficulty::Moderate;

    void reset() {
        static const float lanes[NUM_CARS] = {-2.8f, 2.8f, -2.8f, 2.8f};
        static const float skill[NUM_CARS] = {1.0f, 0.95f, 0.91f, 0.87f};
        const float rivalPace = difficulty == Difficulty::Peaceful ? 0.54f :
                               difficulty == Difficulty::Challenging ? 1.10f : 1.0f;
        for (int i = 0; i < NUM_CARS; i++) {
            Car c;
            int slot = (i == 0) ? 3 : i - 1;   // the player starts at the back of the grid
            c.idx = track.wrap(-10 - slot * 7);
            c.pos = track.p[c.idx] + track.side[c.idx] * lanes[slot];
            c.heading = std::atan2(track.dir[c.idx].x, track.dir[c.idx].z);
            c.progress = -(10.0f + slot * 7);
            c.offset = lanes[slot];
            c.aiLane = lanes[i] * 0.8f;
            c.aiSkill = i == 0 ? skill[i] : skill[i] * rivalPace;
            cars[i] = c;
        }
        countdown = 3.2f; time = 0; finishers = 0; playerPlace = 0; score = 0; started = false;
    }

    void step(const Controls& player, bool autopilot, float dt) {
        if (!started) return;
        if (countdown > 0) { countdown -= dt; return; }
        time += dt;
        int oldPlace = position();
        for (int i = 0; i < NUM_CARS; i++) {
            Car& c = cars[i];
            const bool playerDriving = i == 0 && !autopilot && !c.finished;
            Controls in = playerDriving ? player : aiControls(c, track, i > 0, difficulty);
            if (playerDriving) {
                in.handbrake |= in.brake > 0 && std::fabs(in.steer) > 0.5f && c.speed() > 12.0f;
                for (int k = 0; k < NUM_SHORTCUTS; k++) {
                    int d = std::abs(c.idx - track.shortcutStart(k));
                    if (std::min(d, track.size() - d) <= 3 && c.offset * track.shortcutSide(k) > 4.0f &&
                        c.speed() > 5.0f && dot(c.forward(), track.dir[c.idx]) > 0.65f)
                        in.shortcut = true;
                }
            }
            in.manual = i == 0 && manualTransmission && !autopilot;
            in.gear = c.gear;
            if (c.finished) { in.throttle = c.speed() < 25 ? 0.4f : 0.0f; in.brake = c.speed() > 30 ? 0.5f : 0.0f; }
            stepCar(c, in, track, dt);
            if (i == 0 && in.handbrake && std::fabs(dot(c.vel, c.right())) > 2.5f) {
                c.driftRemainder += dt * 24.0f;
                int points = (int)c.driftRemainder;
                c.score += points;
                c.driftRemainder -= points;
            }
            if (i == 0) {
                for (int item = 0; item < NUM_ITEMS; item++) {
                    unsigned int bit = 1u << item;
                    int d = std::abs(c.idx - track.itemIndex(item));
                    d = std::min(d, track.size() - d);
                    float itemLane = (item % 2) ? 4.2f : -4.2f;
                    if (!(c.collectedItems & bit) && d <= 2 && std::fabs(c.offset - itemLane) < 2.5f) {
                        c.collectedItems |= bit;
                        c.score += 100;
                        c.boost = std::min(1.0f, c.boost + 0.22f);
                    }
                }
            }

            // An AI car wedged against a barrier is put back on the centre line.
            if (i > 0) {
                c.stuckTime = std::fabs(c.speed()) < 2.0f ? c.stuckTime + dt : 0;
                if (c.stuckTime > 3) {
                    c.pos = track.p[c.idx]; c.vel = V3();
                    c.heading = std::atan2(track.dir[c.idx].x, track.dir[c.idx].z); c.stuckTime = 0;
                }
            }
            int done = (int)std::floor(c.progress / track.length_);
            if (!c.finished && done > c.lapsDone) {
                c.lapsDone = done;
                c.lastLap = time - c.lapStart; c.lapStart = time;
                if (c.bestLap == 0 || c.lastLap < c.bestLap) c.bestLap = c.lastLap;
                if (done >= TOTAL_LAPS) {
                    c.finished = true; c.finishTime = time; finishers++;
                    if (i == 0) {
                        playerPlace = finishers;
                        static const int placeBonus[] = {0, 1000, 700, 450, 250};
                        c.score += placeBonus[std::min(finishers, NUM_CARS)];
                    }
                }
            }
        }
        if (position() < oldPlace) cars[0].score += 200;
        score = cars[0].score;
        for (int i = 0; i < NUM_CARS; i++)
            for (int j = i + 1; j < NUM_CARS; j++) {
                V3 d = cars[j].pos - cars[i].pos;
                float dist = length(d), minD = 2.6f;
                if (dist >= minD || dist < 1e-4f) continue;
                V3 n = d * (1.0f / dist);
                cars[i].pos -= n * ((minD - dist) * 0.5f);
                cars[j].pos += n * ((minD - dist) * 0.5f);
                float closing = dot(cars[i].vel - cars[j].vel, n);
                if (closing > 0) { cars[i].vel -= n * (closing * 0.6f); cars[j].vel += n * (closing * 0.6f); }
            }
    }

    int position() const {
        if (cars[0].finished) return playerPlace;
        int pos = 1;
        for (int i = 1; i < NUM_CARS; i++)
            if (cars[i].finished || cars[i].progress > cars[0].progress) pos++;
        return pos;
    }
};
