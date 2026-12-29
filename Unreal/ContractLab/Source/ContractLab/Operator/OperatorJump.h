#pragma once
#include "../Public/ContractMoveMath.h"

// Operator only. Scale velocity and gravity together so clearance stays the same.
// Use equivalent impact speed for landing penalties, camera kick and audio.
namespace OperatorJump {
constexpr float Rate = 1.18f;
constexpr float Impulse = ContractMotor::JumpImpulse * Rate;
constexpr float Gravity = ContractMotor::Gravity * Rate * Rate;
constexpr float AirProjection = 105.f;
constexpr float BufferSeconds = .075f;

// Only a grounded takeoff arms the debounce. Extra wheel ticks in flight refresh
// one pending request and can never turn into a second jump in mid-air.
struct Input {
    float Until = -1.f;
    float Next = 0.f;
    bool Update(float Now, bool Allowed, bool Ground, bool Press, float Buffer) {
        if (!Allowed) { Until = -1.f; return false; }
        if (Press && !Ground) Until = Now + Buffer;
        if (!Ground || (!Press && Now > Until)) return false;
        Until = -1.f;
        if (Now < Next) return false;
        Next = Now + ContractMotor::JumpRetry;
        return true;
    }
};
}
