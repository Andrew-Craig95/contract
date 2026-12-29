#pragma once

#include "ContractMoveMath.h"

// Shared by the offline sampler and the standalone practice range.
namespace ContractStartTrial {
constexpr float Candidate = 6.5f;

// Choose once per movement update, before motor substeps. A reversal that
// crosses zero in a substep must still use the normal braking acceleration.
struct Launch {
    bool active = false;
    float Select(float normal, float candidate, ContractMotor::V2 velocity,
                 ContractMotor::V2 input, float run, bool eligible) {
        const float speed = ContractMotor::Length(velocity);
        const auto wish = ContractMotor::Normalize(input);
        if (!eligible || candidate <= 0 || run <= 0 || speed >= .99f * run ||
            ContractMotor::Length(input) < .99f ||
            ContractMotor::Dot(velocity, wish) < .98f * speed) {
            active = false;
        } else if (speed < 1.f) {
            active = true;
        }
        return active ? candidate : normal;
    }
};

enum class Action { Switch, Prefer, Tie };
struct Session {
    static constexpr int Pairs = 4;
    static constexpr int Required = 3;
    bool enabled = false;
    int order = 0, pair = 0, side = 0;
    int starts[2] = {};
    int faster = 0, baseline = 0, ties = 0;
    bool armed = false;

    void Begin(unsigned draw) {
        // Each profile goes first twice, in random order.
        constexpr int orders[] = {3,5,6,9,10,12};
        *this = Session{};
        enabled = true;
        order = orders[draw % 6];
    }
    bool Done() const { return pair >= Pairs; }
    bool Fast() const { return enabled && !Done() && (((order >> pair) & 1) != side); }
    bool Ready() const { return starts[0] >= Required && starts[1] >= Required; }
    void Observe(float speed, float run, bool eligible) {
        if (!enabled || Done() || !eligible || run <= 0) {
            armed = false;
            return;
        }
        if (speed < 1.f) armed = true;
        if (armed && speed >= .8f * run) {
            if (starts[side] < Required) ++starts[side];
            armed = false;
        }
    }
    bool Press(Action action, bool stopped) {
        if (!enabled || Done() || !stopped) return false;
        if (action == Action::Switch) {
            side = 1 - side;
        } else {
            if (!Ready()) return false;
            if (action == Action::Tie) ++ties;
            else if (Fast()) ++faster;
            else ++baseline;
            ++pair;
            starts[0] = starts[1] = side = 0;
        }
        armed = true;
        return true;
    }
};
}
