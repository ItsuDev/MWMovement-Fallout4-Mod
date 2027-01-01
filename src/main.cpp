#include <F4SE/F4SE.h>
#include <RE/Fallout.h>
#include <algorithm>
#include <chrono>
#include <cmath>
#include <fstream>
#include <string>
#include "Movement.h"

extern "C" __declspec(dllimport) short __stdcall GetAsyncKeyState(int);

namespace
{
    constexpr float kHavokToGame = 69.99f;
    Movement move;
    int keySprint = 0x10, keyCrouch = 0x11, keyJump = 0x20;  // Shift, Ctrl, Space
    bool crouchWas = false, jumpWas = false;

    bool down(int k) { return (GetAsyncKeyState(k) & 0x8000) != 0; }

    void loadIni()
    {
        std::ifstream f("Data/F4SE/Plugins/MWMovement.ini");
        std::string line;
        while (std::getline(f, line)) {
            const auto eq = line.find('=');
            if (eq == std::string::npos || line[0] == ';') continue;
            const auto key = line.substr(0, eq);
            const float v = std::strtof(line.c_str() + eq + 1, nullptr);
            auto& c = move.c;
            if (key == "SprintSpeed") c.sprintSpeed = v;
            else if (key == "SlideBoost") c.slideBoost = v;
            else if (key == "SlideDrag") c.slideDrag = v;
            else if (key == "SlideTime") c.slideTime = v;
            else if (key == "SlideRearm") c.slideRearm = v;
            else if (key == "HopWindow") c.hopWindow = v;
            else if (key == "HopGain") c.hopGain = v;
            else if (key == "SpeedCap") c.speedCap = v;
        }
    }

    float applied = 0.f;  // SpeedMult points this mod has added

    void setBoost(RE::PlayerCharacter* player, float want)
    {
        if (want == applied) return;
        const auto av = RE::ActorValue::GetSingleton();
        const auto mod = RE::ACTOR_VALUE_MODIFIER::kTemporary;
        player->ModActorValue(mod, *av->speedMult, want - applied);
        // Nudge carry weight so the game recalculates movement speed right away.
        player->ModActorValue(mod, *av->carryWeight, 0.1f);
        player->ModActorValue(mod, *av->carryWeight, -0.1f);
        applied = want;
    }

    void tick()
    {
        using clock = std::chrono::steady_clock;
        static auto last = clock::now();
        const auto now = clock::now();
        const float dt = std::chrono::duration<float>(now - last).count();
        if (dt < 0.004f) return;
        last = now;

        const bool crouch = down(keyCrouch), jump = down(keyJump);
        const bool crouchHit = crouch && !crouchWas, jumpHit = jump && !jumpWas;
        crouchWas = crouch;
        jumpWas = jump;

        const auto ui = RE::UI::GetSingleton();
        const auto player = RE::PlayerCharacter::GetSingleton();
        if (dt > 0.25f || !ui || ui->GameIsPaused() || !player || !player->currentProcess) return;
        const auto mh = player->currentProcess->middleHigh;
        const auto cc = mh ? mh->charController.get() : nullptr;
        if (!cc) return;

        RE::hkVector4f vel;
        cc->GetLinearVelocityImpl(vel);
        const float speed = std::hypot(vel.x, vel.y) * kHavokToGame;

        bool ground = cc->context.m_currentState == RE::hknpCharacterState::hknpCharacterStateType::kOnGround;
        if (jumpHit && move.wasGround) ground = true;

        // The game resets velocity every frame, so change its SpeedMult stat instead.
        const float base = std::clamp(speed / (1.f + applied / 100.f), 300.f, move.c.sprintSpeed);
        const Input in{ down(keySprint) && speed > move.c.sprintSpeed * 0.7f, crouchHit, jumpHit, ground };
        const float out = move.update(in, base, dt);

        float want = 0.f;
        if (move.sliding || out > move.c.sprintSpeed * 1.01f)
            want = (std::clamp(out / base, 1.f, 2.2f) - 1.f) * 100.f;
        setBoost(player, std::round(want / 5.f) * 5.f);
        if (want > 0.f)
            REX::INFO("slide={} speed={} base={} boost={}", move.sliding, speed, base, applied);
    }
}

F4SE_PLUGIN_LOAD(const F4SE::LoadInterface* a_f4se)
{
    F4SE::Init(a_f4se);
    loadIni();
    F4SE::GetTaskInterface()->AddTaskPermanent(tick);
    return true;
}
