// Engine-independent slide / slide-cancel / bunny-hop logic.
// Speeds are in game units per second. Call update() once per frame.
#pragma once
#include <algorithm>
#include <cmath>

struct Config {
    float sprintSpeed = 500.f;
    float slideBoost  = 1.45f;  // burst when a slide starts
    float slideDrag   = 420.f;  // speed lost per second while sliding
    float slideTime   = 0.75f;
    float slideRearm  = 0.20f;  // short, so slide-cancel chaining works
    float hopWindow   = 0.12f;  // jump this soon after landing to keep speed
    float hopGain     = 1.08f;
    float speedCap    = 950.f;
    float landDrag    = 1800.f; // how fast extra speed bleeds off on ground
};

struct Input {
    bool sprinting, crouchPressed, jumpPressed, onGround;
};

struct Movement {
    Config c;
    float speed = 0, slideLeft = 0, cooldown = 0, sinceLand = 99;
    bool sliding = false, wasGround = true;

    void endSlide() { sliding = false; cooldown = c.slideRearm; }

    // engineSpeed: the game's current horizontal speed. Returns the speed to apply.
    float update(const Input& in, float engineSpeed, float dt) {
        cooldown = std::max(0.f, cooldown - dt);
        if (in.onGround && !wasGround) sinceLand = 0;
        else sinceLand += dt;
        wasGround = in.onGround;

        bool boosted = speed > c.sprintSpeed;
        if (!boosted) speed = engineSpeed;

        if (in.jumpPressed && in.onGround) {
            if (sliding) endSlide();               // slide jump keeps momentum
            else if (sinceLand <= c.hopWindow)     // bunny hop
                speed = std::min(speed * c.hopGain, c.speedCap);
            sinceLand = 99;
            wasGround = false;
            return speed;
        }
        if (sliding) {
            slideLeft -= dt;
            if (in.onGround) speed -= c.slideDrag * dt;
            if (in.crouchPressed || slideLeft <= 0) endSlide();  // cancel
        } else if (in.crouchPressed && in.onGround && in.sprinting && cooldown <= 0) {
            sliding = true;
            slideLeft = c.slideTime;
            speed = std::min(std::max(speed, c.sprintSpeed) * c.slideBoost, c.speedCap);
        } else if (in.onGround && sinceLand > c.hopWindow && speed > engineSpeed) {
            speed = std::max(engineSpeed, speed - c.landDrag * dt);
        }
        return speed;
    }
};
